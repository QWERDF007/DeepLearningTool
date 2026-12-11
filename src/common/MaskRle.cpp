#include "common/MaskRle.h"

#include "common/MaskPolygonUtils.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <tuple>

namespace dltool::common {
MaskRle::MaskRle(int w, int h, std::vector<MaskRun> runs)
    : width_(w)
    , height_(h)
    , runs_(std::move(runs))
{
    normalize();
}

void MaskRle::normalize()
{
    pixel_count_  = 0;
    pixel_bounds_ = {};
    if (width_ <= 0 || height_ <= 0 || width_ > 65536 || height_ > 65536)
    {
        width_ = height_ = 0;
        runs_.clear();
        return;
    }
    std::sort(runs_.begin(), runs_.end(),
              [](auto a, auto b) { return std::tie(a.row, a.col_begin) < std::tie(b.row, b.col_begin); });
    size_t n = 0;
    for (auto r : runs_)
    {
        r.col_begin = std::max(0, r.col_begin);
        r.col_end   = std::min(width_ - 1, r.col_end);
        if (r.row < 0 || r.row >= height_ || r.col_end < r.col_begin)
            continue;
        if (n && runs_[n - 1].row == r.row && runs_[n - 1].col_end + 1 >= r.col_begin)
            runs_[n - 1].col_end = std::max(runs_[n - 1].col_end, r.col_end);
        else
            runs_[n++] = r;
    }
    runs_.resize(n);
    for (auto r : runs_)
    {
        auto len = r.col_end - r.col_begin + 1;
        pixel_count_ += len;
        pixel_bounds_ |= QRect(r.col_begin, r.row, len, 1);
    }
}

QRectF MaskRle::boundingBox() const noexcept
{
    return QRectF(pixel_bounds_);
}

bool MaskRle::contains(double x, double y) const noexcept
{
    return x >= 0 && y >= 0 && x < width_ && y < height_ && containsPixel(int(x), int(y));
}

bool MaskRle::containsPixel(int x, int y) const noexcept
{
    if (!pixel_bounds_.contains(x, y))
        return false;
    auto key = std::make_pair(y, x);
    auto it  = std::lower_bound(runs_.begin(), runs_.end(), key,
                                [](auto r, auto k) { return std::make_pair(r.row, r.col_end) < k; });
    return it != runs_.end() && it->row == y && it->col_begin <= x;
}

MaskRle MaskRle::translated(int dx, int dy) const
{
    if (std::abs(int64_t(dx)) >= width_ || std::abs(int64_t(dy)) >= height_)
        return {width_, height_, {}};
    auto rs = runs_;
    for (auto &r : rs)
    {
        r.row += dy;
        r.col_begin += dx;
        r.col_end += dx;
    }
    return {width_, height_, std::move(rs)};
}

MaskRle MaskRle::resized(int w, int h) const
{
    if (width_ == w && height_ == h)
        return *this;
    if (w <= 0 || h <= 0 || w > 65536 || h > 65536 || isEmpty())
        return {w, h, {}};
    std::vector<MaskRun> rs;
    auto                 scale = [](int i, int dest, int src)
    {
        return int((int64_t(i) * dest + src - 1) / src);
    };
    for (auto r : runs_)
    {
        int x = scale(r.col_begin, w, width_), end = scale(r.col_end + 1, w, width_) - 1;
        if (x > end)
            continue;
        for (int y = scale(r.row, h, height_), last = scale(r.row + 1, h, height_); y < last; ++y)
            rs.push_back({y, x, end});
    }
    return {w, h, std::move(rs)};
}

void MaskRle::paintInto(cv::Mat &m, uint8_t v) const
{
    if (m.type() != CV_8UC1)
        return;
    for (auto r : runs_)
    {
        if (r.row >= m.rows)
            break;
        if (r.col_begin < m.cols)
            std::memset(m.ptr(r.row) + r.col_begin, v, std::min(m.cols, r.col_end + 1) - r.col_begin);
    }
}

cv::Mat MaskRle::toRoiCvMat(const QRect &roi, uint8_t v) const
{
    if (roi.isEmpty())
        return {};
    cv::Mat m     = cv::Mat::zeros(roi.height(), roi.width(), CV_8U);
    auto    start = std::lower_bound(runs_.begin(), runs_.end(), roi.top(), [](auto r, int y) { return r.row < y; });
    for (auto it = start; it != runs_.end() && it->row <= roi.bottom(); ++it)
    {
        auto x = std::max(it->col_begin, roi.left()), e = std::min(it->col_end, roi.right());
        if (x <= e)
            std::memset(m.ptr(it->row - roi.top()) + x - roi.left(), v, e - x + 1);
    }
    return m;
}

cv::Mat MaskRle::toCvMat(uint8_t v) const
{
    return toRoiCvMat({0, 0, width_, height_}, v);
}

std::vector<uint8_t> MaskRle::toBinaryMask(uint8_t v) const
{
    auto m = toCvMat(v);
    return m.empty() ? std::vector<uint8_t>{} : std::vector<uint8_t>(m.datastart, m.dataend);
}

MaskRle MaskRle::fromRoiCvMat(const cv::Mat &m, const QRect &roi, int w, int h, uint8_t t)
{
    if (m.type() != CV_8UC1 || m.rows != roi.height() || m.cols != roi.width())
        return {};
    std::vector<MaskRun> rs;
    for (int y = 0; y < m.rows; ++y)
    {
        auto row = m.ptr<uchar>(y);
        int  x   = 0;
        while (x < m.cols)
        {
            if (row[x] < t)
            {
                ++x;
                continue;
            }
            int start = x++;
            while (x < m.cols && row[x] >= t) ++x;
            rs.push_back({y + roi.y(), start + roi.x(), x - 1 + roi.x()});
        }
    }
    return {w, h, std::move(rs)};
}

MaskRle MaskRle::fromCvMat(const cv::Mat &m, uint8_t t)
{
    return fromRoiCvMat(m, {0, 0, m.cols, m.rows}, m.cols, m.rows, t);
}

MaskRle MaskRle::fromBinaryMask(const uint8_t *d, int w, int h, uint8_t t)
{
    return d && w > 0 && h > 0 && w <= 65536 && h <= 65536 ? fromCvMat(cv::Mat(h, w, CV_8U, const_cast<uchar *>(d)), t)
                                                           : MaskRle{};
}

MaskRle MaskRle::fromPolygons(const std::vector<std::vector<QPointF>> &polys, int w, int h)
{
    if (w <= 0 || h <= 0 || w > 65536 || h > 65536)
        return {};
    QRect                               roi;
    std::vector<std::vector<cv::Point>> contours;
    for (auto &p : polys)
    {
        std::vector<cv::Point> pts;
        for (auto pt : normalizePolygon(p))
        {
            int x = qRound(std::clamp(pt.x(), 0., double(w - 1))), y = qRound(std::clamp(pt.y(), 0., double(h - 1)));
            pts.emplace_back(x, y);
            roi |= QRect(x, y, 1, 1);
        }
        if (pts.size() >= 3)
            contours.push_back(std::move(pts));
    }
    if (contours.empty())
        return {w, h, {}};
    cv::Mat m = cv::Mat::zeros(roi.height(), roi.width(), CV_8U);
    for (const auto &contour : contours)
    {
        const auto *points = contour.data();
        const int   count  = int(contour.size());
        cv::fillPoly(m, &points, &count, 1, 255, cv::LINE_8, 0, {-roi.x(), -roi.y()});
    }
    return fromRoiCvMat(m, roi, w, h);
}

std::vector<std::vector<QPointF>> MaskRle::toPolygons(bool largest, double eps) const
{
    if (isEmpty())
        return {};
    auto roi = pixel_bounds_.adjusted(-1, -1, 1, 1).intersected({0, 0, width_, height_});
    auto m   = toRoiCvMat(roi);
    auto ps  = maskToPolygons({m.datastart, m.dataend}, m.cols, m.rows, largest, eps);
    for (auto &p : ps)
        for (auto &pt : p) pt += roi.topLeft();
    return ps;
}

MaskRle MaskRle::unite(const std::vector<MaskRle> &masks)
{
    std::vector<MaskRun> rs;
    int                  w = 0, h = 0;
    for (auto &m : masks)
    {
        w = std::max(w, m.width_);
        h = std::max(h, m.height_);
        rs.insert(rs.end(), m.runs_.begin(), m.runs_.end());
    }
    return {w, h, std::move(rs)};
}

std::vector<MaskRle> MaskRle::splitConnectedComponents(int conn, int minArea) const
{
    if (isEmpty() || (conn != 4 && conn != 8))
        return {};
    auto                              m = toRoiCvMat(pixel_bounds_);
    cv::Mat                           labels, stats, centers;
    int                               n = cv::connectedComponentsWithStats(m, labels, stats, centers, conn);
    std::vector<std::vector<MaskRun>> groups(n);
    for (auto r : runs_)
        groups[labels.at<int>(r.row - pixel_bounds_.y(), r.col_begin - pixel_bounds_.x())].push_back(r);
    std::vector<MaskRle> result;
    for (int i = 1; i < n; ++i)
        if (stats.at<int>(i, cv::CC_STAT_AREA) >= minArea)
            result.emplace_back(width_, height_, std::move(groups[i]));
    std::stable_sort(result.begin(), result.end(), [](auto &a, auto &b) { return a.pixelCount() > b.pixelCount(); });
    return result;
}

MaskRle MaskRle::fillHoles(int maxArea) const
{
    if (isEmpty())
        return *this;
    auto    roi = pixel_bounds_.adjusted(-1, -1, 1, 1);
    auto    m   = toRoiCvMat(roi);
    cv::Mat labels, stats, centers;
    cv::connectedComponentsWithStats(~m, labels, stats, centers, 4);
    int outer = labels.at<int>(0, 0);
    for (int y = 0; y < m.rows; ++y)
    {
        auto row = m.ptr(y);
        auto lab = labels.ptr<int>(y);
        for (int x = 0; x < m.cols; ++x)
            if (lab[x] && lab[x] != outer && (maxArea <= 0 || stats.at<int>(lab[x], cv::CC_STAT_AREA) <= maxArea))
                row[x] = 255;
    }
    return fromRoiCvMat(m, roi, width_, height_);
}

bool MaskRle::hasHoles() const
{
    return !isEmpty() && fillHoles().pixelCount() != pixel_count_;
}

bool MaskRle::operator==(const MaskRle &o) const noexcept
{
    return width_ == o.width_ && height_ == o.height_ && runs_ == o.runs_;
}
} // namespace dltool::common
