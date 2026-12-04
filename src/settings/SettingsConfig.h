#pragma once

#include "common/JsonUtils.h"
#include <QDir>
#include <QJsonArray>

namespace dltool::settings {

struct ConfigField
{
    QString section;
    QJsonObject object;
};

struct ConfigGroup
{
    QString file;
    QString key;
    QJsonObject object;
    QList<ConfigField> fields;
};

inline QList<ConfigGroup> readSettingsGroups(const QDir &dir)
{
    QList<ConfigGroup> groups;
    for (const QFileInfo &file : dir.entryInfoList({"*.json"}, QDir::Files, QDir::Name))
    {
        const auto root = common::json::loadObject(file.absoluteFilePath());
        for (auto it = root.begin(); it != root.end(); ++it)
        {
            ConfigGroup group{file.absoluteFilePath(), it.key(), it.value().toObject(), {}};
            const auto sections = group.object.value("sections");
            if (!sections.isArray())
                throw std::runtime_error((group.file + ": expected sections array").toStdString());
            for (const QJsonValue section : sections.toArray())
            {
                const QString name = section["name"].toString();
                if (name.isEmpty() || !section["fields"].isArray())
                    throw std::runtime_error((group.file + ": expected section name and fields array").toStdString());
                for (const auto &field : section["fields"].toArray())
                    group.fields.append({name, field.toObject()});
            }
            groups.append(std::move(group));
        }
    }
    if (groups.isEmpty())
        throw std::runtime_error((dir.absolutePath() + ": no settings groups").toStdString());
    return groups;
}

} // namespace dltool::settings
