#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "core/CoreDef.h"
#include "data/CategoryStatisticsModel.h"
#include "data/DataManager.h"
#include "data/GlobalFilter.h"
#include "data/Images.h"
#include "data/LabelData.h"
#include "data/Labels.h"
#include "database/DataBase.h"

using namespace dltool::data;

namespace {

bool createTestImage(const QString &path, const int width, const int height)
{
    QImage img(width, height, QImage::Format_RGB888);
    img.fill(Qt::white);
    return img.save(path, "PNG");
}

} // namespace

class TestCategoryStatisticsModel : public QObject
{
    Q_OBJECT

private slots:
    void testImageSizeCacheCleanupAndPrefetchSignal();
    void testActiveGatingAndDirtyRefresh();
    void testReactiveRefreshOnAddUpdateDeleteAndFilter();
    void testQmlDialogAndHeatmapLoad();
};

void TestCategoryStatisticsModel::testImageSizeCacheCleanupAndPrefetchSignal()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("size_cache_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("SizeCacheTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Detection),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds"), ds_id, err));

    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("a.png"));
    const QString p2 = QDir(dir.path()).filePath(QStringLiteral("b.png"));
    const QString p3 = QDir(dir.path()).filePath(QStringLiteral("c.png"));
    QVERIFY(createTestImage(p1, 120, 80));
    QVERIFY(createTestImage(p2, 240, 160));
    QVERIFY(createTestImage(p3, 360, 240));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {p1, p2}, img_ids, err));
    QCOMPARE(img_ids.size(), size_t(2));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Detection), &database, dir.path());
    dm.waitForOperations();

    QTRY_COMPARE(dm.imageSource()->cachedImageSizes().size(), 2);
    QCOMPARE(dm.imageSource()->cachedImageSizes().value(img_ids[0]), QSize(120, 80));
    QCOMPARE(dm.imageSource()->cachedImageSizes().value(img_ids[1]), QSize(240, 160));

    // 增量添加图像后自动预取尺寸并发出 sizePrefetchFinished
    QSignalSpy prefetch_spy(dm.imageSource(), &ImageInstancesListModel::sizePrefetchFinished);
    std::vector<int64_t> added_ids;
    QVERIFY(dm.imageSource()->addImages(ds_id, std::vector<QString>{p3}, added_ids));
    QCOMPARE(added_ids.size(), size_t(1));
    QTRY_VERIFY(prefetch_spy.count() >= 1);
    QCOMPARE(dm.imageSource()->cachedImageSizes().value(added_ids[0]), QSize(360, 240));

    // 删除图像后同步清理缓存
    QVERIFY(dm.imageSource()->deleteImages({img_ids[0]}));
    QVERIFY(!dm.imageSource()->cachedImageSizes().contains(img_ids[0]));
    QCOMPARE(dm.imageSource()->cachedImageSizes().size(), 2);
}

void TestCategoryStatisticsModel::testActiveGatingAndDirtyRefresh()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("gating_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("GatingTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Detection),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds"), ds_id, err));
    int64_t cls_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), {}, 0, {}, cls_id, err));

    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("img1.png"));
    QVERIFY(createTestImage(p1, 200, 100));
    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {p1}, img_ids, err));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Detection), &database, dir.path());
    dm.waitForOperations();
    QTRY_COMPARE(dm.imageSource()->cachedImageSizes().size(), 1);

    CategoryStatisticsModel *model = dm.categoryStatisticsModel();
    QVERIFY(model != nullptr);
    QVERIFY(!model->active());
    QVERIFY(model->hasInstanceGeometry());

    QSignalSpy heatmaps_spy(model, &CategoryStatisticsModel::heatmapsChanged);

    // 未打开（active=false）时添加标注不应立刻重算热力图
    QVERIFY(dm.addLabel(img_ids[0], cls_id, QVariantMap{{"x", 10.0}, {"y", 10.0}, {"width", 40.0}, {"height", 20.0}}));
    QTest::qWait(50);
    QCOMPARE(heatmaps_spy.count(), 0);

    // 打开弹窗（active=true）时立刻补算最新数据
    model->setActive(true);
    QCOMPARE(model->totalInstances(), 1);
    QCOMPARE(model->totalImages(), 1);
    QCOMPARE(model->boxDimensionsHeatmap().value("totalCount").toInt(), 1);
    QCOMPARE(model->boxCentersHeatmap().value("totalCount").toInt(), 1);
    QCOMPARE(model->imageDimensionsHeatmap().value("totalCount").toInt(), 1);
}

void TestCategoryStatisticsModel::testReactiveRefreshOnAddUpdateDeleteAndFilter()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("reactive_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("ReactiveTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Detection),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds1_id = -1;
    int64_t ds2_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds1"), ds1_id, err));
    QVERIFY(database.addDataset(QStringLiteral("ds2"), ds2_id, err));
    int64_t cls_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), {}, 0, {}, cls_id, err));

    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("img1.png"));
    const QString p2 = QDir(dir.path()).filePath(QStringLiteral("img2.png"));
    QVERIFY(createTestImage(p1, 100, 100));
    QVERIFY(createTestImage(p2, 200, 200));

    std::vector<int64_t> img1_ids;
    std::vector<int64_t> img2_ids;
    QVERIFY(database.addImages(ds1_id, {p1}, img1_ids, err));
    QVERIFY(database.addImages(ds2_id, {p2}, img2_ids, err));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Detection), &database, dir.path());
    dm.waitForOperations();
    QTRY_COMPARE(dm.imageSource()->cachedImageSizes().size(), 2);

    CategoryStatisticsModel *model = dm.categoryStatisticsModel();
    QVERIFY(model != nullptr);
    model->setActive(true);
    QCOMPARE(model->imageDimensionsHeatmap().value("totalCount").toInt(), 2);
    QCOMPARE(model->boxDimensionsHeatmap().value("totalCount").toInt(), 0);

    // 1. 添加标注 -> 自动刷新
    std::vector<int64_t> added_labels;
    QVERIFY(dm.addLabelsWithIds({img1_ids[0], img2_ids[0]}, {cls_id, cls_id},
                                {QVariantMap{{"x", 10.0}, {"y", 10.0}, {"width", 20.0}, {"height", 20.0}},
                                 QVariantMap{{"x", 50.0}, {"y", 50.0}, {"width", 80.0}, {"height", 80.0}}},
                                &added_labels, &err));
    QCOMPARE(added_labels.size(), size_t(2));
    QTRY_COMPARE(model->totalInstances(), 2);
    QCOMPARE(model->boxDimensionsHeatmap().value("totalCount").toInt(), 2);
    QCOMPARE(model->boxCentersHeatmap().value("totalCount").toInt(), 2);

    // 2. 编辑标注尺寸 -> boxDimensionsHeatmap 自动更新区间范围
    QSignalSpy heatmaps_spy(model, &CategoryStatisticsModel::heatmapsChanged);
    dm.updateLabels({added_labels[0]}, {QVariantMap{{"x", 10.0}, {"y", 10.0}, {"width", 5.0}, {"height", 5.0}}});
    QTRY_VERIFY(heatmaps_spy.count() >= 1);
    const QVariantList x_edges = model->boxDimensionsHeatmap().value("xEdges").toList();
    QVERIFY(!x_edges.isEmpty());
    QVERIFY(std::abs(x_edges.first().toDouble() - 5.0) < 1e-6);

    // 3. 应用筛选条件 -> 仅保留 ds1
    model->setApplyFilter(true);
    dm.globalFilter()->setFilter(GlobalFilter::FilterType::Dataset, {ds1_id});
    dm.globalFilter()->setFilterEnabled(GlobalFilter::FilterType::Dataset, true);
    QTRY_COMPARE(model->totalImages(), 1);
    QCOMPARE(model->totalInstances(), 1);
    QCOMPARE(model->imageDimensionsHeatmap().value("totalCount").toInt(), 1);
    QCOMPARE(model->boxDimensionsHeatmap().value("totalCount").toInt(), 1);

    // 4. 删除标注 -> 自动刷新
    model->setApplyFilter(false);
    QTRY_COMPARE(model->totalInstances(), 2);
    dm.deleteLabels({added_labels[0]});
    QTRY_COMPARE(model->totalInstances(), 1);
    QCOMPARE(model->boxDimensionsHeatmap().value("totalCount").toInt(), 1);
    QCOMPARE(model->boxCentersHeatmap().value("totalCount").toInt(), 1);

    // 5. 删除图像 -> 自动刷新
    QVERIFY(dm.imageSource()->deleteImages({img1_ids[0]}));
    QTRY_COMPARE(model->imageDimensionsHeatmap().value("totalCount").toInt(), 1);
}

void TestCategoryStatisticsModel::testQmlDialogAndHeatmapLoad()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("qml_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("QmlTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Detection),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds"), ds_id, err));
    int64_t cls_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), {}, 0, {}, cls_id, err));

    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("img1.png"));
    QVERIFY(createTestImage(p1, 200, 150));
    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {p1}, img_ids, err));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Detection), &database, dir.path());
    dm.waitForOperations();
    QTRY_COMPARE(dm.imageSource()->cachedImageSizes().size(), 1);
    QVERIFY(dm.addLabel(img_ids[0], cls_id, QVariantMap{{"x", 20.0}, {"y", 30.0}, {"width", 60.0}, {"height", 40.0}}));

    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral(DLT_BUILD_DIR));
    engine.addImportPath(QStringLiteral(DLT_BUILD_DIR "/qml"));
    engine.rootContext()->setContextProperty(QStringLiteral("testDataManager"), &dm);

    const QByteArray qml_source = R"(
        import QtQuick
        import QtQuick.Controls
        import dltool.data
        ApplicationWindow {
            width: 1000
            height: 720
            visible: false
            property alias dialog: dlg
            CategoryStatisticsDialog {
                id: dlg
                dataManager: testDataManager
            }
        }
    )";
    engine.loadData(qml_source, QUrl(QStringLiteral("qrc:/test_statistics_dialog.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());

    QObject *root   = engine.rootObjects().first();
    QObject *dialog = root->property("dialog").value<QObject *>();
    QVERIFY(dialog != nullptr);

    QVERIFY(QMetaObject::invokeMethod(dialog, "open"));
    QTRY_VERIFY(dm.categoryStatisticsModel()->active());
    QCOMPARE(dm.categoryStatisticsModel()->imageDimensionsHeatmap().value("totalCount").toInt(), 1);
    QCOMPARE(dm.categoryStatisticsModel()->boxDimensionsHeatmap().value("totalCount").toInt(), 1);
    QCOMPARE(dm.categoryStatisticsModel()->boxCentersHeatmap().value("totalCount").toInt(), 1);

    // 验证 QML 端 HeatmapChart 能正确识别 C++ 传入的 QVariantMap/QVariantList 热力图数据
    QList<QQuickItem *> heatmap_charts;
    for (QQuickItem *item : dialog->findChildren<QQuickItem *>())
    {
        if (item->metaObject() != nullptr
            && QByteArray(item->metaObject()->className()).contains("HeatmapChart"))
        {
            heatmap_charts.push_back(item);
        }
    }
    QCOMPARE(heatmap_charts.size(), 3);
    for (QQuickItem *chart : heatmap_charts)
    {
        QCOMPARE(chart->property("tickFontSize").toInt(), 12);
        QVariant valid_result;
        QVERIFY(QMetaObject::invokeMethod(chart, "hasValidData", Q_RETURN_ARG(QVariant, valid_result)));
        QVERIFY2(valid_result.toBool(),
                 qPrintable(QStringLiteral("HeatmapChart(%1) should treat C++ QVariantList as valid data")
                                .arg(chart->property("xLabel").toString())));
        const QString empty_text = chart->property("emptyText").toString();
        for (QQuickItem *child : chart->findChildren<QQuickItem *>())
        {
            if (child->property("text").toString() == empty_text)
            {
                QVERIFY(!child->property("visible").toBool());
            }
        }
    }

    QVERIFY(QMetaObject::invokeMethod(dialog, "close"));
    QTRY_VERIFY(!dm.categoryStatisticsModel()->active());
}

QTEST_MAIN(TestCategoryStatisticsModel)
#include "test_CategoryStatisticsModel.moc"
