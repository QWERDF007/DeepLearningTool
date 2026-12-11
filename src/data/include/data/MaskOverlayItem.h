#pragma once
#include "common/MaskRle.h"
#include "dltool/data/Export.h"

#include <QtQml/qqmlregistration.h>

#include <QImage>
#include <QQuickPaintedItem>

namespace dltool::data {
class DATA_API MaskOverlayItem : public QQuickPaintedItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MaskOverlayItem)
    Q_PROPERTY(QByteArray maskBlob READ maskBlob WRITE setMaskBlob NOTIFY maskBlobChanged FINAL)
    Q_PROPERTY(QColor fillColor READ fillColor WRITE setFillColor NOTIFY fillColorChanged FINAL)
    Q_PROPERTY(qreal fillOpacity READ fillOpacity WRITE setFillOpacity NOTIFY fillOpacityChanged FINAL)
    Q_PROPERTY(bool showOutline READ showOutline WRITE setShowOutline NOTIFY showOutlineChanged FINAL)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged FINAL)
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY hoveredChanged FINAL)
    Q_PROPERTY(bool showBoundingBox READ showBoundingBox WRITE setShowBoundingBox NOTIFY showBoundingBoxChanged FINAL)
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY lineWidthChanged FINAL)
    Q_PROPERTY(qreal offsetX READ offsetX WRITE setOffsetX NOTIFY offsetXChanged FINAL)
    Q_PROPERTY(qreal offsetY READ offsetY WRITE setOffsetY NOTIFY offsetYChanged FINAL)
    Q_PROPERTY(qreal factor READ factor WRITE setFactor NOTIFY factorChanged FINAL)
    Q_PROPERTY(bool useViewportMode READ useViewportMode WRITE setUseViewportMode NOTIFY useViewportModeChanged FINAL)
    Q_PROPERTY(QVariantMap coordinateViewport READ coordinateViewport WRITE setCoordinateViewport NOTIFY
                   coordinateViewportChanged FINAL)
    Q_PROPERTY(qreal sourceWidth READ sourceWidth WRITE setSourceWidth NOTIFY sourceWidthChanged FINAL)
    Q_PROPERTY(qreal sourceHeight READ sourceHeight WRITE setSourceHeight NOTIFY sourceHeightChanged FINAL)
    Q_PROPERTY(qreal paintedWidth READ paintedWidth WRITE setPaintedWidth NOTIFY paintedWidthChanged FINAL)
    Q_PROPERTY(qreal paintedHeight READ paintedHeight WRITE setPaintedHeight NOTIFY paintedHeightChanged FINAL)
public:
    using QQuickPaintedItem::QQuickPaintedItem;

    QByteArray maskBlob() const
    {
        return maskBlob_;
    }

    void setMaskBlob(QByteArray value);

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

    bool showOutline() const
    {
        return showOutline_;
    }

    void setShowOutline(bool value);

    bool selected() const
    {
        return selected_;
    }

    void setSelected(bool value);

    bool hovered() const
    {
        return hovered_;
    }

    void setHovered(bool value);

    bool showBoundingBox() const
    {
        return showBoundingBox_;
    }

    void setShowBoundingBox(bool value);

    qreal lineWidth() const
    {
        return lineWidth_;
    }

    void setLineWidth(qreal value);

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

    bool useViewportMode() const
    {
        return useViewportMode_;
    }

    void setUseViewportMode(bool value);

    QVariantMap coordinateViewport() const
    {
        return coordinateViewport_;
    }

    void setCoordinateViewport(QVariantMap value);

    qreal sourceWidth() const
    {
        return sourceWidth_;
    }

    void setSourceWidth(qreal value);

    qreal sourceHeight() const
    {
        return sourceHeight_;
    }

    void setSourceHeight(qreal value);

    qreal paintedWidth() const
    {
        return paintedWidth_;
    }

    void setPaintedWidth(qreal value);

    qreal paintedHeight() const
    {
        return paintedHeight_;
    }

    void setPaintedHeight(qreal value);
    void paint(QPainter *p) override;
signals:
    void maskBlobChanged();
    void fillColorChanged();
    void fillOpacityChanged();
    void showOutlineChanged();
    void selectedChanged();
    void hoveredChanged();
    void showBoundingBoxChanged();
    void lineWidthChanged();
    void offsetXChanged();
    void offsetYChanged();
    void factorChanged();
    void useViewportModeChanged();
    void coordinateViewportChanged();
    void sourceWidthChanged();
    void sourceHeightChanged();
    void paintedWidthChanged();
    void paintedHeightChanged();

private:
    QByteArray      maskBlob_{};
    QColor          fillColor_{Qt::red};
    qreal           fillOpacity_{0.3};
    bool            showOutline_{true};
    bool            selected_{};
    bool            hovered_{};
    bool            showBoundingBox_{};
    qreal           lineWidth_{1.5};
    qreal           offsetX_{};
    qreal           offsetY_{};
    qreal           factor_{1};
    bool            useViewportMode_{};
    QVariantMap     coordinateViewport_{};
    qreal           sourceWidth_{};
    qreal           sourceHeight_{};
    qreal           paintedWidth_{};
    qreal           paintedHeight_{};
    common::MaskRle mask_;
    QImage          cache_;
    void            rebuild();
};
} // namespace dltool::data
