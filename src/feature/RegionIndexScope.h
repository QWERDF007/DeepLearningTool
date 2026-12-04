#pragma once

#include "common/JsonUtils.h"
#include <QJsonArray>
#include <spdlog/spdlog.h>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace dltool::feature {

struct RegionIndexScope
{
    std::set<int64_t> dataset_ids;
    std::vector<std::string> failed_paths;

    static std::optional<RegionIndexScope> read(const QString &path)
    {
        if (!QFile::exists(path))
            return std::nullopt;
        try
        {
            const auto object = common::json::loadObject(path);
            if (!object.value("dataset_ids").isArray() || !object.value("failed_paths").isArray())
                return std::nullopt;
            RegionIndexScope scope;
            for (const auto &id : object.value("dataset_ids").toArray())
            {
                const qint64 value = id.toInteger(-1);
                if (value < 0)
                    return std::nullopt;
                scope.dataset_ids.insert(value);
            }
            for (const auto &p : object.value("failed_paths").toArray())
            {
                if (!p.isString())
                    return std::nullopt;
                scope.failed_paths.push_back(p.toString().toStdString());
            }
            return scope;
        }
        catch (const std::exception &error)
        {
            spdlog::warn("{}", error.what());
            return std::nullopt;
        }
    }

    void save(const QString &path) const
    {
        QJsonArray ids, paths;
        for (auto id : dataset_ids)
            ids.append(static_cast<qint64>(id));
        for (const auto &p : failed_paths)
            paths.append(QString::fromStdString(p));
        const QJsonObject object{{"dataset_ids", ids}, {"failed_paths", paths}};
        QString error;
        if (!common::json::writeFileAtomic(path, QJsonDocument(object), &error))
            throw std::runtime_error(error.toStdString());
    }
};

} // namespace dltool::feature
