#include "model/ModelParamsSchema.h"

#include "common/JsonUtils.h"
#include "common/Utils.h"
#include "parameter/ParameterSchema.h"
#include <QJsonArray>

namespace dltool::model {

ModelParamsSchema loadModelParamsSchema(const QString &framework_name, const QString &model_architecture)
{
    ModelParamsSchema schema;
    schema.config_path = common::runtimePath(QString("config/models/%1/%2.json").arg(framework_name, model_architecture));
    const auto model = common::json::loadObject(schema.config_path);
    schema.framework_name = model.value("framework").toString();
    schema.model_architecture = model.value("model_architecture").toString();
    schema.model_name = model.value("model_name").toString(model_architecture);
    schema.method = model.value("method").toString();
    if (schema.framework_name != framework_name || schema.model_architecture != model_architecture)
        throw std::runtime_error((schema.config_path + ": unexpected model identity").toStdString());

    const auto parseGroups = [&](const QString &key) {
        const auto array = model.value(key);
        if (!array.isArray())
            throw std::runtime_error((schema.config_path + ": expected array: " + key).toStdString());
        std::vector<ParamGroupDefinition> groups;
        for (const QJsonValue item : array.toArray())
        {
            ParamGroupDefinition group;
            group.name_en = item["name_en"].toString();
            group.name_cn = item["name_cn"].toString(group.name_en);
            group.description = item["description"].toString();
            group.enabled = item["enabled"].toBool(true);
            group.part_index = item["part_index"].toInt();
            for (const auto &field : item["params"].toArray())
                group.params.push_back(ParamDefinition{parameter::parseParameterSpec(field.toObject())});
            groups.push_back(std::move(group));
        }
        return groups;
    };
    schema.train_groups = parseGroups("train_params");
    schema.test_groups = parseGroups("test_params");
    return schema;
}

} // namespace dltool::model
