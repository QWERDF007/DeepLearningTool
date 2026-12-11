#pragma once
#include "common/MaskRle.h"
#include "dltool/data/Export.h"

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QVariantMap>
#include <deque>
#include <optional>

namespace dltool::data {
class DATA_API MaskEditSession : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MaskEditSession)

    Q_PROPERTY(bool active READ active NOTIFY activeChanged FINAL)
    Q_PROPERTY(qint64 editingLabelId READ editingLabelId NOTIFY sessionChanged FINAL)
    Q_PROPERTY(bool isEditingExisting READ isEditingExisting NOTIFY sessionChanged FINAL)
    Q_PROPERTY(bool dirty READ dirty NOTIFY maskChanged FINAL)
    Q_PROPERTY(qint64 pixelCount READ pixelCount NOTIFY maskChanged FINAL)
    Q_PROPERTY(int imageWidth READ imageWidth NOTIFY sessionChanged FINAL)
    Q_PROPERTY(int imageHeight READ imageHeight NOTIFY sessionChanged FINAL)

    Q_PROPERTY(int subTool READ subTool WRITE setSubTool NOTIFY toolSettingsChanged FINAL)
    Q_PROPERTY(int brushShape READ brushShape WRITE setBrushShape NOTIFY toolSettingsChanged FINAL)
    Q_PROPERTY(int brushSize READ brushSize WRITE setBrushSize NOTIFY toolSettingsChanged FINAL)
    Q_PROPERTY(double edgeSensitivity READ edgeSensitivity WRITE setEdgeSensitivity NOTIFY toolSettingsChanged FINAL)
    Q_PROPERTY(
        int edgeSnapBandRadius READ edgeSnapBandRadius WRITE setEdgeSnapBandRadius NOTIFY toolSettingsChanged FINAL)
    Q_PROPERTY(double watershedSmoothStrength READ watershedSmoothStrength WRITE setWatershedSmoothStrength NOTIFY
                   toolSettingsChanged FINAL)
    Q_PROPERTY(bool temporaryErase READ temporaryErase WRITE setTemporaryErase NOTIFY toolSettingsChanged FINAL)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged FINAL)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged FINAL)
    Q_PROPERTY(bool hasWatershedSeeds READ hasWatershedSeeds NOTIFY watershedStateChanged FINAL)
    Q_PROPERTY(bool hasWatershedPreview READ hasWatershedPreview NOTIFY watershedStateChanged FINAL)
    Q_PROPERTY(bool hasLastStrokePoint READ hasLastStrokePoint NOTIFY strokeAnchorChanged FINAL)
    Q_PROPERTY(QPointF lastStrokePoint READ lastStrokePoint NOTIFY strokeAnchorChanged FINAL)

public:
    using QObject::QObject;

    bool active() const
    {
        return image_id_ >= 0;
    }

    qint64 editingLabelId() const
    {
        return label_id_;
    }

    bool isEditingExisting() const
    {
        return label_id_ >= 0;
    }

    bool dirty() const
    {
        return dirty_;
    }

    qint64 pixelCount() const
    {
        return pixels_;
    }

    int imageWidth() const
    {
        return work_.cols;
    }

    int imageHeight() const
    {
        return work_.rows;
    }

    bool canUndo() const
    {
        return !undo_.empty();
    }

    bool canRedo() const
    {
        return !redo_.empty();
    }

    bool hasWatershedSeeds() const
    {
        return seeds_present_;
    }

    bool hasWatershedPreview() const
    {
        return !preview_.empty();
    }

    bool hasLastStrokePoint() const
    {
        return anchor_.has_value();
    }

    QPointF lastStrokePoint() const
    {
        return anchor_.value_or(QPoint{});
    }

    int subTool() const
    {
        return subTool_;
    }

    void setSubTool(int value);

    int brushShape() const
    {
        return brushShape_;
    }

    void setBrushShape(int value);

    int brushSize() const
    {
        return brushSize_;
    }

    void setBrushSize(int value);

    double edgeSensitivity() const
    {
        return edgeSensitivity_;
    }

    void setEdgeSensitivity(double value);

    int edgeSnapBandRadius() const
    {
        return edgeSnapBandRadius_;
    }

    void setEdgeSnapBandRadius(int value);

    double watershedSmoothStrength() const
    {
        return watershedSmoothStrength_;
    }

    void setWatershedSmoothStrength(double value);

    bool temporaryErase() const
    {
        return temporaryErase_;
    }

    void             setTemporaryErase(bool value);
    Q_INVOKABLE bool beginNewMask(qint64 image_id, const QString &image_path, int width, int height);
    Q_INVOKABLE bool beginEditMask(qint64 label_id, qint64 image_id, const QString &image_path, int width, int height,
                                   const QByteArray &mask_blob);
    Q_INVOKABLE void endSession();

    Q_INVOKABLE void beginStroke(const QPointF &image_pos, bool right_button = false, bool shift_line = false);
    Q_INVOKABLE void continueStroke(const QPointF &image_pos);
    Q_INVOKABLE void endStroke();

    Q_INVOKABLE bool applyFloodFill(const QPointF &image_pos);
    Q_INVOKABLE bool fillAllHoles();
    Q_INVOKABLE bool runAutoEdgeSnap();
    Q_INVOKABLE bool applyWatershedPreview(bool subtract = false);
    Q_INVOKABLE void clearWatershedSeeds();

    Q_INVOKABLE void adjustBrushSizeByWheel(int angle_delta_y);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();

    /// 构建待提交给 DataManager::addLabel / updateLabels 的 QVariantMap；空掩膜返回空 map
    Q_INVOKABLE QVariantMap buildCommitData() const;

    /// 供 MaskEditOverlayItem 零拷贝读取的 C++ 访问器（仅 GUI 线程调用）
    const cv::Mat &workingMask() const noexcept;
    const cv::Mat &watershedSeeds() const noexcept;
    const cv::Mat &watershedPreview() const noexcept;
    bool           effectiveEraseMode() const noexcept;

signals:
    void activeChanged();
    void sessionChanged();
    void toolSettingsChanged();
    void maskChanged();
    void maskDirty(const QRect &dirty_rect);
    void historyChanged();
    void watershedStateChanged();
    void strokeAnchorChanged();
    void statusMessage(const QString &message);

private:
    bool                        loadSource();
    void                        storeChange(const QRect &roi);
    void                        restore(const common::MaskRle &mask);
    void                        paintStroke(QPoint point);
    cv::Mat                     work_, source_, seeds_, preview_;
    QString                     path_;
    common::MaskRle             base_, current_;
    std::deque<common::MaskRle> undo_, redo_;
    std::optional<QPoint>       anchor_, previous_;
    QRect                       stroke_roi_, seed_roi_, preview_roi_;
    bool                        right_{}, dirty_{}, seeds_present_{};
    qint64                      image_id_{-1}, label_id_{-1}, pixels_{};
    int                         subTool_{0};
    int                         brushShape_{0};
    int                         brushSize_{21};
    double                      edgeSensitivity_{0.5};
    int                         edgeSnapBandRadius_{8};
    double                      watershedSmoothStrength_{0.3};
    bool                        temporaryErase_{false};
};
} // namespace dltool::data
