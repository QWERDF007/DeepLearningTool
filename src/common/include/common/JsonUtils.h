#pragma once

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <stdexcept>

namespace dltool::common::json {

inline QJsonObject loadObject(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error(QString("%1: %2").arg(path, file.errorString()).toStdString());
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError)
        throw std::runtime_error(QString("%1:%2: %3").arg(path).arg(error.offset).arg(error.errorString()).toStdString());
    if (!document.isObject())
        throw std::runtime_error(QString("%1: expected a JSON object").arg(path).toStdString());
    return document.object();
}

inline bool writeFileAtomic(const QString &path, const QJsonDocument &document, QString *error)
{
    QSaveFile file(path);
    const QByteArray bytes = document.toJson(QJsonDocument::Compact);
    if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit())
        return true;
    if (error)
        *error = QString("%1: %2").arg(path, file.errorString());
    return false;
}

} // namespace dltool::common::json
