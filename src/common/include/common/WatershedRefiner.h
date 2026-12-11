#pragma once

#include "dltool/common/Export.h"

#include <opencv2/core.hpp>

#include <QPoint>
#include <QRect>
#include <QString>
#include <cstdint>

namespace dltool::common {

struct COMMON_API EdgeSnapOptions
{
    int    band_radius{8};
    double smooth_strength{0.3}; ///< 保边降噪强度（[0.0, 1.0]）
    bool   preserve_holes{true}; ///< 保留原有内部孔洞核作为确定背景
    int    roi_padding{16};
};

struct COMMON_API MarkerWatershedOptions
{
    double smooth_strength{0.3}; ///< 保边降噪强度（[0.0, 1.0]）
    int    roi_padding{64};
    bool   use_full_image{false};
};

struct COMMON_API EdgeAwareBrushOptions
{
    int    radius{12};
    bool   square_shape{false};   ///< true=方形笔头，false=圆形笔头
    double edge_sensitivity{0.5}; ///< 边缘阻挡灵敏度（[0.0, 1.0]，越大越易在弱边缘停住）
    bool   erase{false};
};

struct COMMON_API WatershedResult
{
    bool    ok{false};
    QRect   affected_roi;
    QString error;
};

class COMMON_API WatershedRefiner
{
public:
    static cv::Mat ensureBgrImage(const cv::Mat &image);

    static WatershedResult refineMaskEdge(const cv::Mat &source_bgr, const cv::Mat &rough_mask,
                                          const EdgeSnapOptions &options, cv::Mat &refined_mask);

    static WatershedResult segmentWithMarkers(const cv::Mat &source_bgr, const cv::Mat &seed_markers_8u,
                                              const MarkerWatershedOptions &options, cv::Mat &output_mask);

    static WatershedResult applyEdgeAwareBrush(const cv::Mat &source_bgr, cv::Mat &working_mask, const QPoint &center,
                                               const EdgeAwareBrushOptions &options);
};

} // namespace dltool::common
