#pragma once

#include "CategoryStatisticsCalculator.h"
#include "dltool/data/Export.h"

#include <QHash>
#include <QSize>
#include <QVariantMap>

#include <cstdint>
#include <vector>

namespace dltool::data {

class ImageInstancesListModel;
class LabelInstancesListModel;

struct DATA_API HeatmapCell
{
    int x{0};
    int y{0};
    int count{0};
};

struct DATA_API DistributionHeatmapData
{
    std::vector<double>      x_edges;
    std::vector<double>      y_edges;
    std::vector<HeatmapCell> cells;
    int                      total_count{0};
    int                      peak_count{0};
    int                      missing_size_count{0};

    bool valid() const
    {
        return x_edges.size() >= 2 && y_edges.size() >= 2 && total_count > 0;
    }

    QVariantMap toVariantMap() const;
};

struct DATA_API DistributionHeatmapsResult
{
    DistributionHeatmapData image_dimensions;
    DistributionHeatmapData box_dimensions;
    DistributionHeatmapData box_centers;
};

/**
 * @brief 基于内存模型与图像尺寸缓存计算二维分布热力图。
 *
 * 包含图像宽高分布、实例外接矩形宽高分布（等比区间）和实例中心位置分布（归一化 [0, 1]）。
 */
DATA_API DistributionHeatmapsResult calculateDistributionHeatmaps(
    const LabelInstancesListModel *label_instances,
    const ImageInstancesListModel *image_instances,
    const QHash<int64_t, QSize>   &image_sizes,
    CategoryStatisticsSource       source,
    int                            method,
    const CategoryStatisticsPredicate      &image_predicate = {},
    const CategoryStatisticsLabelPredicate &label_predicate = {});

} // namespace dltool::data
