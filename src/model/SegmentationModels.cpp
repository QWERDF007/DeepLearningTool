#include "core/CoreDef.h"
#include "model/ModelRegistry.h"
#include "model/JsonModel.h"

namespace dltool::model { namespace {

constexpr int SegmentationMethod = dltool::core::DeepLearningMethod::Segmentation;

DLT_REGISTER_JSON_MODEL(SegmentationMethod, YoloV8Seg, "ultralytics", "YOLOv8-seg");

}} // namespace dltool::model
