#include "data/MaskEditOverlayItem.h"

#include "MaskRaster.h"
#include "data/DataDef.h"

#include <QPainter>

namespace dltool::data {
void MaskEditOverlayItem::setSession(MaskEditSession *s)
{
    if (s == session_)
        return;
    if (session_)
        disconnect(session_, nullptr, this, nullptr);
    session_ = s;
    if (s)
    {
        connect(s, &QObject::destroyed, this,
                [this]
                {
                    session_ = nullptr;
                    reset();
                    emit sessionChanged();
                });
        connect(s, &MaskEditSession::sessionChanged, this, &MaskEditOverlayItem::reset);
        connect(s, &MaskEditSession::maskDirty, this, &MaskEditOverlayItem::refresh);
        connect(s, &MaskEditSession::toolSettingsChanged, this, [this] { update(); });
    }
    reset();
    emit sessionChanged();
}

void MaskEditOverlayItem::setFillColor(QColor v)
{
    if (v == fillColor_)
        return;
    fillColor_ = v;
    reset();
    emit fillColorChanged();
}

void MaskEditOverlayItem::setFillOpacity(qreal v)
{
    if (v == fillOpacity_)
        return;
    fillOpacity_ = v;
    reset();
    emit fillOpacityChanged();
}

void MaskEditOverlayItem::setOffsetX(qreal v)
{
    if (v == offsetX_)
        return;
    offsetX_ = v;
    update();
    emit offsetXChanged();
}

void MaskEditOverlayItem::setOffsetY(qreal v)
{
    if (v == offsetY_)
        return;
    offsetY_ = v;
    update();
    emit offsetYChanged();
}

void MaskEditOverlayItem::setFactor(qreal v)
{
    if (v == factor_)
        return;
    factor_ = v;
    update();
    emit factorChanged();
}

void MaskEditOverlayItem::setHoverImagePos(QPointF v)
{
    if (v == hoverImagePos_)
        return;
    hoverImagePos_ = v;
    update();
    emit hoverImagePosChanged();
}

void MaskEditOverlayItem::setHoverValid(bool v)
{
    if (v == hoverValid_)
        return;
    hoverValid_ = v;
    update();
    emit hoverValidChanged();
}

void MaskEditOverlayItem::setShiftHeld(bool v)
{
    if (v == shiftHeld_)
        return;
    shiftHeld_ = v;
    update();
    emit shiftHeldChanged();
}

void MaskEditOverlayItem::reset()
{
    if (!session_ || !session_->active())
    {
        cache_ = {};
        update();
        return;
    }
    QSize size(session_->imageWidth(), session_->imageHeight());
    if (cache_.size() != size)
        cache_ = QImage(size, QImage::Format_ARGB32_Premultiplied);
    refresh(cache_.rect());
}

void MaskEditOverlayItem::refresh(QRect changed)
{
    if (!session_ || cache_.isNull())
        return;
    detail::paintMaskRegion(cache_, session_->workingMask(), changed.adjusted(-1, -1, 1, 1), fillColor_, fillOpacity_,
                            210, session_->watershedSeeds(), session_->watershedPreview());
    update();
}

void MaskEditOverlayItem::paint(QPainter *p)
{
    if (!session_ || factor_ <= 0)
        return;
    p->translate(offsetX_, offsetY_);
    p->scale(factor_, factor_);
    p->setRenderHint(QPainter::SmoothPixmapTransform, false);
    if (!cache_.isNull())
        p->drawImage(0, 0, cache_);
    if (!hoverValid_)
        return;
    auto   pos = hoverImagePos_;
    auto   r   = session_->brushSize() / 2.;
    QRectF b(pos.x() - r, pos.y() - r, 2 * r, 2 * r);
    QPen   pen(Qt::black, 3 / factor_);
    p->setPen(pen);
    auto cursor = [&]
    {
        if (session_->brushShape() == LabelCanvasEnums::SquareBrush)
            p->drawRect(b);
        else
            p->drawEllipse(b);
    };
    cursor();
    pen.setColor(session_->effectiveEraseMode() ? Qt::red : Qt::white);
    pen.setWidthF(1 / factor_);
    p->setPen(pen);
    cursor();
    pen.setStyle(Qt::DashLine);
    p->setPen(pen);
    if (shiftHeld_ && session_->hasLastStrokePoint())
        p->drawLine(session_->lastStrokePoint(), pos);
    if (session_->subTool() == LabelCanvasEnums::SnappingBrushTool)
        p->drawEllipse(pos, r / 4, r / 4);
}
} // namespace dltool::data
