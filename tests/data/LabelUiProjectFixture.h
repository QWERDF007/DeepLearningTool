#pragma once
#include "core/CoreDef.h"
#include "data/DataManager.h"
#include "data/LabelData.h"
#include "data/Labels.h"
#include "database/DataBase.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QTemporaryDir>

namespace dltool::data::testing {
inline bool createTestImage(const QString &path, const int width, const int height)
{
    QImage img(width, height, QImage::Format_RGB888);
    img.fill(Qt::white);
    return img.save(path, "PNG");
}

struct SampleProjectFixture
{
    QTemporaryDir                                      dir;
    std::unique_ptr<dltool::database::ProjectDataBase> database;
    std::unique_ptr<DataManager>                       data_manager;
    std::vector<int64_t>                               image_ids;
    std::vector<int64_t>                               class_ids;
    std::vector<int64_t>                               label_ids;

    bool init(const int      method     = static_cast<int>(dltool::core::DeepLearningMethod::Detection),
              const QString &firstImage = {})
    {
        if (!dir.isValid())
            return false;

        const QString project_path = QDir(dir.path()).filePath(QStringLiteral("ui_flow.dlpro"));
        database                   = std::make_unique<dltool::database::ProjectDataBase>(project_path);

        QString      err;
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        if (!database->initProject(QStringLiteral("UiFlow"), method, project_path, QStringLiteral(""), dir.path(), now,
                                   now, err))
        {
            return false;
        }

        int64_t ds_id = -1;
        if (!database->addDataset(QStringLiteral("测试"), ds_id, err))
            return false;

        const QStringList class_names = {QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("5")};
        const QStringList colors = {QStringLiteral("#e6194b"), QStringLiteral("#3cb44b"), QStringLiteral("#911eb4")};
        for (int i = 0; i < class_names.size(); ++i)
        {
            int64_t class_id = -1;
            if (!database->addLabelClass(class_names[i], colors[i], QString(), i, {}, class_id, err))
                return false;
            class_ids.push_back(class_id);
        }

        std::vector<QString> image_paths;
        for (int i = 0; i < 6; ++i)
        {
            if (i == 0 && !firstImage.isEmpty())
            {
                image_paths.push_back(firstImage);
                continue;
            }
            const QString img_path = QDir(dir.path()).filePath(QStringLiteral("img_%1.png").arg(i));
            if (!createTestImage(img_path, 640, 480))
                return false;
            image_paths.push_back(img_path);
        }
        if (!database->addImages(ds_id, image_paths, image_ids, err))
            return false;

        std::vector<int64_t>              lbl_img_ids;
        std::vector<int64_t>              lbl_cls_ids;
        std::vector<int64_t>              region_types;
        std::vector<std::vector<uint8_t>> regions;

        auto make_region = [method](const double x, const double y) -> std::vector<uint8_t>
        {
            if (method == static_cast<int>(dltool::core::DeepLearningMethod::AnomalyDetection)
                || method == static_cast<int>(dltool::core::DeepLearningMethod::Segmentation))
            {
                SegLabelData_t seg;
                seg.points = {QPointF(x, y), QPointF(x + 40, y), QPointF(x + 40, y + 30), QPointF(x, y + 30)};
                return seg.toBlob();
            }
            DetLabelData_t det;
            det.x      = x;
            det.y      = y;
            det.width  = 40;
            det.height = 30;
            return det.toBlob();
        };

        // img[0]: 18 labels of class[2] ("5"), 0 labels of class[0] ("1")
        for (int i = 0; i < 18; ++i)
        {
            lbl_img_ids.push_back(image_ids[0]);
            lbl_cls_ids.push_back(class_ids[2]);
            region_types.push_back(method);
            regions.push_back(make_region(10.0 + i * 5.0, 20.0));
        }
        // img[1]: 30 labels across class[0] ("1") and class[1] ("2")
        for (int i = 0; i < 30; ++i)
        {
            lbl_img_ids.push_back(image_ids[1]);
            lbl_cls_ids.push_back(class_ids[i % 2]);
            region_types.push_back(method);
            regions.push_back(make_region(10.0 + i * 5.0, 50.0));
        }

        if (!database->addLabels(lbl_img_ids, lbl_cls_ids, region_types, regions, label_ids, err))
            return false;

        data_manager = std::make_unique<DataManager>(method, database.get(), dir.path());
        data_manager->waitForOperations();
        QCoreApplication::processEvents();
        return data_manager->labelSource()->rowCount() == 48;
    }
};
} // namespace dltool::data::testing
