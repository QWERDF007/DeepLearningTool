#include "data/MaskEditSession.h"

#include "common/WatershedRefiner.h"
#include "data/DataDef.h"
#include "data/DatasetIO.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <QFile>
#include <algorithm>
#include <cmath>

namespace dltool::data {
using common::MaskRle;
using common::WatershedRefiner;
using Tool = LabelCanvasEnums;

namespace {
cv::Rect cvRect(QRect r)
{
    return {r.x(), r.y(), r.width(), r.height()};
}

QPoint pixel(QPointF p)
{
    return {int(std::floor(p.x())), int(std::floor(p.y()))};
}
} // namespace

void MaskEditSession::setSubTool(int value)
{
    value = std::clamp(value, 0, 4);
    if (subTool_ == value)
        return;
    endStroke();
    subTool_ = value;
    emit toolSettingsChanged();
}

void MaskEditSession::setBrushShape(int value)
{
    value = std::clamp(value, 0, 1);
    if (brushShape_ == value)
        return;
    brushShape_ = value;
    emit toolSettingsChanged();
}

void MaskEditSession::setBrushSize(int value)
{
    value = std::clamp(value, 1, 200);
    if (brushSize_ == value)
        return;
    brushSize_ = value;
    emit toolSettingsChanged();
}

void MaskEditSession::setEdgeSensitivity(double value)
{
    value = std::clamp(value, 0., 1.);
    if (edgeSensitivity_ == value)
        return;
    edgeSensitivity_ = value;
    emit toolSettingsChanged();
}

void MaskEditSession::setEdgeSnapBandRadius(int value)
{
    value = std::clamp(value, 1, 64);
    if (edgeSnapBandRadius_ == value)
        return;
    edgeSnapBandRadius_ = value;
    emit toolSettingsChanged();
}

void MaskEditSession::setWatershedSmoothStrength(double value)
{
    value = std::clamp(value, 0., 1.);
    if (watershedSmoothStrength_ == value)
        return;
    watershedSmoothStrength_ = value;
    emit toolSettingsChanged();
}

void MaskEditSession::setTemporaryErase(bool value)
{
    if (temporaryErase_ == value)
        return;
    temporaryErase_ = value;
    emit toolSettingsChanged();
}

void MaskEditSession::endSession()
{
    previous_.reset();
    seed_roi_    = {};
    preview_roi_ = {};
    anchor_.reset();
    undo_.clear();
    redo_.clear();
    current_ = base_ = {};
    source_.release();
    work_.release();
    preview_.release();
    seeds_.release();
    pixels_ = 0;
    dirty_ = seeds_present_ = temporaryErase_ = false;
    image_id_ = label_id_ = -1;
    path_.clear();
    emit sessionChanged();
    emit activeChanged();
    emit historyChanged();
    emit watershedStateChanged();
    emit maskChanged();
    emit strokeAnchorChanged();
    emit toolSettingsChanged();
}

bool MaskEditSession::beginNewMask(qint64 id, const QString &path, int w, int h)
{
    if (id < 0 || w <= 0 || h <= 0 || w > 65536 || h > 65536 || active())
        return false;
    image_id_ = id;
    path_     = path;
    current_ = base_ = MaskRle(w, h, {});
    work_            = cv::Mat::zeros(h, w, CV_8U);
    emit sessionChanged();
    emit activeChanged();
    emit maskChanged();
    return true;
}

bool MaskEditSession::beginEditMask(qint64 id, qint64 image, const QString &path, int w, int h, const QByteArray &blob)
{
    MaskRle mask;
    if (id < 0 || !MaskRle::fromByteArray(blob, mask) || mask.isEmpty() || !beginNewMask(image, path, w, h))
        return false;
    label_id_ = id;
    base_     = mask.resized(w, h);
    restore(base_);
    emit sessionChanged();
    return true;
}

bool MaskEditSession::loadSource()
{
    if (!source_.empty())
        return true;
    QFile file(path_);
    if (file.open(QIODevice::ReadOnly))
    {
        const auto bytes = file.readAll();
        if (!bytes.isEmpty())
            source_ = cv::imdecode(cv::Mat(1, bytes.size(), CV_8U, const_cast<char *>(bytes.constData())),
                                   cv::IMREAD_COLOR);
    }
    if (!source_.empty() && source_.size() == work_.size())
        return true;
    source_.release();
    emit statusMessage("无法读取与画布尺寸一致的原图");
    return false;
}

const cv::Mat &MaskEditSession::workingMask() const noexcept
{
    return work_;
}

const cv::Mat &MaskEditSession::watershedSeeds() const noexcept
{
    return seeds_;
}

const cv::Mat &MaskEditSession::watershedPreview() const noexcept
{
    return preview_;
}

bool MaskEditSession::effectiveEraseMode() const noexcept
{
    return subTool_ == Tool::EraserTool || temporaryErase_;
}

void MaskEditSession::storeChange(const QRect &roi)
{
    const QRect area = roi.intersected(QRect(0, 0, imageWidth(), imageHeight()));
    if (area.isEmpty())
        return;
    auto                         patch = MaskRle::fromRoiCvMat(work_(cvRect(area)), area, imageWidth(), imageHeight());
    std::vector<common::MaskRun> runs  = patch.runs();
    runs.reserve(runs.size() + current_.runs().size());
    for (auto r : current_.runs())
    {
        if (r.row < area.top() || r.row > area.bottom() || r.col_end < area.left() || r.col_begin > area.right())
        {
            runs.push_back(r);
            continue;
        }
        if (r.col_begin < area.left())
            runs.push_back({r.row, r.col_begin, area.left() - 1});
        if (r.col_end > area.right())
            runs.push_back({r.row, area.right() + 1, r.col_end});
    }
    MaskRle after(imageWidth(), imageHeight(), std::move(runs));
    if (after == current_)
    {
        dirty_ = current_ != base_;
        emit maskChanged();
        return;
    }
    undo_.push_back(current_);
    if (undo_.size() > 30)
        undo_.pop_front();
    redo_.clear();
    current_ = std::move(after);
    pixels_  = current_.pixelCount();
    dirty_   = current_ != base_;
    emit maskDirty(roi);
    emit maskChanged();
    emit historyChanged();
}

void MaskEditSession::restore(const MaskRle &mask)
{
    current_ = mask;
    work_    = mask.toCvMat();
    pixels_  = mask.pixelCount();
    dirty_   = mask != base_;
    emit maskDirty({0, 0, imageWidth(), imageHeight()});
    emit maskChanged();
    emit historyChanged();
}

bool MaskEditSession::undo()
{
    endStroke();
    if (!canUndo())
        return false;
    redo_.push_back(current_);
    auto old = std::move(undo_.back());
    undo_.pop_back();
    restore(old);
    return true;
}

bool MaskEditSession::redo()
{
    endStroke();
    if (!canRedo())
        return false;
    undo_.push_back(current_);
    auto old = std::move(redo_.back());
    redo_.pop_back();
    restore(old);
    return true;
}

void MaskEditSession::beginStroke(const QPointF &p, bool right, bool shift)
{
    if (!active() || !QRect(0, 0, imageWidth(), imageHeight()).contains(pixel(p)))
        return;
    endStroke();
    if (subTool_ == Tool::FloodFillTool)
    {
        if (!right)
            applyFloodFill(p);
        return;
    }
    if (right && subTool_ != Tool::WatershedSeedTool)
        return;
    if (subTool_ == Tool::SnappingBrushTool && !loadSource())
        return;
    right_      = right;
    stroke_roi_ = {};
    previous_   = shift && anchor_ && subTool_ != Tool::WatershedSeedTool ? *anchor_ : pixel(p);
    paintStroke(pixel(p));
}

void MaskEditSession::continueStroke(const QPointF &p)
{
    if (previous_)
        paintStroke({std::clamp(pixel(p).x(), 0, work_.cols - 1), std::clamp(pixel(p).y(), 0, work_.rows - 1)});
}

void MaskEditSession::paintStroke(QPoint p)
{
    QPoint start = *previous_;
    int    r     = brushSize_ / 2;
    auto   roi   = QRect(start, p)
                   .normalized()
                   .adjusted(-r - 2, -r - 2, r + 2, r + 2)
                   .intersected({0, 0, work_.cols, work_.rows});
    cv::Point a(start.x(), start.y()), b(p.x(), p.y());
    previous_ = p;
    if (subTool_ == Tool::WatershedSeedTool)
    {
        if (seeds_.empty())
            seeds_ = cv::Mat::zeros(work_.size(), CV_8U);
        cv::line(seeds_, a, b, right_ ? 1 : 2, std::clamp(brushSize_ / 3, 2, 12));
        seeds_present_ = true;
        seed_roi_ |= roi;
        const auto changed = roi.united(preview_roi_);
        preview_.release();
        preview_roi_ = {};
        emit maskDirty(changed);
        emit watershedStateChanged();
        return;
    }
    auto      patch  = work_(cvRect(roi));
    int       before = cv::countNonZero(patch);
    const int value  = effectiveEraseMode() ? 0 : 255;
    if (subTool_ != Tool::SnappingBrushTool && brushShape_ == Tool::CircleBrush)
        cv::line(work_, a, b, value, brushSize_, cv::LINE_8);
    else
    {
        int length = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y));
        int count  = std::max(
            1, int(std::ceil(double(length) / (subTool_ == Tool::SnappingBrushTool ? std::max(2, r / 2) : 1))));
        for (int k = 0; k <= count; ++k)
        {
            auto q = start + (p - start) * (double(k) / count);
            if (subTool_ == Tool::SnappingBrushTool)
            {
                WatershedRefiner::applyEdgeAwareBrush(
                    source_, work_, q,
                    {std::max(1, r), brushShape_ == Tool::SquareBrush, edgeSensitivity_, effectiveEraseMode()});
            }
            else
                cv::rectangle(work_, {q.x() - r, q.y() - r, brushSize_, brushSize_}, value, -1);
        }
    }
    int delta = cv::countNonZero(patch) - before;
    if (delta)
    {
        pixels_ += delta;
        dirty_ = true;
        stroke_roi_ |= roi;
        emit maskDirty(roi);
        emit maskChanged();
    }
}

void MaskEditSession::endStroke()
{
    if (!previous_)
        return;
    auto p = *previous_;
    previous_.reset();
    if (subTool_ == Tool::WatershedSeedTool)
    {
        if (cv::countNonZero(seeds_ == 1) && cv::countNonZero(seeds_ == 2) && loadSource())
        {
            auto result = WatershedRefiner::segmentWithMarkers(source_, seeds_, {watershedSmoothStrength_, 64, false},
                                                               preview_);
            if (!result.ok)
                emit statusMessage(result.error);
            else
            {
                preview_roi_ = result.affected_roi;
                emit maskDirty(preview_roi_);
            }
        }
        emit watershedStateChanged();
        return;
    }
    anchor_ = p;
    emit strokeAnchorChanged();
    if (!stroke_roi_.isEmpty())
        storeChange(stroke_roi_);
}

bool MaskEditSession::applyFloodFill(const QPointF &p)
{
    if (!active())
        return false;
    auto q = pixel(p);
    if (!QRect(0, 0, work_.cols, work_.rows).contains(q) || work_.at<uchar>(q.y(), q.x()))
        return false;
    auto     copy = work_.clone();
    cv::Rect rect;
    cv::floodFill(copy, {q.x(), q.y()}, 255, &rect);
    if (rect.x == 0 || rect.y == 0 || rect.br().x == work_.cols || rect.br().y == work_.rows)
    {
        emit statusMessage("点击区域未封闭（已触及图像边界），请先闭合轮廓后再填充");
        return false;
    }
    work_ = copy;
    storeChange({rect.x, rect.y, rect.width, rect.height});
    return true;
}

bool MaskEditSession::fillAllHoles()
{
    endStroke();
    auto filled = current_.fillHoles();
    if (filled == current_)
        return false;
    work_ = filled.toCvMat();
    storeChange(filled.pixelBounds());
    return true;
}

bool MaskEditSession::runAutoEdgeSnap()
{
    endStroke();
    if (!active() || !loadSource())
        return false;
    cv::Mat refined;
    auto    result = WatershedRefiner::refineMaskEdge(source_, work_,
                                                      {edgeSnapBandRadius_, watershedSmoothStrength_, true, 16}, refined);
    if (!result.ok)
    {
        emit statusMessage(result.error);
        return false;
    }
    work_ = refined;
    storeChange(result.affected_roi);
    return true;
}

void MaskEditSession::clearWatershedSeeds()
{
    seeds_present_ = false;
    seeds_.release();
    preview_.release();
    emit maskDirty(seed_roi_.united(preview_roi_));
    seed_roi_    = {};
    preview_roi_ = {};
    emit watershedStateChanged();
}

bool MaskEditSession::applyWatershedPreview(bool subtract)
{
    if (!hasWatershedPreview())
        return false;
    work_.setTo(subtract ? 0 : 255, preview_);
    storeChange(preview_roi_);
    clearWatershedSeeds();
    return true;
}

void MaskEditSession::adjustBrushSizeByWheel(int delta)
{
    if (delta)
        setBrushSize(brushSize_ + (delta > 0 ? 1 : -1) * (brushSize_ < 20 ? 1 : brushSize_ < 80 ? 5 : 10));
}

QVariantMap MaskEditSession::buildCommitData() const
{
    return current_.isEmpty() || hasWatershedPreview() ? QVariantMap{} : DatasetIO::maskToLabelData(current_);
}
} // namespace dltool::data
