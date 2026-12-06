#include <QDateTime>
#include <QDir>
#include <QTemporaryDir>
#include <QTest>

#include "core/CoreDef.h"
#include "data/DataManager.h"
#include "data/DataViewModels.h"
#include "data/FilterItemsModel.h"
#include "data/GlobalFilter.h"
#include "data/ImageTags.h"
#include "data/LabelData.h"
#include "data/Labels.h"
#include "database/DataBase.h"

using namespace dltool::data;

class TestGlobalFilterTags : public QObject
{
    Q_OBJECT

private slots:
    void testImageTagAndLabelTagSeparation();
    void testLabelTagCrossViewSemantics();
    void testDynamicTagFilterItems();
    void testSelectedLabelsInfoModelDisplaysLabelTag();
    void testSelectedLabelsInfoModelTagReplacement();
    void testSelectedLabelsInfoModelUpdatesOnGlobalFilter();
};

void TestGlobalFilterTags::testImageTagAndLabelTagSeparation()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("tags_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("TagsTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Segmentation),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("dataset_1"), ds_id, err));

    // 添加类别
    int64_t class_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), QStringLiteral(""), 0, {}, class_id, err));

    // 添加图像 1 和 图像 2
    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {QStringLiteral("img1.png"), QStringLiteral("img2.png")}, img_ids, err));
    QCOMPARE(img_ids.size(), 2);
    int64_t img1_id = img_ids[0];
    int64_t img2_id = img_ids[1];

    // 添加标注
    dltool::data::SegLabelData_t seg;
    seg.points = {QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)};
    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels({img1_id, img1_id}, {class_id, class_id},
                               {static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
                                static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation)},
                               {seg.toBlob(), seg.toBlob()}, lbl_ids, err));
    QCOMPARE(lbl_ids.size(), 2);
    int64_t label1_id = lbl_ids[0];
    int64_t label2_id = lbl_ids[1];

    // 添加两个 Tag 类别
    int64_t tag_img_id = -1;
    int64_t tag_lbl_id = -1;
    QVERIFY(database.addTagClass(QStringLiteral("ImgTagA"), {}, tag_img_id, err));
    QVERIFY(database.addTagClass(QStringLiteral("LblTagB"), {}, tag_lbl_id, err));

    // 绑定 Tag:
    // img1 绑定 tag_img_id
    // label1 绑定 tag_lbl_id (注意：同图的 label2 没有绑定任何 tag)
    QVERIFY(database.addTagsToImages({img1_id}, tag_img_id, err));
    QVERIFY(database.addTagsToLabels({label1_id}, tag_lbl_id, err));

    dltool::data::DataManager data_manager(
        static_cast<int>(dltool::core::DeepLearningMethod::Segmentation), &database, dir.path());
    data_manager.waitForOperations();

    GlobalFilter *filter = data_manager.globalFilter();
    QVERIFY(filter != nullptr);

    // 1. 验证按图像 Tag 过滤：仅影响图像，不向标注无条件扩散
    filter->setFilter(GlobalFilter::FilterType::ImageTag, {tag_img_id});
    filter->setFilterEnabled(GlobalFilter::FilterType::ImageTag, true);

    QVERIFY(filter->acceptsImage(img1_id));
    QVERIFY(!filter->acceptsImage(img2_id));

    // 2. 验证按标注 Tag 过滤：
    // - label1 绑定了 tag_lbl_id，应当通过
    // - label2 位于同一张图像上但未绑定 tag_lbl_id，严禁通过！
    filter->clearFilter(GlobalFilter::FilterType::ImageTag);
    filter->setFilterEnabled(GlobalFilter::FilterType::ImageTag, false);

    filter->setFilter(GlobalFilter::FilterType::LabelTag, {tag_lbl_id});
    filter->setFilterEnabled(GlobalFilter::FilterType::LabelTag, true);

    QVERIFY(filter->acceptsLabel(label1_id));
    QVERIFY(!filter->acceptsLabel(label2_id));

    // 3. 验证图像 Tag 对标注的约束继承：
    // 若图像被 ImageTag 过滤排除，其所属标注即使满足 LabelTag 也不可显示
    filter->setFilter(GlobalFilter::FilterType::ImageTag, {99999}); // 不匹配 img1
    filter->setFilterEnabled(GlobalFilter::FilterType::ImageTag, true);

    QVERIFY(!filter->acceptsLabel(label1_id));
    QVERIFY(!filter->acceptsLabel(label2_id));
}

void TestGlobalFilterTags::testLabelTagCrossViewSemantics()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("cross_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("CrossTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Segmentation),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("dataset_1"), ds_id, err));
    int64_t class_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), QStringLiteral(""), 0, {}, class_id, err));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {QStringLiteral("img1.png"), QStringLiteral("img2.png")}, img_ids, err));
    QCOMPARE(img_ids.size(), 2);
    int64_t img1_id = img_ids[0];
    int64_t img2_id = img_ids[1];

    dltool::data::SegLabelData_t seg;
    seg.points = {QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)};
    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels({img1_id, img2_id}, {class_id, class_id},
                               {static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
                                static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation)},
                               {seg.toBlob(), seg.toBlob()}, lbl_ids, err));
    QCOMPARE(lbl_ids.size(), 2);
    int64_t label1_id = lbl_ids[0];
    int64_t label2_id = lbl_ids[1];
    Q_UNUSED(label2_id);

    int64_t tag_lbl_id = -1;
    QVERIFY(database.addTagClass(QStringLiteral("Cluster_2_1"), {}, tag_lbl_id, err));
    QVERIFY(database.addTagsToLabels({label1_id}, tag_lbl_id, err));

    dltool::data::DataManager data_manager(
        static_cast<int>(dltool::core::DeepLearningMethod::Segmentation), &database, dir.path());
    data_manager.waitForOperations();

    GlobalFilter *filter = data_manager.globalFilter();
    QVERIFY(filter != nullptr);

    // 启用 LabelTag: {tag_lbl_id}
    filter->setFilter(GlobalFilter::FilterType::LabelTag, {tag_lbl_id});
    filter->setFilterEnabled(GlobalFilter::FilterType::LabelTag, true);

    // 联动包含：img1 包含带有 tag_lbl_id 的标注，图库应通过
    QVERIFY(filter->acceptsImage(img1_id));
    // img2 没有任何标注拥有 tag_lbl_id，图库应排除
    QVERIFY(!filter->acceptsImage(img2_id));
}

void TestGlobalFilterTags::testDynamicTagFilterItems()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("dyn_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("DynTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Segmentation),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("dataset_1"), ds_id, err));
    int64_t class_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), QStringLiteral(""), 0, {}, class_id, err));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {QStringLiteral("img1.png")}, img_ids, err));
    QCOMPARE(img_ids.size(), 1);
    int64_t img1_id = img_ids[0];

    dltool::data::SegLabelData_t seg;
    seg.points = {QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)};
    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels({img1_id}, {class_id},
                               {static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation)},
                               {seg.toBlob()}, lbl_ids, err));
    QCOMPARE(lbl_ids.size(), 1);
    int64_t label1_id = lbl_ids[0];

    int64_t tag_img_id = -1;
    int64_t tag_lbl_id = -1;
    QVERIFY(database.addTagClass(QStringLiteral("OnlyImage"), {}, tag_img_id, err));
    QVERIFY(database.addTagClass(QStringLiteral("OnlyLabel"), {}, tag_lbl_id, err));

    QVERIFY(database.addTagsToImages({img1_id}, tag_img_id, err));
    QVERIFY(database.addTagsToLabels({label1_id}, tag_lbl_id, err));

    dltool::data::DataManager data_manager(
        static_cast<int>(dltool::core::DeepLearningMethod::Segmentation), &database, dir.path());
    data_manager.waitForOperations();

    // 验证 imageTagFilterItems 仅包含 tag_img_id
    auto *img_filter_items = data_manager.imageTagFilterItems();
    QVERIFY(img_filter_items != nullptr);
    QCOMPARE(img_filter_items->rowCount(), 1);
    QCOMPARE(img_filter_items->data(img_filter_items->index(0, 0), FilterItemsModel::IdRole).toLongLong(), tag_img_id);

    // 验证 labelTagFilterItems 仅包含 tag_lbl_id
    auto *lbl_filter_items = data_manager.labelTagFilterItems();
    QVERIFY(lbl_filter_items != nullptr);
    QCOMPARE(lbl_filter_items->rowCount(), 1);
    QCOMPARE(lbl_filter_items->data(lbl_filter_items->index(0, 0), FilterItemsModel::IdRole).toLongLong(), tag_lbl_id);
}

void TestGlobalFilterTags::testSelectedLabelsInfoModelDisplaysLabelTag()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("info_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("InfoTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Segmentation),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("dataset_1"), ds_id, err));
    int64_t class_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), QStringLiteral(""), 0, {}, class_id, err));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {QStringLiteral("img1.png")}, img_ids, err));
    QCOMPARE(img_ids.size(), 1);
    int64_t img1_id = img_ids[0];

    dltool::data::SegLabelData_t seg;
    seg.points = {QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)};
    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels({img1_id, img1_id}, {class_id, class_id},
                               {static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
                                static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation)},
                               {seg.toBlob(), seg.toBlob()}, lbl_ids, err));
    QCOMPARE(lbl_ids.size(), 2);
    int64_t label1_id = lbl_ids[0];
    int64_t label2_id = lbl_ids[1];
    Q_UNUSED(label2_id);

    int64_t tag_img_id = -1;
    int64_t tag_lbl_id = -1;
    QVERIFY(database.addTagClass(QStringLiteral("ImageQualityBad"), {}, tag_img_id, err));
    QVERIFY(database.addTagClass(QStringLiteral("Cluster_A"), {}, tag_lbl_id, err));

    QVERIFY(database.addTagsToImages({img1_id}, tag_img_id, err));
    QVERIFY(database.addTagsToLabels({label1_id}, tag_lbl_id, err));

    dltool::data::DataManager data_manager(
        static_cast<int>(dltool::core::DeepLearningMethod::Segmentation), &database, dir.path());
    data_manager.waitForOperations();

    auto *info_model = data_manager.selectedLabelsInfo();
    QVERIFY(info_model != nullptr);

    auto *label_instances = data_manager.labelInstances();
    QVERIFY(label_instances != nullptr);

    // 选中 label1 (拥有标注 Tag "Cluster_A")
    int label1_row = -1;
    for (int r = 0; r < label_instances->rowCount(); ++r)
    {
        if (label_instances->data(label_instances->index(r, 0), LabelInstancesViewModel::LabelIdRole).toLongLong() == label1_id)
        {
            label1_row = r;
            break;
        }
    }
    QVERIFY(label1_row >= 0);
    label_instances->selection()->select(label_instances->index(label1_row, 0),
                                         QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    info_model->refresh();

    // 应该显示标注 Tag "Cluster_A"，绝不能显示图像 Tag "ImageQualityBad"
    QVERIFY(info_model->tagText().contains(QStringLiteral("Cluster_A")));
    QVERIFY(!info_model->tagText().contains(QStringLiteral("ImageQualityBad")));
}

namespace {

int findLabelRow(const LabelInstancesViewModel *model, const int64_t label_id)
{
    for (int r = 0; r < model->rowCount(); ++r)
    {
        if (model->data(model->index(r, 0), LabelInstancesViewModel::LabelIdRole).toLongLong() == label_id)
        {
            return r;
        }
    }
    return -1;
}

} // namespace

void TestGlobalFilterTags::testSelectedLabelsInfoModelTagReplacement()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("tag_replace_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("TagReplaceTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Segmentation),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("dataset_1"), ds_id, err));
    int64_t class_id = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("defect"), QStringLiteral("#ff0000"), QStringLiteral(""), 0, {},
                                   class_id, err));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {QStringLiteral("img1.png")}, img_ids, err));
    QCOMPARE(img_ids.size(), 1);
    const int64_t img1_id = img_ids[0];

    dltool::data::SegLabelData_t seg;
    seg.points = {QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)};
    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels({img1_id, img1_id}, {class_id, class_id},
                               {static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
                                static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation)},
                               {seg.toBlob(), seg.toBlob()}, lbl_ids, err));
    QCOMPARE(lbl_ids.size(), 2);
    const int64_t label1_id = lbl_ids[0];
    const int64_t label2_id = lbl_ids[1];

    dltool::data::DataManager data_manager(
        static_cast<int>(dltool::core::DeepLearningMethod::Segmentation), &database, dir.path());
    data_manager.waitForOperations();

    auto *info_model      = data_manager.selectedLabelsInfo();
    auto *label_instances = data_manager.labelInstances();
    auto *image_tags      = data_manager.imageTags();
    QVERIFY(info_model != nullptr);
    QVERIFY(label_instances != nullptr);
    QVERIFY(image_tags != nullptr);

    const int row1 = findLabelRow(label_instances, label1_id);
    const int row2 = findLabelRow(label_instances, label2_id);
    QVERIFY(row1 >= 0);
    QVERIFY(row2 >= 0);

    // 1. 项目无 Tag 时，选中无 Tag 标注：currentTagId 为 -1，tagText 为空
    label_instances->selection()->select(label_instances->index(row1, 0),
                                         QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QCOMPARE(info_model->currentTagId(), static_cast<qint64>(-1));
    QVERIFY(!info_model->multipleTags());
    QVERIFY(info_model->tagText().isEmpty());

    // 2. 添加两个 Tag
    data_manager.addTagClass(QStringLiteral("TagA"));
    data_manager.addTagClass(QStringLiteral("TagB"));
    const int64_t tag_a_id = data_manager.findTagClassId(QStringLiteral("TagA"));
    const int64_t tag_b_id = data_manager.findTagClassId(QStringLiteral("TagB"));
    QVERIFY(tag_a_id >= 0);
    QVERIFY(tag_b_id >= 0);

    // 3. 通过 SelectedLabelsInfoModel 为单个标注设置 TagA
    info_model->changeSelectedLabelsTag(tag_a_id);
    QCOMPARE(info_model->currentTagId(), tag_a_id);
    QVERIFY(!info_model->multipleTags());
    QCOMPARE(info_model->tagText(), QStringLiteral("TagA"));
    QCOMPARE(data_manager.labelTagIds(label1_id), (std::set<int64_t>{tag_a_id}));

    // 4. 追加 TagB 形成单标注多 Tag：应自动刷新并展示 "TagA;TagB"，currentTagId 为 -1
    QVERIFY(data_manager.setLabelsTag({label1_id}, tag_b_id));
    QCOMPARE(info_model->currentTagId(), static_cast<qint64>(-1));
    QVERIFY(!info_model->multipleTags());
    QCOMPARE(info_model->tagText(), QStringLiteral("TagA;TagB"));

    // 5. 同时选中 label1 (TagA;TagB) 与 label2 (无 Tag)：multipleTags 为 true，显示 "不同Tag"
    QItemSelection both_selection;
    both_selection.select(label_instances->index(row1, 0), label_instances->index(row1, 0));
    both_selection.select(label_instances->index(row2, 0), label_instances->index(row2, 0));
    label_instances->selection()->select(both_selection, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QVERIFY(info_model->multipleTags());
    QCOMPARE(info_model->currentTagId(), static_cast<qint64>(-1));
    QCOMPARE(info_model->tagText(), QStringLiteral("不同Tag"));

    // 6. 在多选不同 Tag 状态下选择 TagB：覆盖所有所选标注的原有 Tag 为 TagB
    info_model->changeSelectedLabelsTag(tag_b_id);
    QVERIFY(!info_model->multipleTags());
    QCOMPARE(info_model->currentTagId(), tag_b_id);
    QCOMPARE(info_model->tagText(), QStringLiteral("TagB"));
    QCOMPARE(data_manager.labelTagIds(label1_id), (std::set<int64_t>{tag_b_id}));
    QCOMPARE(data_manager.labelTagIds(label2_id), (std::set<int64_t>{tag_b_id}));

    // 验证数据库持久化一致性
    std::vector<int64_t> db_img_ids;
    std::vector<std::vector<int64_t>> db_img_tags;
    std::vector<int64_t> db_lbl_ids;
    std::vector<std::vector<int64_t>> db_lbl_tags;
    QVERIFY(database.getAllTags(db_img_ids, db_img_tags, db_lbl_ids, db_lbl_tags, err));
    QCOMPARE(db_lbl_ids.size(), size_t(2));
    for (const auto &tags_vec : db_lbl_tags)
    {
        QCOMPARE(tags_vec, (std::vector<int64_t>{tag_b_id}));
    }

    // 7. 重命名 TagB 后自动刷新
    QVERIFY(data_manager.updateTagClass(tag_b_id, QStringLiteral("TagB_Renamed")));
    QCOMPARE(info_model->tagText(), QStringLiteral("TagB_Renamed"));

    // 8. 删除 TagB 后自动刷新为空
    QVERIFY(data_manager.deleteTagClass(tag_b_id));
    QCOMPARE(info_model->currentTagId(), static_cast<qint64>(-1));
    QVERIFY(!info_model->multipleTags());
    QVERIFY(info_model->tagText().isEmpty());
}

void TestGlobalFilterTags::testSelectedLabelsInfoModelUpdatesOnGlobalFilter()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString project_path = QDir(dir.path()).filePath(QStringLiteral("filter_sync_test.dlpro"));
    dltool::database::ProjectDataBase database(project_path);
    QString err;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVERIFY(database.initProject(QStringLiteral("FilterSyncTest"),
                                 static_cast<int>(dltool::core::DeepLearningMethod::Segmentation),
                                 project_path, QStringLiteral("desc"), dir.path(), now, now, err));

    int64_t ds_id = -1;
    QVERIFY(database.addDataset(QStringLiteral("dataset_1"), ds_id, err));
    int64_t class_a = -1;
    int64_t class_b = -1;
    QVERIFY(database.addLabelClass(QStringLiteral("class_a"), QStringLiteral("#ff0000"), QStringLiteral(""), 0, {},
                                   class_a, err));
    QVERIFY(database.addLabelClass(QStringLiteral("class_b"), QStringLiteral("#00ff00"), QStringLiteral(""), 1, {},
                                   class_b, err));

    std::vector<int64_t> img_ids;
    QVERIFY(database.addImages(ds_id, {QStringLiteral("img1.png"), QStringLiteral("img2.png")}, img_ids, err));
    QCOMPARE(img_ids.size(), 2);
    const int64_t img1_id = img_ids[0];
    const int64_t img2_id = img_ids[1];

    dltool::data::SegLabelData_t seg;
    seg.points = {QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)};
    std::vector<int64_t> lbl_ids;
    QVERIFY(database.addLabels(
        {img1_id, img1_id, img2_id, img2_id},
        {class_a, class_a, class_b, class_b},
        {static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
         static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
         static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation),
         static_cast<int64_t>(dltool::core::DeepLearningMethod::Segmentation)},
        {seg.toBlob(), seg.toBlob(), seg.toBlob(), seg.toBlob()}, lbl_ids, err));
    QCOMPARE(lbl_ids.size(), 4);

    dltool::data::DataManager data_manager(
        static_cast<int>(dltool::core::DeepLearningMethod::Segmentation), &database, dir.path());
    data_manager.waitForOperations();

    auto *filter          = data_manager.globalFilter();
    auto *info_model      = data_manager.selectedLabelsInfo();
    auto *label_instances = data_manager.labelInstances();
    QVERIFY(filter != nullptr);
    QVERIFY(info_model != nullptr);
    QVERIFY(label_instances != nullptr);
    QCOMPARE(label_instances->rowCount(), 4);

    const int row_l1 = findLabelRow(label_instances, lbl_ids[0]);
    const int row_l2 = findLabelRow(label_instances, lbl_ids[1]);
    const int row_l3 = findLabelRow(label_instances, lbl_ids[2]);
    QVERIFY(row_l1 >= 0 && row_l2 >= 0 && row_l3 >= 0);

    // 1. 选中 img1 的两个标注和 img2 的一个标注 -> 3/4，图像显示"不同图像"
    QItemSelection sel;
    sel.select(label_instances->index(row_l1, 0), label_instances->index(row_l1, 0));
    sel.select(label_instances->index(row_l2, 0), label_instances->index(row_l2, 0));
    sel.select(label_instances->index(row_l3, 0), label_instances->index(row_l3, 0));
    label_instances->selection()->select(sel, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QVERIFY(info_model->hasSelection());
    QCOMPARE(info_model->selectedCount(), 3);
    QCOMPARE(info_model->totalCount(), 4);
    QCOMPARE(info_model->imageText(), QStringLiteral("不同图像"));

    // 2. 顶部文件名过滤仅保留 img1.png -> 部分选中项保留：2/2，图像变为 img1.png
    filter->setFileNameFilterText(QStringLiteral("img1.png"));
    QVERIFY(info_model->hasSelection());
    QCOMPARE(info_model->selectedCount(), 2);
    QCOMPARE(info_model->totalCount(), 2);
    QCOMPARE(info_model->imageText(), QStringLiteral("img1.png"));

    // 3. 过滤条件改为仅保留 class_b（使当前选中的 class_a 标注全部被过滤掉，但仍有 2 条其他标注可见）
    filter->clearAllFilters();
    label_instances->selection()->select(
        label_instances->index(findLabelRow(label_instances, lbl_ids[0]), 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QCOMPARE(info_model->selectedCount(), 1);
    QCOMPARE(info_model->totalCount(), 4);

    filter->setFilter(GlobalFilter::FilterType::ImageLabelClass, {class_b});
    filter->setFilterEnabled(GlobalFilter::FilterType::ImageLabelClass, true);
    QVERIFY(!info_model->hasSelection());
    QCOMPARE(info_model->selectedCount(), 0);
    QCOMPARE(info_model->totalCount(), 2);

    // 4. 清除筛选后，totalCount 应恢复为 4，选中仍为 0
    filter->clearAllFilters();
    QVERIFY(!info_model->hasSelection());
    QCOMPARE(info_model->selectedCount(), 0);
    QCOMPARE(info_model->totalCount(), 4);

    // 5. 选中全部 class_a（2/4），再筛选 class_a：所有选中项都在且位置不变，totalCount 仍须同步变为 2/2
    QItemSelection class_a_sel;
    class_a_sel.select(label_instances->index(findLabelRow(label_instances, lbl_ids[0]), 0),
                       label_instances->index(findLabelRow(label_instances, lbl_ids[0]), 0));
    class_a_sel.select(label_instances->index(findLabelRow(label_instances, lbl_ids[1]), 0),
                       label_instances->index(findLabelRow(label_instances, lbl_ids[1]), 0));
    label_instances->selection()->select(class_a_sel, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QCOMPARE(info_model->selectedCount(), 2);
    QCOMPARE(info_model->totalCount(), 4);

    filter->setFilter(GlobalFilter::FilterType::ImageLabelClass, {class_a});
    filter->setFilterEnabled(GlobalFilter::FilterType::ImageLabelClass, true);
    QVERIFY(info_model->hasSelection());
    QCOMPARE(info_model->selectedCount(), 2);
    QCOMPARE(info_model->totalCount(), 2);
}

QTEST_MAIN(TestGlobalFilterTags)
#include "test_GlobalFilterTags.moc"
