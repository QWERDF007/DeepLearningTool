#pragma once
#include "data/MaskEditSession.h"
#include "dltool/data/Export.h"

#include <QtQml/qqmlregistration.h>

#include <QImage>
#include <QQuickPaintedItem>

namespace dltool::data {
class DATA_API MaskEditOverlayItem : public QQuickPaintedItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MaskEditOverlayItem)
    Q_PROPERTY(MaskEditSession *session READ session WRITE setSession NOTIFY sessionChanged FINAL)
    Q_PROPERTY(QColor fillColor READ fillColor WRITE setFillColor NOTIFY fillColorChanged FINAL)
    Q_PROPERTY(qreal fillOpacity READ fillOpacity WRITE setFillOpacity NOTIFY fillOpacityChanged FINAL)
    Q_PROPERTY(qreal offsetX READ offsetX WRITE setOffsetX NOTIFY offsetXChanged FINAL)
    Q_PROPERTY(qreal offsetY READ offsetY WRITE setOffsetY NOTIFY offsetYChanged FINAL)
    Q_PROPERTY(qreal factor READ factor WRITE setFactor NOTIFY factorChanged FINAL)
    Q_PROPERTY(QPointF hoverImagePos READ hoverImagePos WRITE setHoverImagePos NOTIFY hoverImagePosChanged FINAL)
    Q_PROPERTY(bool hoverValid READ hoverValid WRITE setHoverValid NOTIFY hoverValidChanged FINAL)
    Q_PROPERTY(bool shiftHeld READ shiftHeld WRITE setShiftHeld NOTIFY shiftHeldChanged FINAL)
public:
    using QQuickPaintedItem::QQuickPaintedItem;

    MaskEditSession *session() const
    {
        return session_;
    }

    void setSession(MaskEditSession *value);

    QColor fillColor() const
    {
        return fillColor_;
    }

    void setFillColor(QColor value);

    qreal fillOpacity() const
    {
        return fillOpacity_;
    }

    void setFillOpacity(qreal value);

    qreal offsetX() const
    {
        return offsetX_;
    }

    void setOffsetX(qreal value);

    qreal offsetY() const
    {
        return offsetY_;
    }

    void setOffsetY(qreal value);

    qreal factor() const
    {
        return factor_;
    }

    void setFactor(qreal value);

    QPointF hoverImagePos() const
    {
        return hoverImagePos_;
    }

    void setHoverImagePos(QPointF value);

    bool hoverValid() const
    {
        return hoverValid_;
    }

    void setHoverValid(bool value);

    bool shiftHeld() const
    {
        return shiftHeld_;
    }

    void setShiftHeld(bool value);
    void paint(QPainter *p) override;
signals:
    void sessionChanged();
    void fillColorChanged();
    void fillOpacityChanged();
    void offsetXChanged();
    void offsetYChanged();
    void factorChanged();
    void hoverImagePosChanged();
    void hoverValidChanged();
    void shiftHeldChanged();

private:
    MaskEditSession *session_{};
    QColor           fillColor_{Qt::red};
    qreal            fillOpacity_{0.3};
    qreal            offsetX_{};
    qreal            offsetY_{};
    qreal            factor_{1};
    QPointF          hoverImagePos_{};
    bool             hoverValid_{};
    bool             shiftHeld_{};
    QImage           cache_;
    void             refresh(QRect changed);
    void             reset();
};
} // namespace dltool::data
