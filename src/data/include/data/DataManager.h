#pragma once

#include "CategoryStatisticsModel.h"
#include "DataIO.h"
#include "DataOperationWorkflow.h"
#include "DataViewModels.h"
#include "DatasetExportSource.h"
#include "Datasets.h"
#include "FilterItemsModel.h"
#include "GlobalFilter.h"
#include "ImageTags.h"
#include "Images.h"
#include "ImportDatabaseWriter.h"
#include "LabelClasses.h"
#include "Labels.h"
#include "ShortcutManager.h"
#include "dltool/data/Export.h"

#include <QElapsedTimer>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QtQml>
#include <functional>
#include <map>
#include <memory>
#include <vector>
class QQmlApplicationEngine;

namespace dltool::database {
class ProjectDataBase;
} // namespace dltool::database

namespace dltool::data {

class DataExportService;
class DataImportService;
class ImageTransferService;
class DatasetSplitService;
class ClusterWritebackService;
struct DataManagerServices;

class DATA_API DataManager : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(DataManager)
    QML_UNCREATABLE("Can not create DataManager directly!")
    Q_PROPERTY(DatasetsListModel *datasets READ datasets CONSTANT FINAL)
    Q_PROPERTY(ImageInstancesListModel *imageSource READ imageSource CONSTANT FINAL)
    Q_PROPERTY(ImageInstancesViewModel *imageInstances READ imageInstances CONSTANT FINAL)
    Q_PROPERTY(LabelClassesListModel *labelClasses READ labelClasses CONSTANT FINAL)
    Q_PROPERTY(ImageTagsListModel *imageTags READ imageTags CONSTANT FINAL)
    Q_PROPERTY(ShortcutManager *shortcutManager READ shortcutManager CONSTANT FINAL)
    Q_PROPERTY(LabelInstancesListModel *labelSource READ labelSource CONSTANT FINAL)
    Q_PROPERTY(LabelInstancesViewModel *labelInstances READ labelInstances CONSTANT FINAL)
    Q_PROPERTY(SelectedLabelsInfoModel *selectedLabelsInfo READ selectedLabelsInfo CONSTANT FINAL)
    Q_PROPERTY(ImageLabelsListModel *imageLabelsList READ imageLabelsList CONSTANT FINAL)
    Q_PROPERTY(ImageLabelsTableModel *imageLabelsTable READ imageLabelsTable CONSTANT FINAL)
    Q_PROPERTY(ImageInfoListModel *imageInfo READ imageInfo CONSTANT FINAL)
    Q_PROPERTY(GlobalFilter *globalFilter READ globalFilter CONSTANT FINAL)
    Q_PROPERTY(DatasetFilterItemsModel *datasetFilterItems READ datasetFilterItems CONSTANT FINAL)
    Q_PROPERTY(TagFilterItemsModel *imageTagFilterItems READ imageTagFilterItems CONSTANT FINAL)
    Q_PROPERTY(TagFilterItemsModel *labelTagFilterItems READ labelTagFilterItems CONSTANT FINAL)
    Q_PROPERTY(LabelClassFilterItemsModel *labelClassFilterItems READ labelClassFilterItems CONSTANT FINAL)
    Q_PROPERTY(CustomFilterItemsModel *customFilterItems READ customFilterItems CONSTANT FINAL)
    Q_PROPERTY(CategoryStatisticsModel *categoryStatisticsModel READ categoryStatisticsModel CONSTANT FINAL)
    Q_PROPERTY(int method READ method CONSTANT FINAL)
    Q_PROPERTY(QString providerCacheKey READ providerCacheKey CONSTANT FINAL)
    Q_PROPERTY(bool datasetDeletionRunning READ datasetDeletionRunning NOTIFY datasetDeletionRunningChanged FINAL)
    Q_PROPERTY(bool imageOperationRunning READ imageOperationRunning NOTIFY imageOperationRunningChanged FINAL)
    Q_PROPERTY(bool dataOperationRunning READ dataOperationRunning NOTIFY dataOperationRunningChanged FINAL)

public:
    using ImportFinishedHandler    = std::function<void(bool, const QString &)>;
    using ImageOperationCompletion = std::function<void(bool, const QString &)>;

    DataManager(const int method, dltool::database::ProjectDataBase *database, const QString &project_dir,
                QObject *parent = nullptr);
    ~DataManager();

    /**
     * @brief 关闭写入入口并向所有进行中的数据操作请求取消。
     *
     * 在项目开始关闭时立即调用，确保等待期间不再接受新数据或新任务。
     */
    void beginShutdown();

    /**
     * @brief 关闭项目数据工作区并等待所有后台操作退出。
     *
     * 该函数是幂等的。调用返回后，DataManager 的后台 worker 不再读取其
     * 子 Model 或发布项目结果；项目随后才可以释放数据模型和数据库。
     */
    void shutdown();

    /**
     * @brief 等待当前数据操作及其 GUI 完成回调全部收敛。
     *
     * 仅供项目关闭前仍需等待数据操作后续步骤的项目内协调器使用；该函数
     * 不进入关闭状态，也不会主动取消操作。
     */
    void waitForOperations();

    DatasetsListModel *datasets() const
    {
        return datasets_;
    }

    ImageInstancesViewModel *imageInstances() const
    {
        return image_instances_;
    }

    /**
     * @brief 返回图像原始数据模型。
     *
     * 仅供 data 模块内部、图像提供器和派生统计读取完整数据；QML 一律使用
     * imageInstances() 返回的可见代理模型。
     */
    ImageInstancesListModel *imageSource() const
    {
        return image_source_;
    }

    LabelClassesListModel *labelClasses() const
    {
        return label_classes_;
    }

    ImageTagsListModel *imageTags() const
    {
        return image_tags_;
    }

    ShortcutManager *shortcutManager() const
    {
        return shortcut_manager_;
    }

    LabelInstancesViewModel *labelInstances() const
    {
        return label_instances_;
    }

    SelectedLabelsInfoModel *selectedLabelsInfo() const
    {
        return selected_labels_info_;
    }

    /**
     * @brief 返回标注原始数据模型。
     */
    LabelInstancesListModel *labelSource() const
    {
        return label_source_;
    }

    ImageLabelsListModel *imageLabelsList() const
    {
        return image_labels_list_;
    }

    ImageLabelsTableModel *imageLabelsTable() const
    {
        return image_labels_table_;
    }

    ImageInfoListModel *imageInfo() const
    {
        return image_info_;
    }

    GlobalFilter *globalFilter() const
    {
        return global_filter_;
    }

    DatasetFilterItemsModel *datasetFilterItems() const
    {
        return dataset_filter_items_;
    }

    TagFilterItemsModel *imageTagFilterItems() const
    {
        return image_tag_filter_items_;
    }

    TagFilterItemsModel *labelTagFilterItems() const
    {
        return label_tag_filter_items_;
    }

    LabelClassFilterItemsModel *labelClassFilterItems() const
    {
        return label_class_filter_items_;
    }

    CustomFilterItemsModel *customFilterItems() const
    {
        return custom_filter_items_;
    }

    CategoryStatisticsModel *categoryStatisticsModel() const
    {
        return category_statistics_model_;
    }

    int method() const
    {
        return method_;
    }

    QString projectDir() const;
    QString providerCacheKey() const;

    bool datasetDeletionRunning() const
    {
        return dataset_deletion_running_;
    }

    bool imageOperationRunning() const;

    bool dataOperationRunning() const
    {
        return data_operation_running_;
    }

    /**
     * @brief Whether a batched data import is currently writing data on the GUI thread.
     *
     * Consumers which derive expensive, project-wide statistics from model change
     * notifications use this to defer their work until dataImportFinished.
     */
    bool importRunning() const;

    Q_INVOKABLE QList<QString> getAllDatasetsName() const;
    Q_INVOKABLE std::vector<int64_t> getAllDatasetIds() const;
    Q_INVOKABLE std::vector<int64_t> getAllLabelClassIds() const;

    Q_INVOKABLE int     getDatasetId(const QString &dataset_name) const;
    Q_INVOKABLE QString getDatasetName(const int dataset_id) const;

    Q_INVOKABLE QString isValidName(const QString &name) const;
    Q_INVOKABLE QString isValidDatasetName(const QString &name, const int64_t dataset_id = -1) const;
    Q_INVOKABLE QString isValidClassName(const QString &name, const int64_t label_class_id = -1) const;
    Q_INVOKABLE QString isValidTagName(const QString &name, const int64_t tag_id = -1) const;
    Q_INVOKABLE QString isValidTag(const QString &name, const QString &shortcut, const int64_t tag_id = -1) const;

    Q_INVOKABLE void addDataset(const QString &name);
    Q_INVOKABLE void updateDataset(const int64_t dataset_id, const QString &name);
    Q_INVOKABLE void deleteDatasets(const std::vector<int64_t> &dataset_ids);

    /**
     * @brief 确保数据集存在，并在内存模型中同步发布新数据集。
     *
     * This is reserved for a short foreground coordination step. Large data
     * operations must continue to use DataOperationWorkflow.
     */
    bool ensureDataset(const QString &name, int64_t &dataset_id, QString &err_msg);

    Q_INVOKABLE void importData(const int64_t dataset_id, const int data_format, const QString &image_dir,
                                const QString &data_dir);
    Q_INVOKABLE void scanImportLabelClasses(const int data_format, const QString &image_dir, const QString &data_dir);
    Q_INVOKABLE void importDataWithLabelClassGroups(const int64_t dataset_id, const int data_format,
                                                    const QString &image_dir, const QString &data_dir,
                                                    const QVariantMap &label_class_groups);
    Q_INVOKABLE void exportDatasets(const std::vector<int64_t> &dataset_ids, const int data_format,
                                    const QString &output_dir, const QVariantMap &options = {});
    Q_INVOKABLE void cancelDataOperation();

    Q_INVOKABLE void deleteSelectedImages();
    Q_INVOKABLE void copyToDataset(const std::vector<int64_t> &image_ids, const int64_t dataset_id);
    Q_INVOKABLE void moveToDataset(const std::vector<int64_t> &image_ids, const int64_t dataset_id);

    bool copyToDatasetAsync(const std::vector<int64_t> &image_ids, int64_t dataset_id, QObject *callback_context,
                            ImageOperationCompletion completion, bool notify_user = true);
    bool moveToDatasetAsync(const std::vector<int64_t> &image_ids, int64_t dataset_id, QObject *callback_context,
                            ImageOperationCompletion completion, bool notify_user = true);

    struct ClusterTargetData
    {
        QString              target_dataset_name;
        std::vector<int64_t> image_ids;
    };

    struct ClusterWritebackRequest
    {
        std::vector<ClusterTargetData> targets;
        bool                           is_copy{false};
    };

    struct ClusterWritebackResult
    {
        bool                             success{false};
        bool                             cancelled{false};
        QString                          error;
        size_t                           moved_image_count{0};
        size_t                           copied_image_count{0};
        size_t                           target_dataset_count{0};
        std::vector<int64_t>             created_dataset_ids;
        std::map<QString, int64_t>       dataset_ids_by_name;
        std::vector<LoadedImageInstance> copied_images;
        std::vector<LoadedLabelInstance> copied_labels;
    };

    using ClusterWritebackCompletion = std::function<void(const ClusterWritebackResult &result)>;

    bool             writebackClusterAsync(const ClusterWritebackRequest &request, QObject *callback_context,
                                           ClusterWritebackCompletion completion);
    Q_INVOKABLE void splitDataset(const int64_t dataset_id, const double train_ratio, const double validation_ratio,
                                  const double test_ratio, const bool use_validation);

    Q_INVOKABLE void addLabelClass(const QString &name, const QString &color, const QString &shortcut);
    Q_INVOKABLE void addLabelClassWithGroup(const QString &name, const QString &color, const QString &shortcut,
                                            const QString &group);

    /**
     * @brief 更新标签类别的名称、颜色、快捷键、序号索引
     * @param label_class_id
     * @param name
     * @param color
     * @param shortcut
     * @param ordinal_index
     */
    Q_INVOKABLE void updateLabelClass(const int64_t label_class_id, const QString &name, const QString &color,
                                      const QString &shortcut, const int64_t ordinal_index);
    Q_INVOKABLE void updateLabelClassWithGroup(const int64_t label_class_id, const QString &name, const QString &color,
                                               const QString &shortcut, const int64_t ordinal_index,
                                               const QString &group);
    Q_INVOKABLE void updateLabelClassGroup(const int64_t label_class_id, const QString &group);
    Q_INVOKABLE void deleteLabelClass(const int64_t label_class_id);

    Q_INVOKABLE void addLabels(const std::vector<int64_t> &image_ids, const std::vector<int64_t> &label_class_ids,
                               const std::vector<QVariantMap> &data);
    bool addLabelsWithIds(const std::vector<int64_t> &image_ids, const std::vector<int64_t> &label_class_ids,
                          const std::vector<QVariantMap> &data, std::vector<int64_t> *added_label_ids,
                          QString *err_msg = nullptr);
    Q_INVOKABLE bool addLabel(const int64_t image_id, const int64_t label_class_id, const QVariantMap &data);

    enum ShapeAction
    {
        ToMask    = 1,
        ToPolygon = 2,
        Merge     = 4,
        Split     = 8
    };
    Q_ENUM(ShapeAction)
    Q_INVOKABLE int         shapeActionsFor(const std::vector<int64_t> &ids) const;
    Q_INVOKABLE bool        convertLabelsToMask(const std::vector<int64_t> &ids);
    Q_INVOKABLE bool        convertLabelsToPolygon(const std::vector<int64_t> &ids);
    Q_INVOKABLE bool        mergeSelectedLabels(const std::vector<int64_t> &ids);
    Q_INVOKABLE bool        splitMaskLabel(int64_t id);
    Q_INVOKABLE bool        updateLabels(const std::vector<int64_t> &label_ids, const std::vector<QVariantMap> &data);
    Q_INVOKABLE void        updateLabelsClass(const std::vector<int64_t> &label_ids,
                                              const std::vector<int64_t> &label_class_ids);
    Q_INVOKABLE void        deleteLabels(const std::vector<int64_t> &label_ids);
    Q_INVOKABLE void        duplicateSelectedLabels();
    Q_INVOKABLE bool        setImageLabelClass(const int64_t image_id, const int64_t label_class_id);
    Q_INVOKABLE QVariantMap getImageLevelLabelData(const int64_t image_id) const;
    Q_INVOKABLE void        refreshAnomalyImageClassesFromPolygons(const std::vector<int64_t> &image_ids,
                                                                   bool                        only_unset = false);

    Q_INVOKABLE void    addTagClass(const QString &name, const QString &shortcut = {});
    Q_INVOKABLE bool    updateTagClass(const int64_t tag_id, const QString &name, const QString &shortcut = {});
    Q_INVOKABLE int64_t findTagClassId(const QString &name) const;
    Q_INVOKABLE bool    setLabelsTag(const std::vector<int64_t> &label_ids, const int64_t tag_id);
    Q_INVOKABLE bool    replaceLabelsTag(const std::vector<int64_t> &label_ids, const int64_t tag_id);
    std::set<int64_t>   labelTagIds(const int64_t label_id) const;
    Q_INVOKABLE bool    deleteTagClass(const int64_t tag_id);

    /**
     * @brief 初始化 QML 引擎，注册图像提供器
     * @param engine QML 应用引擎指针
     */
    void initializeQmlEngine(QQmlApplicationEngine *engine);

    Q_INVOKABLE QString getImageName(const int64_t image_id) const;
    Q_INVOKABLE QString getImagePath(const int64_t image_id) const;
    Q_INVOKABLE QString getImageDatasetName(const int64_t image_id) const;
    Q_INVOKABLE QString getImageTagName(const int64_t image_id) const;
    Q_INVOKABLE QString getLabelTagName(const int64_t label_id) const;

    /**
     * @brief 线程安全地查询图像尺寸,复用打开项目时后台预取的缓存。
     * @param image_id 图像 ID。
     * @return 图像尺寸,无效时返回空 QSize。
     */
    Q_INVOKABLE QSize imageSize(const int64_t image_id) const;

    /**
     * @brief 返回评估可用的图像尺寸缓存快照，不执行文件 I/O。
     */
    QHash<int64_t, QSize> imageDimensionsSnapshot() const;

    std::vector<int64_t> selectedImageIds() const;
    std::vector<int64_t> allImageIds() const;

    Q_INVOKABLE std::vector<int64_t> imageIdsForDatasets(const std::vector<int64_t> &dataset_ids) const;

    QString imagePath(int64_t image_id) const;

    Q_INVOKABLE int64_t imageDatasetId(int64_t image_id) const;

    int64_t imageLabelClassId(int64_t image_id) const;

    std::vector<int64_t> allLabelIds() const;

    Q_INVOKABLE int64_t labelImageId(int64_t label_id) const;

    Q_INVOKABLE int64_t labelClassId(int64_t label_id) const;

    Q_INVOKABLE QVariantMap labelData(int64_t label_id) const;

    Q_INVOKABLE QString labelClassName(int64_t label_class_id) const;

    /**
     * @brief 返回标签类别颜色。
     * @param label_class_id 标签类别 ID。
     * @return 标签类别颜色。
     */
    Q_INVOKABLE QString  labelClassColor(int64_t label_class_id) const;
    Q_INVOKABLE QString  labelClassGroup(int64_t label_class_id) const;
    Q_INVOKABLE QString  datasetName(int64_t dataset_id) const;
    std::vector<int64_t> imageLabelIds(int64_t image_id) const;

    /**
     * @brief 以当前内存数据创建导出快照，并执行后台导出工作。
     *
     * 快照在提交后台工作前创建；工作线程只接触 DatasetExportSource，不接触
     * DataManager 或项目数据库。source 仅在 work 回调执行期间有效，completion
     * 始终回到 context 所在线程。
     */
    using DatasetExportWork = std::function<void(const DatasetExportSource &, DataOperationWorkflow::Result &)>;

    DataOperationWorkflow::HandlePtr runDatasetExportAsync(QObject *context, DatasetExportRequest request,
                                                           DataOperationWorkflow::Options    options,
                                                           DatasetExportWork                 work,
                                                           DataOperationWorkflow::Completion completion = {});

    void importMaskData(int64_t dataset_id, const QString &image_manifest_path, const QString &prediction_output_dir);

    QMetaObject::Connection connectImportFinished(QObject *context, ImportFinishedHandler handler);

    void disconnectImportFinished(const QMetaObject::Connection &connection);
    void clearImageSearchResults();
    void setImageSearchResults(const std::vector<int64_t> &image_ids, bool enable_filter);
    void clearLabelSearchResults();
    void setLabelSearchResults(const std::vector<int64_t> &label_ids, bool enable_filter);
    void clearRegionSearchResults();
    void setRegionSearchResults(const std::vector<int64_t> &label_ids, bool enable_filter = false);
    bool regionResultsReady() const;

signals:
    void dataImportFinished(bool success, const QString &message);
    void importLabelClassesScanned(bool success, QVariantList label_classes, const QString &message);
    void datasetDeletionRunningChanged();
    void imageOperationRunningChanged();
    void dataOperationRunningChanged();
    void datasetSplitFinished(bool success, const QString &message);

private:
    bool                             applyShapeAction(ShapeAction action, const std::vector<int64_t> &ids);
    void                             init(const int method);
    void                             startAsyncLabelLoading();
    /// 装配用例服务共享上下文（模型构建完成后调用）。
    DataManagerServices              makeServices();
    DataOperationWorkflow::HandlePtr trackOperation(DataOperationWorkflow::HandlePtr handle);
    void                             waitForDataIoOperations(const QList<QPointer<DataIO>> &operations);
    void commitLabelsLoaded(std::shared_ptr<std::vector<LoadedLabelInstance>> labels, bool success,
                            const QString &err_msg, qint64 elapsed_ms);
    void commitDatasetDeletion(const std::vector<int64_t> &dataset_ids, bool success, const QString &err_msg,
                               qint64 elapsed_ms);

    struct DatasetSplitCopyResult;
    void commitDatasetSplit(const std::shared_ptr<DatasetSplitCopyResult> &result,
                            const DataOperationWorkflow::Result           &operation);
    void rebuildLabelRelations(bool notify_image_model = true);

    void requestDataOperationCancel();
    bool addLabelsInternal(const std::vector<int64_t> &image_ids, const std::vector<int64_t> &label_class_ids,
                           const std::vector<QVariantMap> &data, QString *err_msg = nullptr,
                           bool refresh_dependent_models = true, std::vector<int64_t> *added_label_ids = nullptr);

    bool isDataOperationRunning() const
    {
        return data_operation_running_;
    }

    void setDataOperationRunning(const bool running)
    {
        if (data_operation_running_ == running)
        {
            return;
        }
        data_operation_running_ = running;
        if (label_classes_ != nullptr)
        {
            label_classes_->setMutationBlocked(running);
        }
        if (image_tags_ != nullptr)
        {
            image_tags_->setMutationBlocked(running);
        }
        emit dataOperationRunningChanged();
    }

    dltool::database::ProjectDataBase *database_{nullptr};
    QString                            project_dir_;

    DatasetsListModel       *datasets_{nullptr};
    ImageInstancesListModel *image_source_{nullptr};
    ImageInstancesViewModel *image_instances_{nullptr};
    LabelClassesListModel   *label_classes_{nullptr};
    ImageTagsListModel      *image_tags_{nullptr};
    ShortcutManager         *shortcut_manager_{nullptr};
    LabelInstancesListModel *label_source_{nullptr};
    LabelInstancesViewModel *label_instances_{nullptr};
    SelectedLabelsInfoModel *selected_labels_info_{nullptr};
    ImageLabelsListModel    *image_labels_list_{nullptr};
    ImageLabelsTableModel   *image_labels_table_{nullptr};

    ImageInfoListModel *image_info_{nullptr};

    GlobalFilter *global_filter_{nullptr};

    DatasetFilterItemsModel    *dataset_filter_items_{nullptr};
    TagFilterItemsModel        *image_tag_filter_items_{nullptr};
    TagFilterItemsModel        *label_tag_filter_items_{nullptr};
    LabelClassFilterItemsModel *label_class_filter_items_{nullptr};
    CustomFilterItemsModel     *custom_filter_items_{nullptr};

    CategoryStatisticsModel *category_statistics_model_{nullptr};

    int method_{0}; // 标签数据类型

    bool labels_loading_{false};
    bool labels_changed_during_loading_{false};
    bool labels_reload_after_dataset_deletion_{false};

    bool                                          dataset_deletion_running_{false};
    bool                                          data_operation_running_{false};
    std::vector<DataOperationWorkflow::HandlePtr> operation_handles_;
    bool                                          shutting_down_{false};
    bool                                          cleaned_up_{false};

    /// 用例服务（模块私有实现，见 src/data/DataManagerServices.h）。
    std::unique_ptr<DataExportService>       export_service_;
    std::unique_ptr<DataImportService>       import_service_;
    std::unique_ptr<ImageTransferService>    image_transfer_service_;
    std::unique_ptr<DatasetSplitService>     split_service_;
    std::unique_ptr<ClusterWritebackService> cluster_writeback_service_;
};

} // namespace dltool::data
