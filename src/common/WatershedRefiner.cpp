#include "common/WatershedRefiner.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

namespace dltool::common {
namespace {
bool compatible(const cv::Mat &i, const cv::Mat &m)
{
    return !i.empty() && i.type() == CV_8UC3 && m.type() == CV_8UC1 && i.size() == m.size();
}

cv::Rect padded(cv::Rect r, int n, cv::Size sz)
{
    return (r + cv::Size(2 * n, 2 * n) - cv::Point(n, n)) & cv::Rect({}, sz);
}

QRect rect(cv::Rect r)
{
    return {r.x, r.y, r.width, r.height};
}

cv::Mat watershed(const cv::Mat &src, const cv::Mat &seeds, double smooth)
{
    cv::Mat image, marks;
    cv::copyMakeBorder(src, image, 1, 1, 1, 1, cv::BORDER_REPLICATE | cv::BORDER_ISOLATED);
    cv::copyMakeBorder(seeds, marks, 1, 1, 1, 1, cv::BORDER_REPLICATE | cv::BORDER_ISOLATED);
    marks.convertTo(marks, CV_32S);
    smooth = std::clamp(smooth, 0., 1.);
    if (smooth > 0.01)
    {
        cv::Mat filtered;
        cv::bilateralFilter(image, filtered, 5, 15 + smooth * 60, 3 + smooth * 6);
        image = filtered;
    }
    cv::watershed(image, marks);
    cv::Mat fg = marks == 2;
    for (int y = 1; y < marks.rows - 1; ++y)
    {
        const int *row = marks.ptr<int>(y), *up = marks.ptr<int>(y - 1), *dn = marks.ptr<int>(y + 1);
        for (int x = 1; x < marks.cols - 1; ++x)
            if (row[x] == -1)
            {
                int f = 0, b = 0;
                for (int n : {row[x - 1], row[x + 1], up[x], dn[x]})
                {
                    f += (n == 2);
                    b += (n == 1);
                }
                if (f >= 2 && !b)
                    fg.at<uchar>(y, x) = 255;
            }
    }
    return fg(cv::Rect(1, 1, src.cols, src.rows)).clone();
}

// Seed every component independently so a thin mark gets its own foreground core.
cv::Mat cores(const cv::Mat &m, int radius, bool foreground)
{
    cv::Mat dist, labels;
    cv::distanceTransform(m, dist, cv::DIST_L2, cv::DIST_MASK_PRECISE);
    int                n = cv::connectedComponents(m, labels, 8);
    std::vector<float> maxD(n);
    for (int y = 0; y < m.rows; ++y)
        for (int x = 0; x < m.cols; ++x)
        {
            int k   = labels.at<int>(y, x);
            maxD[k] = std::max(maxD[k], dist.at<float>(y, x));
        }
    // A distant thick lobe must not set the seed depth for a narrow branch.
    cv::Mat localPeak;
    if (foreground)
        cv::dilate(dist, localPeak, cv::getStructuringElement(cv::MORPH_RECT, {2 * radius + 1, 2 * radius + 1}));
    cv::Mat out = cv::Mat::zeros(m.size(), CV_8U);
    for (int y = 0; y < m.rows; ++y)
        for (int x = 0; x < m.cols; ++x)
        {
            int         k         = labels.at<int>(y, x);
            const float depth     = dist.at<float>(y, x);
            const float thickness = foreground ? std::min(maxD[k], localPeak.at<float>(y, x)) : maxD[k];
            if (k && depth >= std::min(float(radius), (foreground && thickness > 2.f ? 0.6f : 0.5f) * thickness))
                out.at<uchar>(y, x) = 255;
        }
    return out;
}
} // namespace

cv::Mat WatershedRefiner::ensureBgrImage(const cv::Mat &m)
{
    if (m.type() == CV_8UC3)
        return m;
    cv::Mat out;
    if (!m.empty() && (m.type() == CV_8UC4 || m.type() == CV_8UC1))
        cv::cvtColor(m, out, m.channels() == 1 ? cv::COLOR_GRAY2BGR : cv::COLOR_BGRA2BGR);
    return out;
}

WatershedResult WatershedRefiner::refineMaskEdge(const cv::Mat &src, const cv::Mat &rough, const EdgeSnapOptions &o,
                                                 cv::Mat &out)
{
    if (!compatible(src, rough))
        return {false, {}, QStringLiteral("图像与 Mask 尺寸或格式不符")};
    auto tight = cv::boundingRect(rough);
    if (tight.empty())
        return {false, {}, QStringLiteral("当前 Mask 为空")};
    int     r   = std::clamp(o.band_radius, 1, 64);
    auto    roi = padded(tight, r + std::clamp(o.roi_padding, 8, 65536), src.size());
    auto    m   = rough(roi);
    cv::Mat bg  = m == 0, sureBg;
    cv::Mat dist;
    cv::distanceTransform(bg, dist, cv::DIST_L2, cv::DIST_MASK_PRECISE);
    sureBg = dist > r;
    bg.row(0).copyTo(sureBg.row(0));
    bg.row(bg.rows - 1).copyTo(sureBg.row(bg.rows - 1));
    bg.col(0).copyTo(sureBg.col(0));
    bg.col(bg.cols - 1).copyTo(sureBg.col(bg.cols - 1));
    if (o.preserve_holes)
    {
        cv::Mat exterior;
        cv::copyMakeBorder(bg, exterior, 1, 1, 1, 1, cv::BORDER_CONSTANT | cv::BORDER_ISOLATED, 255);
        cv::floodFill(exterior, {0, 0}, 0);
        const auto holes = exterior(cv::Rect(1, 1, m.cols, m.rows));
        if (cv::countNonZero(holes))
            sureBg |= cores(holes, r, false);
    }
    cv::Mat seeds = cv::Mat::zeros(m.size(), CV_8U);
    seeds.setTo(1, sureBg);
    seeds.setTo(2, cores(m, r, true));
    if (!cv::countNonZero(seeds == 1))
        return {false, {}, QStringLiteral("没有可用的背景锚点")};
    auto fg = watershed(src(roi), seeds, o.smooth_strength);
    if (!cv::countNonZero(fg))
        return {false, {}, QStringLiteral("未能分离有效边缘")};
    rough.copyTo(out);
    fg.copyTo(out(roi));
    return {true, rect(roi), {}};
}

WatershedResult WatershedRefiner::segmentWithMarkers(const cv::Mat &src, const cv::Mat &s,
                                                     const MarkerWatershedOptions &o, cv::Mat &out)
{
    if (!compatible(src, s) || !cv::countNonZero(s == 1) || !cv::countNonZero(s == 2))
        return {false, {}, QStringLiteral("请同时绘制前景和背景种子")};
    auto roi = o.use_full_image || o.roi_padding <= 0
                 ? cv::Rect({}, src.size())
                 : padded(cv::boundingRect(s), std::min(o.roi_padding, 65536), src.size());
    auto fg  = watershed(src(roi), s(roi), o.smooth_strength);
    out      = cv::Mat::zeros(s.size(), CV_8U);
    fg.copyTo(out(roi));
    return {true, rect(roi), {}};
}

WatershedResult WatershedRefiner::applyEdgeAwareBrush(const cv::Mat &src, cv::Mat &mask, const QPoint &p,
                                                      const EdgeAwareBrushOptions &o)
{
    cv::Point c(p.x(), p.y());
    if (!compatible(src, mask) || !cv::Rect({}, src.size()).contains(c))
        return {false, {}, QStringLiteral("无效的贴边笔刷位置")};
    int  r   = std::clamp(o.radius, 1, 100);
    auto roi = padded({c.x, c.y, 1, 1}, std::min(160, std::max(2 * r, r + 12)), src.size());
    c -= roi.tl();
    cv::Mat shape = cv::Mat::zeros(roi.size(), CV_8U);
    if (o.square_shape)
        cv::rectangle(shape, c - cv::Point(r, r), c + cv::Point(r, r), 255, -1);
    else
        cv::circle(shape, c, r, 255, -1);
    if (r > 2)
    {
        cv::Mat lab, core = cv::Mat::zeros(roi.size(), CV_8U);
        cv::cvtColor(src(roi), lab, cv::COLOR_BGR2Lab);
        cv::circle(core, c, std::max(1, r / 4), 255, -1);
        cv::Scalar mu, sd;
        cv::meanStdDev(lab, mu, sd, core);
        double s         = std::clamp(o.edge_sensitivity, 0., 1.),
               threshold = (1 - s) * 45 + 12 + 1.2 * (sd[0] + sd[1] + sd[2]) / 3;
        cv::Mat gray, gx, gy, grad;
        cv::cvtColor(src(roi), gray, cv::COLOR_BGR2GRAY);
        cv::Sobel(gray, gx, CV_32F, 1, 0);
        cv::Sobel(gray, gy, CV_32F, 0, 1);
        cv::magnitude(gx, gy, grad);
        cv::Mat seeds = cv::Mat::zeros(roi.size(), CV_8U);
        seeds.setTo(1, shape == 0);
        for (int y = 0; y < lab.rows; ++y)
            for (int x = 0; x < lab.cols; ++x)
            {
                auto   v = lab.at<cv::Vec3b>(y, x);
                double d = cv::norm(cv::Vec3d(v) - cv::Vec3d(mu[0], mu[1], mu[2]));
                if (d > threshold || (d > 0.6 * threshold && grad.at<float>(y, x) > (1 - s) * 110 + 35))
                    seeds.at<uchar>(y, x) = 1;
            }
        seeds.setTo(2, core);
        auto fg = watershed(src(roi), seeds, 0);
        shape &= fg;
        cv::floodFill(shape, c, 128, nullptr, 0, 0, 8);
        shape = (shape == 128);
    }
    mask(roi).setTo(o.erase ? 0 : 255, shape);
    return {true, rect(roi), {}};
}
} // namespace dltool::common
