#include "core/CoreDef.h"
#include "model/ModelRegistry.h"
#include "model/JsonModel.h"

namespace dltool::model { namespace {

constexpr int DetectionMethod        = dltool::core::DeepLearningMethod::Detection;
constexpr int SegmentationMethod     = dltool::core::DeepLearningMethod::Segmentation;
constexpr int AnomalyDetectionMethod = dltool::core::DeepLearningMethod::AnomalyDetection;

DLT_REGISTER_JSON_MODEL(DetectionMethod, FsSam2DetectionModel, "FS-SAM2", "FS-SAM2");
DLT_REGISTER_JSON_MODEL(SegmentationMethod, FsSam2SegmentationModel, "FS-SAM2", "FS-SAM2");
DLT_REGISTER_JSON_MODEL(AnomalyDetectionMethod, FsSam2AnomalyModel, "FS-SAM2", "FS-SAM2");

}} // namespace dltool::model
