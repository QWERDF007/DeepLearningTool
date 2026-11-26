#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

#include "core/CoreDef.h"
#include "data/CategoryStatisticsCalculator.h"
#include "data/DataManager.h"
#include "data/DistributionHeatmapCalculator.h"
#include "data/Images.h"
#include "data/LabelData.h"
#include "data/Labels.h"
#include "database/DataBase.h"

using namespace dltool::data;

namespace {

bool createTestImage(const QString &path, const int width, const int height)
{
    QImage img(width, height, QImage::Format_RGB888);
    img.fill(Qt::black);
    return img.save(path, "PNG");
}

int sumCellCounts(const DistributionHeatmapData &heatmap)
{
    int sum = 0;
    for (const HeatmapCell &cell : heatmap.cells)
    {
        sum += cell.count;
    }
    return sum;
}

} // namespace

class TestDistributionHeatmapCalculator : public QObject
{
    Q_OBJECT

private slots:
    void testImageDimensionsLinearAndSingleSize();
    void testBoxDimensionsLogBinsAndBoxCentersNormalized();
    void testClassificationSkipsInstanceHeatmaps();
    void testFilteredSourceMatchesPredicates();
};

void TestDistributionHeatmapCalculator::testImageDimensionsLinearAndSingleSize()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("img_dim_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("ImgDimTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Detection),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds"), ds_id, err));

    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("img1.png"));
    const QString p2 = QDir(dir.path()).filePath(QStringLiteral("img2.png"));
    const QString p3 = QDir(dir.path()).filePath(QStringLiteral("img3.png"));
    QVERIFY(createTestImage(p1, 100, 200));
    QVERIFY(createTestImage(p2, 400, 600));
    QVERIFY(createTestImage(p3, 400, 600));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {p1, p2, p3}, img_ids, err));
    QCOMPARE(img_ids.size(), size_t(3));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Detection), &database, dir.path());
    dm.waitForOperations();

    QHash<int64_t, QSize> sizes;
    sizes.insert(img_ids[0], QSize(100, 200));
    sizes.insert(img_ids[1], QSize(400, 600));
    sizes.insert(img_ids[2], QSize(400, 600));

    const DistributionHeatmapsResult res = calculateDistributionHeatmaps(
        dm.labelSource(), dm.imageSource(), sizes, CategoryStatisticsSource::AllData, dm.method());

    QVERIFY(res.image_dimensions.valid());
    QCOMPARE(res.image_dimensions.x_edges.size(), size_t(33));
    QCOMPARE(res.image_dimensions.y_edges.size(), size_t(33));
    QCOMPARE(res.image_dimensions.total_count, 3);
    QCOMPARE(res.image_dimensions.peak_count, 2);
    QCOMPARE(res.image_dimensions.missing_size_count, 0);
    QCOMPARE(sumCellCounts(res.image_dimensions), 3);

    // 单尺寸 + 缺失尺寸
    QHash<int64_t, QSize> single_sizes;
    single_sizes.insert(img_ids[0], QSize(256, 256));
    single_sizes.insert(img_ids[1], QSize(256, 256));
    // img_ids[2] 故意不放入缓存以验证 missing_size_count
    const DistributionHeatmapsResult single_res = calculateDistributionHeatmaps(
        dm.labelSource(), dm.imageSource(), single_sizes, CategoryStatisticsSource::AllData, dm.method());
    QVERIFY(single_res.image_dimensions.valid());
    QCOMPARE(single_res.image_dimensions.x_edges.size(), size_t(2));
    QCOMPARE(single_res.image_dimensions.y_edges.size(), size_t(2));
    QCOMPARE(single_res.image_dimensions.total_count, 2);
    QCOMPARE(single_res.image_dimensions.peak_count, 2);
    QCOMPARE(single_res.image_dimensions.missing_size_count, 1);
}

void TestDistributionHeatmapCalculator::testBoxDimensionsLogBinsAndBoxCentersNormalized()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("box_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("BoxTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Segmentation),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds"), ds_id, err));
    int64_t cls_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), {}, 0, {}, cls_id, err));

    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("img1.png"));
    QVERIFY(createTestImage(p1, 200, 100));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {p1}, img_ids, err));
    QCOMPARE(img_ids.size(), size_t(1));

    // 多边形 1: 外接矩形 [0, 0, 10, 20] -> center = (5/200, 10/100) = (0.025, 0.10)
    SegLabelData_t poly1;
    poly1.points = {QPointF(0, 0), QPointF(10, 0), QPointF(10, 20), QPointF(0, 20)};
    poly1.x      = 0;
    poly1.y      = 0;
    poly1.width  = 10;
    poly1.height = 20;

    // 多边形 2: 外接矩形 [100, 20, 100, 80] -> center = (150/200, 60/100) = (0.75, 0.60)
    SegLabelData_t poly2;
    poly2.points = {QPointF(100, 20), QPointF(200, 20), QPointF(200, 100), QPointF(100, 100)};
    poly2.x      = 100;
    poly2.y      = 20;
    poly2.width  = 100;
    poly2.height = 80;

    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels({img_ids[0], img_ids[0]}, {cls_id, cls_id},
                               {static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
                                static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation)},
                               {poly1.toBlob(), poly2.toBlob()}, lbl_ids, err));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Segmentation), &database, dir.path());
    dm.waitForOperations();

    QHash<int64_t, QSize> sizes;
    sizes.insert(img_ids[0], QSize(200, 100));

    const DistributionHeatmapsResult res = calculateDistributionHeatmaps(
        dm.labelSource(), dm.imageSource(), sizes, CategoryStatisticsSource::AllData, dm.method());

    // box_dimensions: 对数等比 32 区间 (33 边界)
    QVERIFY(res.box_dimensions.valid());
    QCOMPARE(res.box_dimensions.x_edges.size(), size_t(33));
    QCOMPARE(res.box_dimensions.y_edges.size(), size_t(33));
    QCOMPARE(res.box_dimensions.total_count, 2);
    QCOMPARE(sumCellCounts(res.box_dimensions), 2);
    QVERIFY(std::abs(res.box_dimensions.x_edges.front() - 10.0) < 1e-6);
    QVERIFY(std::abs(res.box_dimensions.x_edges.back() - 100.0) < 1e-6);
    const double ratio0 = res.box_dimensions.x_edges[1] / res.box_dimensions.x_edges[0];
    const double ratio1 = res.box_dimensions.x_edges[2] / res.box_dimensions.x_edges[1];
    QVERIFY(std::abs(ratio0 - ratio1) < 1e-6);

    // box_centers: [0, 1] 32x32 网格
    QVERIFY(res.box_centers.valid());
    QCOMPARE(res.box_centers.x_edges.size(), size_t(33));
    QCOMPARE(res.box_centers.y_edges.size(), size_t(33));
    QCOMPARE(res.box_centers.x_edges.front(), 0.0);
    QCOMPARE(res.box_centers.x_edges.back(), 1.0);
    QCOMPARE(res.box_centers.total_count, 2);
    QCOMPARE(sumCellCounts(res.box_centers), 2);

    // (0.025, 0.10) -> bin (0, 3); (0.75, 0.60) -> bin (24, 19)
    bool found_p1 = false;
    bool found_p2 = false;
    for (const HeatmapCell &cell : res.box_centers.cells)
    {
        if (cell.x == 0 && cell.y == 3 && cell.count == 1)
            found_p1 = true;
        if (cell.x == 24 && cell.y == 19 && cell.count == 1)
            found_p2 = true;
    }
    QVERIFY(found_p1);
    QVERIFY(found_p2);
}

void TestDistributionHeatmapCalculator::testClassificationSkipsInstanceHeatmaps()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("cls_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("ClsTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Classification),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds"), ds_id, err));
    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("img1.png"));
    QVERIFY(createTestImage(p1, 320, 240));
    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {p1}, img_ids, err));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Classification), &database, dir.path());
    dm.waitForOperations();

    QHash<int64_t, QSize> sizes;
    sizes.insert(img_ids[0], QSize(320, 240));

    const DistributionHeatmapsResult res = calculateDistributionHeatmaps(
        dm.labelSource(), dm.imageSource(), sizes, CategoryStatisticsSource::AllData, dm.method());
    QVERIFY(res.image_dimensions.valid());
    QVERIFY(!res.box_dimensions.valid());
    QVERIFY(!res.box_centers.valid());
    QCOMPARE(res.box_dimensions.total_count, 0);
    QCOMPARE(res.box_centers.total_count, 0);
}

void TestDistributionHeatmapCalculator::testFilteredSourceMatchesPredicates()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("filter_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("FilterTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Detection),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("ds"), ds_id, err));
    int64_t cls_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("obj"), QStringLiteral("#00ff00"), {}, 0, {}, cls_id, err));

    const QString p1 = QDir(dir.path()).filePath(QStringLiteral("img1.png"));
    const QString p2 = QDir(dir.path()).filePath(QStringLiteral("img2.png"));
    QVERIFY(createTestImage(p1, 100, 100));
    QVERIFY(createTestImage(p2, 200, 200));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {p1, p2}, img_ids, err));

    DetLabelData_t box1;
    box1.x      = 10;
    box1.y      = 10;
    box1.width  = 20;
    box1.height = 20;
    DetLabelData_t box2;
    box2.x      = 20;
    box2.y      = 20;
    box2.width  = 40;
    box2.height = 40;

    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels({img_ids[0], img_ids[1]}, {cls_id, cls_id},
                               {static_cast<int64_t>(dltool::core::DeepLearningMethod::Detection),
                                static_cast<int64_t>(dltool::core::DeepLearningMethod::Detection)},
                               {box1.toBlob(), box2.toBlob()}, lbl_ids, err));

    DataManager dm(static_cast<int>(dltool::core::DeepLearningMethod::Detection), &database, dir.path());
    dm.waitForOperations();

    QHash<int64_t, QSize> sizes;
    sizes.insert(img_ids[0], QSize(100, 100));
    sizes.insert(img_ids[1], QSize(200, 200));

    const int64_t kept_img   = img_ids[1];
    const int64_t kept_label = lbl_ids[1];

    const DistributionHeatmapsResult res = calculateDistributionHeatmaps(
        dm.labelSource(), dm.imageSource(), sizes, CategoryStatisticsSource::FilteredData, dm.method(),
        [kept_img](const int64_t image_id, const int64_t) { return image_id == kept_img; },
        [kept_label](const int64_t label_id, const int64_t, const int64_t) { return label_id == kept_label; });

    QCOMPARE(res.image_dimensions.total_count, 1);
    QCOMPARE(res.box_dimensions.total_count, 1);
    QCOMPARE(res.box_centers.total_count, 1);
    QCOMPARE(res.image_dimensions.x_edges.front(), 199.5);
    QCOMPARE(res.image_dimensions.x_edges.back(), 200.5);
}

QTEST_MAIN(TestDistributionHeatmapCalculator)
#include "test_DistributionHeatmapCalculator.moc"
