#include "data/DistributionHeatmapCalculator.h"

#include "core/CoreDef.h"
#include "data/Images.h"
#include "data/LabelData.h"
#include "data/Labels.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace dltool::data {

namespace {

constexpr int kHeatmapBinCount = 32;

std::vector<double> makeLinearEdges(const double min_val, const double max_val, const int bins)
{
    if (bins <= 1 || !(min_val < max_val))
    {
        return {min_val - 0.5, max_val + 0.5};
    }

    std::vector<double> edges(static_cast<size_t>(bins) + 1);
    const double        span = max_val - min_val;
    for (int i = 0; i <= bins; ++i)
    {
        edges[static_cast<size_t>(i)] = min_val + span * (static_cast<double>(i) / static_cast<double>(bins));
    }
    edges.front() = min_val;
    edges.back()  = max_val;
    return edges;
}

std::vector<double> makeGeomEdges(const double min_val, const double max_val, const int bins)
{
    if (min_val <= 0.0 || max_val <= 0.0)
    {
        return makeLinearEdges(min_val, max_val, bins);
    }
    if (bins <= 1 || !(min_val < max_val))
    {
        return {min_val * 0.5, max_val * 2.0};
    }

    std::vector<double> edges(static_cast<size_t>(bins) + 1);
    const double        log_min  = std::log(min_val);
    const double        log_span = std::log(max_val) - log_min;
    for (int i = 0; i <= bins; ++i)
    {
        edges[static_cast<size_t>(i)] = std::exp(log_min + log_span * (static_cast<double>(i) / static_cast<double>(bins)));
    }
    edges.front() = min_val;
    edges.back()  = max_val;
    return edges;
}

int findBinIndex(const double value, const std::vector<double> &edges)
{
    const int bins = static_cast<int>(edges.size()) - 1;
    if (bins <= 0 || !std::isfinite(value))
    {
        return -1;
    }
    if (value < edges.front() || value > edges.back())
    {
        return -1;
    }
    if (value == edges.back())
    {
        return bins - 1;
    }

    const auto it = std::upper_bound(edges.cbegin() + 1, edges.cend() - 1, value);
    return std::clamp(static_cast<int>(it - edges.cbegin()) - 1, 0, bins - 1);
}

DistributionHeatmapData buildHeatmap2D(const std::vector<double> &xs, const std::vector<double> &ys,
                                       std::vector<double> x_edges, std::vector<double> y_edges,
                                       const int missing_size_count)
{
    DistributionHeatmapData result;
    result.missing_size_count = missing_size_count;

    const size_t sample_count = std::min(xs.size(), ys.size());
    const int    nx           = static_cast<int>(x_edges.size()) - 1;
    const int    ny           = static_cast<int>(y_edges.size()) - 1;
    if (sample_count == 0 || nx <= 0 || ny <= 0)
    {
        return result;
    }

    std::vector<int> grid(static_cast<size_t>(nx) * static_cast<size_t>(ny), 0);
    for (size_t i = 0; i < sample_count; ++i)
    {
        const int bx = findBinIndex(xs[i], x_edges);
        const int by = findBinIndex(ys[i], y_edges);
        if (bx < 0 || by < 0)
        {
            continue;
        }
        int &cell = grid[static_cast<size_t>(bx) * static_cast<size_t>(ny) + static_cast<size_t>(by)];
        ++cell;
        ++result.total_count;
        result.peak_count = std::max(result.peak_count, cell);
    }

    if (result.total_count <= 0)
    {
        return result;
    }

    result.x_edges = std::move(x_edges);
    result.y_edges = std::move(y_edges);
    for (int x = 0; x < nx; ++x)
    {
        for (int y = 0; y < ny; ++y)
        {
            const int count = grid[static_cast<size_t>(x) * static_cast<size_t>(ny) + static_cast<size_t>(y)];
            if (count > 0)
            {
                result.cells.push_back(HeatmapCell{x, y, count});
            }
        }
    }
    return result;
}

std::pair<double, double> minMaxOf(const std::vector<double> &values)
{
    const auto [min_it, max_it] = std::minmax_element(values.cbegin(), values.cend());
    return {*min_it, *max_it};
}

} // namespace

QVariantMap DistributionHeatmapData::toVariantMap() const
{
    QVariantList x_list;
    x_list.reserve(static_cast<int>(x_edges.size()));
    for (const double v : x_edges)
    {
        x_list.push_back(v);
    }

    QVariantList y_list;
    y_list.reserve(static_cast<int>(y_edges.size()));
    for (const double v : y_edges)
    {
        y_list.push_back(v);
    }

    QVariantList cell_list;
    cell_list.reserve(static_cast<int>(cells.size()));
    for (const HeatmapCell &cell : cells)
    {
        cell_list.push_back(QVariantMap{
            {QStringLiteral("x"), cell.x},
            {QStringLiteral("y"), cell.y},
            {QStringLiteral("count"), cell.count},
        });
    }

    return QVariantMap{
        {QStringLiteral("xEdges"), x_list},
        {QStringLiteral("yEdges"), y_list},
        {QStringLiteral("cells"), cell_list},
        {QStringLiteral("totalCount"), total_count},
        {QStringLiteral("peakCount"), peak_count},
        {QStringLiteral("missingSizeCount"), missing_size_count},
        {QStringLiteral("valid"), valid()},
    };
}

DistributionHeatmapsResult calculateDistributionHeatmaps(const LabelInstancesListModel *label_instances,
                                                       const ImageInstancesListModel *image_instances,
                                                       const QHash<int64_t, QSize>   &image_sizes,
                                                       const CategoryStatisticsSource source, const int method,
                                                       const CategoryStatisticsPredicate      &image_predicate,
                                                       const CategoryStatisticsLabelPredicate &label_predicate)
{
    DistributionHeatmapsResult result;
    if (image_instances == nullptr)
    {
        return result;
    }

    const bool use_filtered = (source == CategoryStatisticsSource::FilteredData);

    std::unordered_set<int64_t> included_image_ids;
    std::vector<double>         img_widths;
    std::vector<double>         img_heights;
    int                         missing_image_sizes = 0;

    const auto &all_images = image_instances->getAllImageInstances();
    img_widths.reserve(all_images.size());
    img_heights.reserve(all_images.size());

    for (const auto &[image_id, image] : all_images)
    {
        if (image == nullptr)
        {
            continue;
        }
        if (use_filtered && image_predicate && !image_predicate(image_id, image->imageLabelClassId()))
        {
            continue;
        }

        included_image_ids.insert(image_id);
        const QSize size = image_sizes.value(image_id);
        if (!size.isValid() || size.width() <= 0 || size.height() <= 0)
        {
            ++missing_image_sizes;
            continue;
        }
        img_widths.push_back(static_cast<double>(size.width()));
        img_heights.push_back(static_cast<double>(size.height()));
    }

    if (!img_widths.empty())
    {
        const auto [min_w, max_w] = minMaxOf(img_widths);
        const auto [min_h, max_h] = minMaxOf(img_heights);
        result.image_dimensions   = buildHeatmap2D(
            img_widths, img_heights, makeLinearEdges(min_w, max_w, kHeatmapBinCount),
            makeLinearEdges(min_h, max_h, kHeatmapBinCount), missing_image_sizes);
    }
    else
    {
        result.image_dimensions.missing_size_count = missing_image_sizes;
    }

    if (method == core::DeepLearningMethod::Classification || label_instances == nullptr)
    {
        return result;
    }

    std::vector<double> box_widths;
    std::vector<double> box_heights;
    std::vector<double> center_xs;
    std::vector<double> center_ys;
    int                 missing_label_image_sizes = 0;

    const auto &all_labels = label_instances->getAllLabelInstances();
    box_widths.reserve(all_labels.size());
    box_heights.reserve(all_labels.size());
    center_xs.reserve(all_labels.size());
    center_ys.reserve(all_labels.size());

    for (const auto &[label_id, instance] : all_labels)
    {
        if (instance == nullptr || instance->data() == nullptr)
        {
            continue;
        }

        const int64_t image_id = instance->imageId();
        const int64_t class_id = instance->labelClassId();
        if (class_id < 0)
        {
            continue;
        }
        if (use_filtered)
        {
            if (label_predicate)
            {
                if (!label_predicate(label_id, image_id, class_id))
                {
                    continue;
                }
            }
            else if (image_predicate && !included_image_ids.contains(image_id))
            {
                continue;
            }
        }

        const LabelData_t *data = instance->data().get();
        if (!std::isfinite(data->width) || !std::isfinite(data->height) || data->width <= 0.0 || data->height <= 0.0)
        {
            continue;
        }

        box_widths.push_back(data->width);
        box_heights.push_back(data->height);

        const QSize img_size = image_sizes.value(image_id);
        if (!img_size.isValid() || img_size.width() <= 0 || img_size.height() <= 0)
        {
            ++missing_label_image_sizes;
            continue;
        }
        if (!std::isfinite(data->x) || !std::isfinite(data->y))
        {
            continue;
        }

        const double cx = (data->x + data->width * 0.5) / static_cast<double>(img_size.width());
        const double cy = (data->y + data->height * 0.5) / static_cast<double>(img_size.height());
        if (std::isfinite(cx) && std::isfinite(cy))
        {
            center_xs.push_back(cx);
            center_ys.push_back(cy);
        }
    }

    if (!box_widths.empty())
    {
        const auto [min_bw, max_bw] = minMaxOf(box_widths);
        const auto [min_bh, max_bh] = minMaxOf(box_heights);
        result.box_dimensions       = buildHeatmap2D(
            box_widths, box_heights, makeGeomEdges(min_bw, max_bw, kHeatmapBinCount),
            makeGeomEdges(min_bh, max_bh, kHeatmapBinCount), 0);
    }

    if (!center_xs.empty())
    {
        const auto [min_cx, max_cx] = minMaxOf(center_xs);
        const auto [min_cy, max_cy] = minMaxOf(center_ys);
        result.box_centers          = buildHeatmap2D(
            center_xs, center_ys,
            makeLinearEdges(std::min(0.0, min_cx), std::max(1.0, max_cx), kHeatmapBinCount),
            makeLinearEdges(std::min(0.0, min_cy), std::max(1.0, max_cy), kHeatmapBinCount),
            missing_label_image_sizes);
    }
    else
    {
        result.box_centers.missing_size_count = missing_label_image_sizes;
    }

    return result;
}

} // namespace dltool::data
