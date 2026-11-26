#include "data/CategoryStatisticsModel.h"

#include "core/CoreDef.h"
#include "data/DataManager.h"
#include "data/DistributionHeatmapCalculator.h"
#include "data/GlobalFilter.h"
#include "data/Images.h"
#include "data/LabelClasses.h"
#include "data/Labels.h"

#include <QMetaObject>
#include <spdlog/spdlog.h>

namespace dltool::data {

CategoryStatisticsModel::CategoryStatisticsModel(LabelInstancesListModel *labelInstances,
                                                 LabelClassesListModel   *labelClasses,
                                                 ImageInstancesListModel *imageInstances, QObject *parent,
                                                 GlobalFilter *filter, const int method, DataManager *dataManager)
    : QAbstractListModel(parent)
    , label_instances_(labelInstances)
    , label_classes_(labelClasses)
    , image_instances_(imageInstances)
    , filter_(filter)
    , data_manager_(dataManager)
    , method_(method)
{
    connectSignals();
    updateImageSizesLoadingState();
}

void CategoryStatisticsModel::connectSignals()
{
    connectSourceModel(image_instances_);
    connectSourceModel(label_instances_);
    connectSourceModel(label_classes_);

    if (image_instances_ != nullptr)
    {
        connect(image_instances_, &ImageInstancesListModel::sizePrefetchFinished, this,
                [this]()
                {
                    updateImageSizesLoadingState();
                    markDirtyAndScheduleRefresh(false);
                });
    }

    if (filter_ != nullptr)
    {
        connect(filter_, &GlobalFilter::filterApplied, this, [this]() { markDirtyAndScheduleRefresh(true); });
        connect(filter_, &GlobalFilter::filterStateChanged, this, [this]() { markDirtyAndScheduleRefresh(true); });
    }

    if (data_manager_ != nullptr)
    {
        connect(data_manager_, &DataManager::dataImportFinished, this,
                [this](bool, const QString &) { markDirtyAndScheduleRefresh(false); });
        connect(data_manager_, &DataManager::datasetDeletionRunningChanged, this,
                [this]()
                {
                    if (!data_manager_->datasetDeletionRunning())
                        markDirtyAndScheduleRefresh(false);
                });
        connect(data_manager_, &DataManager::imageOperationRunningChanged, this,
                [this]()
                {
                    if (!data_manager_->imageOperationRunning())
                        markDirtyAndScheduleRefresh(false);
                });
    }
}

void CategoryStatisticsModel::connectSourceModel(QAbstractItemModel *model)
{
    if (model == nullptr)
        return;

    auto on_changed = [this]() { markDirtyAndScheduleRefresh(false); };
    connect(model, &QAbstractItemModel::modelReset, this, on_changed);
    connect(model, &QAbstractItemModel::rowsInserted, this, on_changed);
    connect(model, &QAbstractItemModel::rowsRemoved, this, on_changed);
    connect(model, &QAbstractItemModel::rowsMoved, this, on_changed);
    connect(model, &QAbstractItemModel::layoutChanged, this, on_changed);
    connect(model, &QAbstractItemModel::dataChanged, this, on_changed);
}

bool CategoryStatisticsModel::hasInstanceGeometry() const
{
    return method_ != core::DeepLearningMethod::Classification;
}

bool CategoryStatisticsModel::isBulkOperationRunning() const
{
    return data_manager_ != nullptr
        && (data_manager_->importRunning() || data_manager_->datasetDeletionRunning()
            || data_manager_->imageOperationRunning());
}

void CategoryStatisticsModel::updateImageSizesLoadingState()
{
    const bool loading = image_instances_ != nullptr && image_instances_->isSizePrefetchRunning();
    if (image_sizes_loading_ == loading)
        return;

    image_sizes_loading_ = loading;
    emit imageSizesLoadingChanged();
}

void CategoryStatisticsModel::setActive(const bool active)
{
    if (active_ == active)
        return;

    active_ = active;
    emit activeChanged();

    if (!active_)
        return;

    if (image_instances_ != nullptr)
    {
        image_instances_->ensureSizesPrefetched();
        updateImageSizesLoadingState();
    }
    if (dirty_ || !has_refreshed_)
    {
        refreshData(apply_filter_);
    }
}

void CategoryStatisticsModel::setApplyFilter(const bool applyFilter)
{
    if (apply_filter_ == applyFilter)
        return;

    apply_filter_ = applyFilter;
    emit applyFilterChanged();
    dirty_ = true;

    if (active_)
    {
        refreshData(apply_filter_);
    }
}

void CategoryStatisticsModel::markDirtyAndScheduleRefresh(const bool filterOnly)
{
    if (filterOnly && !apply_filter_)
        return;

    dirty_ = true;
    scheduleRefresh();
}

void CategoryStatisticsModel::scheduleRefresh()
{
    if (!active_ || isBulkOperationRunning() || refresh_pending_)
        return;

    refresh_pending_ = true;
    QMetaObject::invokeMethod(
        this,
        [this]()
        {
            refresh_pending_ = false;
            if (!active_ || isBulkOperationRunning())
                return;
            refreshData(apply_filter_);
        },
        Qt::QueuedConnection);
}

int CategoryStatisticsModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return static_cast<int>(statistics_.size());
}

int CategoryStatisticsModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return 3;
}

QHash<int, QByteArray> CategoryStatisticsModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[CategoryIdRole]         = "categoryId";
    roles[CategoryNameRole]       = "categoryName";
    roles[CategoryColorRole]      = "categoryColor";
    roles[InstanceCountRole]      = "instanceCount";
    roles[ImageCountRole]         = "imageCount";
    roles[InstancePercentageRole] = "instancePercentage";
    roles[ImagePercentageRole]    = "imagePercentage";
    return roles;
}

QVariant CategoryStatisticsModel::data(const QModelIndex &index, const int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(statistics_.size()))
        return {};

    const CategoryStatisticsItem &stat = statistics_[static_cast<size_t>(index.row())];
    switch (role)
    {
    case CategoryIdRole:
        return QVariant::fromValue(stat.id);
    case CategoryNameRole:
        return stat.name;
    case CategoryColorRole:
        return stat.color;
    case InstanceCountRole:
        return stat.instance_count;
    case ImageCountRole:
        return stat.image_count;
    case InstancePercentageRole:
        return stat.instance_percentage;
    case ImagePercentageRole:
        return stat.image_percentage;
    default:
        return {};
    }
}

void CategoryStatisticsModel::refreshData(const bool applyFilter)
{
    if (apply_filter_ != applyFilter)
    {
        apply_filter_ = applyFilter;
        emit applyFilterChanged();
    }

    try
    {
        CategoryStatisticsPredicate      image_predicate;
        CategoryStatisticsLabelPredicate label_predicate;
        if (applyFilter && filter_ != nullptr)
        {
            image_predicate = [this](const int64_t image_id, const int64_t) { return filter_->acceptsImage(image_id); };
            label_predicate
                = [this](const int64_t label_id, const int64_t, const int64_t) { return filter_->acceptsLabel(label_id); };
        }

        const CategoryStatisticsSource source
            = applyFilter ? CategoryStatisticsSource::FilteredData : CategoryStatisticsSource::AllData;

        const CategoryStatisticsResult result = calculateCategoryStatistics(
            label_instances_, label_classes_, image_instances_, source, image_predicate, label_predicate);

        const QHash<int64_t, QSize> image_sizes
            = image_instances_ != nullptr ? image_instances_->cachedImageSizes() : QHash<int64_t, QSize>{};
        const DistributionHeatmapsResult heatmaps = calculateDistributionHeatmaps(
            label_instances_, image_instances_, image_sizes, source, method_, image_predicate, label_predicate);

        beginResetModel();
        statistics_      = result.items;
        total_instances_ = result.total_instances;
        total_images_    = result.total_images;
        endResetModel();

        image_dimensions_heatmap_ = heatmaps.image_dimensions.toVariantMap();
        box_dimensions_heatmap_   = heatmaps.box_dimensions.toVariantMap();
        box_centers_heatmap_      = heatmaps.box_centers.toVariantMap();
        dirty_                    = false;
        has_refreshed_            = true;

        updateImageSizesLoadingState();
        emit totalInstancesChanged();
        emit totalImagesChanged();
        emit heatmapsChanged();

        spdlog::debug("CategoryStatisticsModel 刷新完成: applyFilter={}, {} 个类别, {} 个实例, {} 个图像, "
                      "热力图样本=(图:{}, 框:{}, 中心:{})",
                      applyFilter, statistics_.size(), total_instances_, total_images_,
                      heatmaps.image_dimensions.total_count, heatmaps.box_dimensions.total_count,
                      heatmaps.box_centers.total_count);
    }
    catch (const std::exception &e)
    {
        spdlog::error("刷新 CategoryStatisticsModel 失败: {}", e.what());
    }
}

} // namespace dltool::data
