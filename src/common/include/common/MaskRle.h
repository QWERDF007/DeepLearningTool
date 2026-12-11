#pragma once

#include "dltool/common/Export.h"

#include <opencv2/core.hpp>

#include <QByteArray>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <cstdint>
#include <string>
#include <vector>

namespace dltool::common {

struct COMMON_API MaskRun
{
    int32_t row{0};
    int32_t col_begin{0};
    int32_t col_end{0};

    bool operator==(const MaskRun &other) const noexcept = default;
};

class COMMON_API MaskRle
{
public:
    MaskRle() = default;
    MaskRle(int width, int height, std::vector<MaskRun> runs);

    int width() const noexcept
    {
        return width_;
    }

    int height() const noexcept
    {
        return height_;
    }

    const std::vector<MaskRun> &runs() const noexcept
    {
        return runs_;
    }

    bool isEmpty() const noexcept
    {
        return runs_.empty();
    }

    int64_t pixelCount() const noexcept
    {
        return pixel_count_;
    }

    QRect pixelBounds() const noexcept
    {
        return pixel_bounds_;
    }

    QRectF boundingBox() const noexcept;

    bool contains(double x, double y) const noexcept;
    bool containsPixel(int x, int y) const noexcept;

    void normalize();

    MaskRle translated(int dx, int dy) const;

    MaskRle resized(int target_width, int target_height) const;

    cv::Mat              toCvMat(uint8_t foreground_value = 255) const;
    cv::Mat              toRoiCvMat(const QRect &roi, uint8_t foreground_value = 255) const;
    std::vector<uint8_t> toBinaryMask(uint8_t foreground_value = 255) const;

    void paintInto(cv::Mat &target_8u, uint8_t value) const;

    std::vector<std::vector<QPointF>> toPolygons(bool keep_max = false, double approx_epsilon_ratio = 0.0) const;

    std::vector<MaskRle> splitConnectedComponents(int connectivity = 8, int min_area = 1) const;
    MaskRle              fillHoles(int max_hole_area = 0) const;
    bool                 hasHoles() const;

    static MaskRle fromBinaryMask(const uint8_t *data, int width, int height, uint8_t threshold = 1);
    static MaskRle fromCvMat(const cv::Mat &mask, uint8_t threshold = 1);
    static MaskRle fromRoiCvMat(const cv::Mat &roi_mask, const QRect &roi, int full_width, int full_height,
                                uint8_t threshold = 1);
    static MaskRle fromPolygons(const std::vector<std::vector<QPointF>> &polygons, int width, int height);
    static MaskRle unite(const std::vector<MaskRle> &masks);

    static bool          isMaskBlob(const std::vector<uint8_t> &blob) noexcept;
    static bool          isMaskBlob(const QByteArray &blob) noexcept;
    std::vector<uint8_t> toBlob() const;
    QByteArray           toByteArray() const;
    static bool          fromBlob(const std::vector<uint8_t> &blob, MaskRle &out);
    static bool          fromByteArray(const QByteArray &blob, MaskRle &out);

    std::string encodeCocoCompressedRle() const;
    static bool decodeCocoCompressedRle(const std::string &counts, int width, int height, MaskRle &out);
    static bool decodeCocoUncompressedRle(const std::vector<int64_t> &counts, int width, int height, MaskRle &out);

    bool operator==(const MaskRle &other) const noexcept;

private:
    int                  width_{0};
    int                  height_{0};
    std::vector<MaskRun> runs_;
    int64_t              pixel_count_{0};
    QRect                pixel_bounds_;
};

} // namespace dltool::common
