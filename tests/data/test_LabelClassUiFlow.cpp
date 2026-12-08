#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QtGlobal>

#include "core/CoreDef.h"
#include "data/DataManager.h"
#include "data/FilterItemsModel.h"
#include "data/GlobalFilter.h"
#include "data/Images.h"
#include "data/LabelClasses.h"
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

struct SampleProjectFixture
{
    QTemporaryDir                                  dir;
    std::unique_ptr<dltool::database::ProjectDataBase> database;
    std::unique_ptr<DataManager>                   data_manager;
    std::vector<int64_t>                           image_ids;
    std::vector<int64_t>                           class_ids;
    std::vector<int64_t>                           label_ids;

    bool init(const int method = static_cast<int>(dltool::core::DeepLearningMethod::Detection))
    {
        if (!dir.isValid())
            return false;

        const QString project_path = QDir(dir.path()).filePath(QStringLiteral("ui_flow.dlpro"));
        database = std::make_unique<dltool::database::ProjectDataBase>(project_path);

        QString      err;
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        if (!database->initProject(QStringLiteral("UiFlow"), method, project_path, QStringLiteral(""), dir.path(), now,
                                   now, err))
        {
            return false;
        }

        int64_t ds_id = -1;
        if (!database->addDataset(QStringLiteral("测试"), ds_id, err))
            return false;

        const QStringList class_names = {QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("5")};
        const QStringList colors      = {QStringLiteral("#e6194b"), QStringLiteral("#3cb44b"), QStringLiteral("#911eb4")};
        for (int i = 0; i < class_names.size(); ++i)
        {
            int64_t class_id = -1;
            if (!database->addLabelClass(class_names[i], colors[i], QString(), i, {}, class_id, err))
                return false;
            class_ids.push_back(class_id);
        }

        std::vector<QString> image_paths;
        for (int i = 0; i < 6; ++i)
        {
            const QString img_path = QDir(dir.path()).filePath(QStringLiteral("img_%1.png").arg(i));
            if (!createTestImage(img_path, 640, 480))
                return false;
            image_paths.push_back(img_path);
        }
        if (!database->addImages(ds_id, image_paths, image_ids, err))
            return false;

        std::vector<int64_t>              lbl_img_ids;
        std::vector<int64_t>              lbl_cls_ids;
        std::vector<int64_t>              region_types;
        std::vector<std::vector<uint8_t>> regions;

        auto make_region = [method](const double x, const double y) -> std::vector<uint8_t>
        {
            if (method == static_cast<int>(dltool::core::DeepLearningMethod::AnomalyDetection)
                || method == static_cast<int>(dltool::core::DeepLearningMethod::Segmentation))
            {
                SegLabelData_t seg;
                seg.points = {QPointF(x, y), QPointF(x + 40, y), QPointF(x + 40, y + 30), QPointF(x, y + 30)};
                return seg.toBlob();
            }
            DetLabelData_t det;
            det.x      = x;
            det.y      = y;
            det.width  = 40;
            det.height = 30;
            return det.toBlob();
        };

        // img[0]: 18 labels of class[2] ("5"), 0 labels of class[0] ("1")
        for (int i = 0; i < 18; ++i)
        {
            lbl_img_ids.push_back(image_ids[0]);
            lbl_cls_ids.push_back(class_ids[2]);
            region_types.push_back(method);
            regions.push_back(make_region(10.0 + i * 5.0, 20.0));
        }
        // img[1]: 30 labels across class[0] ("1") and class[1] ("2")
        for (int i = 0; i < 30; ++i)
        {
            lbl_img_ids.push_back(image_ids[1]);
            lbl_cls_ids.push_back(class_ids[i % 2]);
            region_types.push_back(method);
            regions.push_back(make_region(10.0 + i * 5.0, 50.0));
        }

        if (!database->addLabels(lbl_img_ids, lbl_cls_ids, region_types, regions, label_ids, err))
            return false;

        data_manager = std::make_unique<DataManager>(method, database.get(), dir.path());
        data_manager->waitForOperations();
        QCoreApplication::processEvents();
        return data_manager->labelSource()->rowCount() == 48;
    }
};

template <typename Predicate>
QQuickItem *findVisualItem(QQuickItem *root, Predicate predicate)
{
    if (root == nullptr)
        return nullptr;
    if (predicate(root))
        return root;
    for (QQuickItem *child : root->childItems())
    {
        if (QQuickItem *found = findVisualItem(child, predicate))
            return found;
    }
    return nullptr;
}

template <typename Predicate>
QObject *findPopupObject(QQuickWindow *window, Predicate predicate)
{
    if (window == nullptr)
        return nullptr;
    for (QObject *obj : window->findChildren<QObject *>())
    {
        if (predicate(obj))
            return obj;
    }
    if (QQuickItem *content = window->contentItem())
    {
        if (QQuickItem *overlay = content->parentItem())
        {
            for (QObject *obj : overlay->findChildren<QObject *>())
            {
                if (predicate(obj))
                    return obj;
            }
        }
    }
    return nullptr;
}

} // namespace

class TestLabelClassUiFlow : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
            qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
        qputenv("QT_QUICK_CONTROLS_STYLE", QByteArrayLiteral("Basic"));
    }

    void labelClassSelectorRefreshesOnRenameAndRecolor()
    {
        SampleProjectFixture fixture;
        QVERIFY(fixture.init());

        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR));
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR "/qml"));
        engine.rootContext()->setContextProperty(QStringLiteral("testDataManager"), fixture.data_manager.get());
        engine.rootContext()->setContextProperty(QStringLiteral("initialClassId"),
                                                 static_cast<int>(fixture.class_ids[0]));

        const QByteArray qml_source = R"(
            import QtQuick
            import QtQuick.Controls
            import dltool.data
            ApplicationWindow {
                width: 400
                height: 200
                visible: true
                property alias selector: sel
                LabelClassSelector {
                    id: sel
                    labelClassesModel: testDataManager.labelClasses
                    currentClassId: initialClassId
                }
            }
        )";
        engine.loadData(qml_source, QUrl(QStringLiteral("qrc:/test_selector_refresh.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        QObject    *root     = engine.rootObjects().first();
        QQuickItem *selector = root->property("selector").value<QQuickItem *>();
        QVERIFY(selector != nullptr);
        QCOMPARE(selector->property("displayText").toString(), QStringLiteral("1"));
        QCOMPARE(selector->property("_currentColor").value<QColor>(), QColor(QStringLiteral("#e6194b")));

        fixture.data_manager->updateLabelClass(fixture.class_ids[0], QStringLiteral("小电容"),
                                               QStringLiteral("#00ff88"), QString(), 0);
        QTest::qWait(20);

        QCOMPARE(selector->property("displayText").toString(), QStringLiteral("小电容"));
        QCOMPARE(selector->property("_currentColor").value<QColor>(), QColor(QStringLiteral("#00ff88")));
    }

    void filterItemsUpdateOnRename()
    {
        SampleProjectFixture fixture;
        QVERIFY(fixture.init());

        auto *filter_items = fixture.data_manager->labelClassFilterItems();
        QVERIFY(filter_items != nullptr);
        QCOMPARE(filter_items->data(filter_items->index(0, 0), FilterItemsModel::TextRole).toString(),
                 QStringLiteral("1"));

        fixture.data_manager->updateLabelClass(fixture.class_ids[0], QStringLiteral("小电容"),
                                               QStringLiteral("#e6194b"), QString(), 0);

        QCOMPARE(filter_items->data(filter_items->index(0, 0), FilterItemsModel::TextRole).toString(),
                 QStringLiteral("小电容"));
    }

    void classFilterViewEditAndDeleteWork()
    {
        SampleProjectFixture fixture;
        QVERIFY(fixture.init(static_cast<int>(dltool::core::DeepLearningMethod::AnomalyDetection)));

        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR));
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR "/qml"));
        engine.rootContext()->setContextProperty(QStringLiteral("testDataManager"), fixture.data_manager.get());

        const QByteArray qml_source = R"(
            import QtQuick
            import QtQuick.Controls
            import dltool.data
            ApplicationWindow {
                width: 480
                height: 640
                visible: true
                property alias filterView: cfv
                ClassFilterView {
                    id: cfv
                    anchors.fill: parent
                    dataManager: testDataManager
                }
            }
        )";
        engine.loadData(qml_source, QUrl(QStringLiteral("qrc:/test_class_filter_view.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        QQuickWindow *window      = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QQuickItem   *filter_view = window ? window->property("filterView").value<QQuickItem *>() : nullptr;
        QVERIFY(window != nullptr);
        QVERIFY(filter_view != nullptr);
        QTest::qWait(80);

        QQuickItem *first_delegate = nullptr;
        QTRY_VERIFY((first_delegate = findVisualItem(filter_view, [](QQuickItem *item) {
            return item->metaObject() != nullptr
                && QByteArray(item->metaObject()->className()).startsWith("ClassFilterDelegate")
                && item->property("className").toString() == QStringLiteral("1");
        })) != nullptr);

        // 点击修改图标，触发编辑弹窗并提交新名称
        QVERIFY(QMetaObject::invokeMethod(first_delegate, "editClicked"));
        QTest::qWait(50);

        QObject *popup_editor = findPopupObject(window, [](QObject *obj) {
            return obj->metaObject() != nullptr
                && QByteArray(obj->metaObject()->className()).contains("LabelClassEditor")
                && obj->property("visible").toBool();
        });
        QVERIFY2(popup_editor != nullptr, "Clicking edit on ClassFilterDelegate should open LabelClassEditor");
        QVERIFY(popup_editor->setProperty("className", QStringLiteral("小电容")));
        QVERIFY(QMetaObject::invokeMethod(popup_editor, "accepted"));
        QTest::qWait(50);

        QCOMPARE(fixture.data_manager->labelClasses()->getLabelClassName(fixture.class_ids[0]),
                 QStringLiteral("小电容"));

        // 先激活第 2 个类别筛选，再删除该类别，验证不仅成功删除而且自动清理失效的类别筛选
        QQuickItem *second_delegate = findVisualItem(filter_view, [](QQuickItem *item) {
            return item->metaObject() != nullptr
                && QByteArray(item->metaObject()->className()).startsWith("ClassFilterDelegate")
                && item->property("className").toString() == QStringLiteral("2");
        });
        QVERIFY(second_delegate != nullptr);
        QVERIFY(QMetaObject::invokeMethod(second_delegate, "clicked",
                                          Q_ARG(int, static_cast<int>(fixture.class_ids[1]))));
        QVERIFY(fixture.data_manager->globalFilter()->isFilterEnabled(GlobalFilter::FilterType::LabelClass));
        QVERIFY(QMetaObject::invokeMethod(second_delegate, "deleteClicked"));
        QTest::qWait(50);

        QObject *confirm_dialog = findPopupObject(window, [](QObject *obj) {
            return obj->metaObject() != nullptr
                && QByteArray(obj->metaObject()->className()).contains("QuiContentDialog")
                && obj->property("visible").toBool();
        });
        QVERIFY2(confirm_dialog != nullptr, "Clicking delete on ClassFilterDelegate should open QuiContentDialog");
        QVERIFY(QMetaObject::invokeMethod(confirm_dialog, "positiveClicked"));
        QTest::qWait(50);

        QCOMPARE(fixture.data_manager->labelClasses()->rowCount(), 2);
        QCOMPARE(filter_view->property("activeClassId").toInt(), -1);
        QVERIFY(!fixture.data_manager->globalFilter()->isFilterEnabled(GlobalFilter::FilterType::LabelClass));
    }

    void imageLabelsTableSkipsRedundantSignalWhenClassAbsentAndRenameRendersFast()
    {
        SampleProjectFixture fixture;
        QVERIFY(fixture.init(static_cast<int>(dltool::core::DeepLearningMethod::AnomalyDetection)));
        QCoreApplication::processEvents();
        QTRY_VERIFY(fixture.data_manager->labelSource()->rowCount() == 48);

        // 选中包含 18 个 class[2] 标注的 img[0]（不含 class[0]）
        int target_row = -1;
        for (int r = 0; r < fixture.data_manager->imageInstances()->rowCount(); ++r)
        {
            const QModelIndex idx = fixture.data_manager->imageInstances()->index(r, 0);
            if (idx.data(ImageInstancesListModel::ImageIdRole).toLongLong() == fixture.image_ids[0])
            {
                target_row = r;
                break;
            }
        }
        QVERIFY(target_row >= 0);
        auto *img_sel = fixture.data_manager->imageInstances()->selection();
        img_sel->setCurrentIndex(fixture.data_manager->imageInstances()->index(target_row, 0),
                                 QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Current);
        QCOMPARE(fixture.data_manager->imageLabelsTable()->rowCount(), 18);

        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR));
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR "/qml"));
        engine.rootContext()->setContextProperty(QStringLiteral("testDataManager"), fixture.data_manager.get());

        const QByteArray qml_source = R"(
            import QtQuick
            import QtQuick.Controls
            import QtQuick.Layouts
            import dltool.data
            ApplicationWindow {
                width: 1280
                height: 800
                visible: true
                StackLayout {
                    anchors.fill: parent
                    currentIndex: 0
                    LabelPage {
                        dataManager: testDataManager
                    }
                    ReviewPage {
                        dataManager: testDataManager
                    }
                }
            }
        )";
        engine.loadData(qml_source, QUrl(QStringLiteral("qrc:/test_label_rename_render.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        QQuickWindow *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        QTest::qWait(100);

        QSignalSpy table_changed_spy(fixture.data_manager->imageLabelsTable(), &QAbstractItemModel::dataChanged);
        QSignalSpy frame_spy(window, &QQuickWindow::frameSwapped);

        // 也测试通过 LabelClassesViewBase -> LabelClassEditorBase 弹窗提交改名的完整 UI/渲染耗时
        QQuickItem *classes_view = nullptr;
        QTRY_VERIFY((classes_view = findVisualItem(window->contentItem(), [](QQuickItem *item) {
            return item->metaObject() != nullptr
                && QByteArray(item->metaObject()->className()).contains("LabelClassesView");
        })) != nullptr);
        QVERIFY(QMetaObject::invokeMethod(classes_view, "openEditorForClass",
                                          Q_ARG(QVariant, QVariant()),
                                          Q_ARG(QVariant, static_cast<int>(fixture.class_ids[0])),
                                          Q_ARG(QVariant, QStringLiteral("1")),
                                          Q_ARG(QVariant, QStringLiteral("#e6194b")),
                                          Q_ARG(QVariant, QString()),
                                          Q_ARG(QVariant, 0),
                                          Q_ARG(QVariant, QStringLiteral("anomaly"))));
        QTest::qWait(50);

        QObject *popup_editor = findPopupObject(window, [](QObject *obj) {
            return obj->metaObject() != nullptr
                && QByteArray(obj->metaObject()->className()).contains("LabelClassEditor")
                && obj->property("visible").toBool();
        });
        QVERIFY(popup_editor != nullptr);
        QVERIFY(popup_editor->setProperty("className", QStringLiteral("小电容")));

        QElapsedTimer timer;
        timer.start();
        // 改名当前图像中不存在的类别 class[0] ("1" -> "小电容")
        QVERIFY(QMetaObject::invokeMethod(popup_editor, "accepted"));
        const qint64 sync_ms = timer.elapsed();

        QTest::qWait(100);
        const qint64 total_ms = timer.elapsed();
        qInfo() << "Rename absent class via editor: sync_ms=" << sync_ms << "total_with_render_ms=" << total_ms
                << "frames=" << frame_spy.count() << "table_dataChanged=" << table_changed_spy.count();

        QCOMPARE(fixture.data_manager->labelClasses()->getLabelClassName(fixture.class_ids[0]),
                 QStringLiteral("小电容"));
        QVERIFY2(sync_ms < 500, qPrintable(QStringLiteral("accepted() took %1 ms").arg(sync_ms)));
        QCOMPARE(table_changed_spy.count(), 0);

        // 改名当前图像中存在的类别 class[2] ("5" -> "电阻")，应只发 1 次表格刷新
        table_changed_spy.clear();
        fixture.data_manager->updateLabelClass(fixture.class_ids[2], QStringLiteral("电阻"),
                                               QStringLiteral("#911eb4"), QString(), 2);
        QTest::qWait(50);
        QCOMPARE(table_changed_spy.count(), 1);
    }
};

QTEST_MAIN(TestLabelClassUiFlow)
#include "test_LabelClassUiFlow.moc"
