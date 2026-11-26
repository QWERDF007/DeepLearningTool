#pragma once

#include "CategoryStatisticsCalculator.h"
#include "dltool/data/Export.h"

#include <QAbstractListModel>
#include <QVariantMap>
#include <QtQml>

namespace dltool::data {

class DataManager;
class LabelInstancesListModel;
class LabelClassesListModel;
class ImageInstancesListModel;
class GlobalFilter;

class DATA_API CategoryStatisticsModel : public QAbstractListModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(CategoryStatisticsModel)
    QML_UNCREATABLE("Cannot create CategoryStatisticsModel directly!")

    Q_PROPERTY(int totalInstances READ totalInstances NOTIFY totalInstancesChanged FINAL)
    Q_PROPERTY(int totalImages READ totalImages NOTIFY totalImagesChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(bool applyFilter READ applyFilter WRITE setApplyFilter NOTIFY applyFilterChanged FINAL)
    Q_PROPERTY(QVariantMap imageDimensionsHeatmap READ imageDimensionsHeatmap NOTIFY heatmapsChanged FINAL)
    Q_PROPERTY(QVariantMap boxDimensionsHeatmap READ boxDimensionsHeatmap NOTIFY heatmapsChanged FINAL)
    Q_PROPERTY(QVariantMap boxCentersHeatmap READ boxCentersHeatmap NOTIFY heatmapsChanged FINAL)
    Q_PROPERTY(bool imageSizesLoading READ imageSizesLoading NOTIFY imageSizesLoadingChanged FINAL)
    Q_PROPERTY(bool hasInstanceGeometry READ hasInstanceGeometry CONSTANT FINAL)

public:
    enum Role
    {
        CategoryIdRole = Qt::UserRole + 1,
        CategoryNameRole,
        CategoryColorRole,
        InstanceCountRole,
        ImageCountRole,
        InstancePercentageRole,
        ImagePercentageRole
    };
    Q_ENUM(Role)

    explicit CategoryStatisticsModel(LabelInstancesListModel *labelInstances, LabelClassesListModel *labelClasses,
                                     ImageInstancesListModel *imageInstances, QObject *parent = nullptr,
                                     GlobalFilter *filter = nullptr, int method = -1,
                                     DataManager *dataManager = nullptr);
    ~CategoryStatisticsModel() override = default;

    int                    rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int                    columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant               data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void refreshData(bool applyFilter);

    int totalInstances() const
    {
        return total_instances_;
    }

    int totalImages() const
    {
        return total_images_;
    }

    bool active() const
    {
        return active_;
    }

    void setActive(bool active);

    bool applyFilter() const
    {
        return apply_filter_;
    }

    void setApplyFilter(bool applyFilter);

    QVariantMap imageDimensionsHeatmap() const
    {
        return image_dimensions_heatmap_;
    }

    QVariantMap boxDimensionsHeatmap() const
    {
        return box_dimensions_heatmap_;
    }

    QVariantMap boxCentersHeatmap() const
    {
        return box_centers_heatmap_;
    }

    bool imageSizesLoading() const
    {
        return image_sizes_loading_;
    }

    bool hasInstanceGeometry() const;

signals:
    void totalInstancesChanged();
    void totalImagesChanged();
    void activeChanged();
    void applyFilterChanged();
    void heatmapsChanged();
    void imageSizesLoadingChanged();

private:
    void connectSignals();
    void connectSourceModel(QAbstractItemModel *model);
    void markDirtyAndScheduleRefresh(bool filterOnly);
    void scheduleRefresh();
    void updateImageSizesLoadingState();
    bool isBulkOperationRunning() const;

    LabelInstancesListModel *label_instances_{nullptr};
    LabelClassesListModel   *label_classes_{nullptr};
    ImageInstancesListModel *image_instances_{nullptr};
    GlobalFilter            *filter_{nullptr};
    DataManager             *data_manager_{nullptr};
    int                      method_{-1};

    std::vector<CategoryStatisticsItem> statistics_;
    int                                 total_instances_{0};
    int                                 total_images_{0};

    QVariantMap image_dimensions_heatmap_;
    QVariantMap box_dimensions_heatmap_;
    QVariantMap box_centers_heatmap_;

    bool active_{false};
    bool apply_filter_{false};
    bool dirty_{true};
    bool has_refreshed_{false};
    bool refresh_pending_{false};
    bool image_sizes_loading_{false};
};

} // namespace dltool::data
