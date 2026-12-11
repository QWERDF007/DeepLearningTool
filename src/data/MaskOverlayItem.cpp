#include "data/MaskOverlayItem.h"

#include "MaskRaster.h"

#include <QPainter>

namespace dltool::data {
void MaskOverlayItem::setMaskBlob(QByteArray v)
{
    if (maskBlob_ == v)
        return;
    maskBlob_ = v;
    mask_     = {};
    common::MaskRle::fromByteArray(v, mask_);
    rebuild();
    emit maskBlobChanged();
}

void MaskOverlayItem::setFillColor(QColor v)
{
    if (fillColor_ == v)
        return;
    fillColor_ = v;
    rebuild();
    emit fillColorChanged();
}

void MaskOverlayItem::setFillOpacity(qreal v)
{
    if (fillOpacity_ == v)
        return;
    fillOpacity_ = v;
    rebuild();
    emit fillOpacityChanged();
}

void MaskOverlayItem::setShowOutline(bool v)
{
    if (showOutline_ == v)
        return;
    showOutline_ = v;
    rebuild();
    emit showOutlineChanged();
}

void MaskOverlayItem::setSelected(bool v)
{
    if (selected_ == v)
        return;
    selected_ = v;
    rebuild();
    emit selectedChanged();
}

void MaskOverlayItem::setHovered(bool v)
{
    if (hovered_ == v)
        return;
    hovered_ = v;
    rebuild();
    emit hoveredChanged();
}

void MaskOverlayItem::setShowBoundingBox(bool v)
{
    if (showBoundingBox_ == v)
        return;
    showBoundingBox_ = v;
    update();
    emit showBoundingBoxChanged();
}

void MaskOverlayItem::setLineWidth(qreal v)
{
    if (lineWidth_ == v)
        return;
    lineWidth_ = v;
    update();
    emit lineWidthChanged();
}

void MaskOverlayItem::setOffsetX(qreal v)
{
    if (offsetX_ == v)
        return;
    offsetX_ = v;
    update();
    emit offsetXChanged();
}

void MaskOverlayItem::setOffsetY(qreal v)
{
    if (offsetY_ == v)
        return;
    offsetY_ = v;
    update();
    emit offsetYChanged();
}

void MaskOverlayItem::setFactor(qreal v)
{
    if (factor_ == v)
        return;
    factor_ = v;
    update();
    emit factorChanged();
}

void MaskOverlayItem::setUseViewportMode(bool v)
{
    if (useViewportMode_ == v)
        return;
    useViewportMode_ = v;
    update();
    emit useViewportModeChanged();
}

void MaskOverlayItem::setCoordinateViewport(QVariantMap v)
{
    if (coordinateViewport_ == v)
        return;
    coordinateViewport_ = v;
    update();
    emit coordinateViewportChanged();
}

void MaskOverlayItem::setSourceWidth(qreal v)
{
    if (sourceWidth_ == v)
        return;
    sourceWidth_ = v;
    update();
    emit sourceWidthChanged();
}

void MaskOverlayItem::setSourceHeight(qreal v)
{
    if (sourceHeight_ == v)
        return;
    sourceHeight_ = v;
    update();
    emit sourceHeightChanged();
}

void MaskOverlayItem::setPaintedWidth(qreal v)
{
    if (paintedWidth_ == v)
        return;
    paintedWidth_ = v;
    update();
    emit paintedWidthChanged();
}

void MaskOverlayItem::setPaintedHeight(qreal v)
{
    if (paintedHeight_ == v)
        return;
    paintedHeight_ = v;
    update();
    emit paintedHeightChanged();
}

void MaskOverlayItem::rebuild()
{
    const auto b = mask_.pixelBounds();
    cache_       = QImage(b.size(), QImage::Format_ARGB32_Premultiplied);
    if (!cache_.isNull())
        detail::paintMaskRegion(cache_, mask_.toRoiCvMat(b), cache_.rect(), fillColor_, fillOpacity_,
                                showOutline_ ? (selected_  ? 255
                                                : hovered_ ? 235
                                                           : 210)
                                             : 0);
    update();
}

void MaskOverlayItem::paint(QPainter *p)
{
    if (cache_.isNull())
        return;
    const auto b  = mask_.pixelBounds();
    double     sx = factor_, sy = factor_, ox = offsetX_, oy = offsetY_;
    if (useViewportMode_)
    {
        if (sourceWidth_ <= 0 || sourceHeight_ <= 0 || !coordinateViewport_.value("valid").toBool())
            return;
        sx = paintedWidth_ / sourceWidth_;
        sy = paintedHeight_ / sourceHeight_;
        ox = (width() - paintedWidth_) / 2 - coordinateViewport_.value("x").toDouble() * sx;
        oy = (height() - paintedHeight_) / 2 - coordinateViewport_.value("y").toDouble() * sy;
    }
    if (sx <= 0 || sy <= 0)
        return;
    QRectF target(ox + b.x() * sx, oy + b.y() * sy, b.width() * sx, b.height() * sy);
    auto   clip = target.intersected(boundingRect());
    if (clip.isEmpty())
        return;
    p->setRenderHint(QPainter::SmoothPixmapTransform, false);
    p->drawImage(
        clip, cache_,
        QRectF((clip.x() - target.x()) / sx, (clip.y() - target.y()) / sy, clip.width() / sx, clip.height() / sy));
    if (showBoundingBox_)
    {
        p->setPen(QPen(fillColor_, lineWidth_, Qt::DashLine));
        p->drawRect(target);
    }
}
} // namespace dltool::data
