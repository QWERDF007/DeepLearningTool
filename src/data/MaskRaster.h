#pragma once
#include <opencv2/core.hpp>

#include <QColor>
#include <QImage>
#include <algorithm>

namespace dltool::data::detail {
inline void paintMaskRegion(QImage &image, const cv::Mat &mask, QRect area, QColor color, qreal opacity, int outline,
                            const cv::Mat &seeds = {}, const cv::Mat &preview = {})
{
    area = area.intersected(image.rect());
    if (area.isEmpty())
        return;
    auto fill
        = qPremultiply(qRgba(color.red(), color.green(), color.blue(), qRound(255 * std::clamp(opacity, 0., 1.))));
    auto edge = qPremultiply(qRgba(color.red(), color.green(), color.blue(), outline));
    for (int y = area.top(); y <= area.bottom(); ++y)
    {
        auto dst = reinterpret_cast<QRgb *>(image.scanLine(y));
        auto row = mask.ptr(y);
        for (int x = area.left(); x <= area.right(); ++x)
        {
            auto seed = seeds.empty() ? 0 : seeds.ptr(y)[x];
            if (seed)
            {
                dst[x] = seed == 2 ? qRgb(34, 197, 94) : qRgb(239, 68, 68);
                continue;
            }
            if (!preview.empty() && preview.ptr(y)[x])
            {
                dst[x] = qPremultiply(qRgba(0, 210, 220, 130));
                continue;
            }
            if (!row[x])
            {
                dst[x] = 0;
                continue;
            }
            bool boundary = outline
                         && (x == 0 || y == 0 || x + 1 == mask.cols || y + 1 == mask.rows || !row[x - 1] || !row[x + 1]
                             || !mask.ptr(y - 1)[x] || !mask.ptr(y + 1)[x]);
            dst[x] = boundary ? edge : fill;
        }
    }
}
} // namespace dltool::data::detail
