#include "DataIOInternal.h"
#include "core/CoreDef.h"
#include "data/DataManager.h"
#include "data/DatasetIO.h"
#include "data/LabelData.h"
#include "database/DataBase.h"
#include "ui/SignalHelper.h"

namespace dltool::data {
int DataManager::shapeActionsFor(const std::vector<int64_t> &ids) const
{
    if (!label_source_ || ids.empty()
        || (method_ != core::DeepLearningMethod::Segmentation && method_ != core::DeepLearningMethod::AnomalyDetection))
        return 0;
    const auto *first = label_source_->getLabelInstance(ids.front());
    if (!first)
        return 0;
    int               actions = ids.size() > 1 ? Merge : 0;
    std::set<int64_t> seen;
    for (auto id : ids)
    {
        const auto *label    = label_source_->getLabelInstance(id);
        const auto *geometry = label ? dynamic_cast<const SegLabelData_t *>(label->data().get()) : nullptr;
        if (!geometry || !seen.insert(id).second)
            return 0;
        actions |= geometry->isMask() ? ToPolygon : ToMask;
        if (label->imageId() != first->imageId() || label->labelClassId() != first->labelClassId())
            actions &= ~Merge;
    }
    if (ids.size() == 1 && (actions & ToPolygon))
        actions |= Split;
    return actions;
}

bool DataManager::convertLabelsToMask(const std::vector<int64_t> &ids)
{
    return applyShapeAction(ShapeAction::ToMask, ids);
}

bool DataManager::convertLabelsToPolygon(const std::vector<int64_t> &ids)
{
    return applyShapeAction(ShapeAction::ToPolygon, ids);
}

bool DataManager::mergeSelectedLabels(const std::vector<int64_t> &ids)
{
    return applyShapeAction(ShapeAction::Merge, ids);
}

bool DataManager::splitMaskLabel(int64_t id)
{
    return applyShapeAction(ShapeAction::Split, {id});
}

bool DataManager::applyShapeAction(ShapeAction action, const std::vector<int64_t> &ids)
{
    using common::MaskRle;
    using DB = database::ProjectDataBase;
    if (!database_ || labels_loading_ || isDataOperationRunning())
        return false;
    if (!(shapeActionsFor(ids) & action))
    {
        if (action == Merge)
            ui::SignalHelper::notifyWarn("合并区域", "请选择同一图像、同一类别的多个标注");
        return false;
    }
    DB::ReplaceLabelsPlan            plan;
    std::vector<int64_t>             updates, updated_images, added_images, deleted_images, added;
    std::vector<LabelData>           values;
    std::vector<LoadedLabelInstance> inserts;
    std::vector<MaskRle>             merged;
    bool                             holes = false;
    for (auto id : ids)
    {
        auto       *obj      = label_source_->getLabelInstance(id);
        const auto *geometry = static_cast<const SegLabelData_t *>(obj->data().get());
        const auto  image    = obj->imageId();
        auto        size     = imageSize(image);
        if (size.isEmpty())
        {
            int w = 0, h = 0;
            if (!DatasetIO::getImageDimensions(getImagePath(image), w, h))
                return false;
            size = {w, h};
        }
        if (action == ShapeAction::ToMask && geometry->isMask()
            || action == ShapeAction::ToPolygon && !geometry->isMask())
            continue;
        MaskRle mask = geometry->isMask() ? geometry->mask()
                                          : MaskRle::fromPolygons({geometry->points}, size.width(), size.height());
        if (mask.isEmpty())
            return false;
        std::vector<QVariantMap> outputs;
        if (action == ShapeAction::Merge)
        {
            merged.push_back(std::move(mask));
            if (id != ids.front())
            {
                plan.delete_label_ids.push_back(id);
                deleted_images.push_back(image);
            }
            if (id != ids.back())
                continue;
            obj = label_source_->getLabelInstance(ids.front());
            id  = ids.front();
            outputs.push_back(DatasetIO::maskToLabelData(MaskRle::unite(merged)));
        }
        else if (action == ShapeAction::ToPolygon)
        {
            holes |= mask.hasHoles();
            for (const auto &p : mask.toPolygons(false, detail::maskImportPolygonApproxRatio()))
                outputs.push_back(DatasetIO::pointsToLabelData(p, size.width(), size.height()));
        }
        else if (action == ShapeAction::Split)
        {
            auto parts = mask.splitConnectedComponents();
            if (parts.size() < 2)
            {
                ui::SignalHelper::notifyInfo("拆分区域", "当前 Mask 仅包含单个连通区域");
                return false;
            }
            for (auto &p : parts) outputs.push_back(DatasetIO::maskToLabelData(p));
        }
        else
            outputs.push_back(DatasetIO::maskToLabelData(mask));
        if (outputs.empty())
            return false;
        for (size_t i = 0; i < outputs.size(); ++i)
        {
            auto value = label_source_->helper()->createLabelData();
            value->fromQVariantMap(outputs[i], QRectF(QPointF{}, size));
            if (!i)
            {
                plan.updates.push_back({id, value->toBlob()});
                updates.push_back(id);
                updated_images.push_back(image);
                values.push_back(std::move(value));
            }
            else
            {
                plan.inserts.push_back({image, obj->labelClassId(), value->type(), value->toBlob(), obj->tagIds()});
                inserts.push_back({-1, image, obj->labelClassId(), std::move(value), obj->tagIds()});
                added_images.push_back(image);
            }
        }
    }
    if (updates.empty())
        return false;
    QString error;
    if (!database_->replaceLabelsAtomic(plan, added, error))
    {
        ui::SignalHelper::notifyError("更新标注", error);
        return false;
    }
    label_source_->updateLabelsDataFromMemory(updates, std::move(values));
    image_labels_list_->updateLabels(updated_images, updates);
    image_labels_table_->updateLabels(updated_images, updates);
    if (!added.empty())
    {
        for (size_t i = 0; i < added.size(); ++i) inserts[i].label_id = added[i];
        label_source_->addLabelsFromMemory(inserts);
        image_tags_->addRelationsFromMemory({}, inserts);
        image_source_->addImagesLabelIds(added_images, added);
        image_labels_list_->addLabels(added_images, added);
        image_labels_table_->addLabels(added_images, added);
    }
    auto &deleted = plan.delete_label_ids;
    if (!deleted.empty())
    {
        label_source_->removeLabelsFromMemory(deleted);
        image_source_->deleteImagesLabelIds(deleted_images, deleted);
        image_labels_list_->deleteLabels(deleted_images, deleted);
        image_labels_table_->deleteLabels(deleted_images, deleted);
    }
    datasets_->syncImageLabelState(image_source_, updated_images);
    image_info_->updateLabelInfo();
    global_filter_->refresh();
    if (action == ShapeAction::Merge)
    {
        auto idx = image_labels_table_->index(image_labels_table_->findRowByLabelId(ids.front()), 0);
        if (idx.isValid())
            image_labels_table_->selection()->setCurrentIndex(
                idx, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
    if (holes)
        ui::SignalHelper::notifyInfo("转换为多边形", "部分 Mask 包含内部孔洞，已仅保留外轮廓");
    return true;
}
} // namespace dltool::data
