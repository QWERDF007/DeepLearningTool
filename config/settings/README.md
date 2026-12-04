# 设置配置

每份 JSON 定义一个设置分组。`sections` 与 `fields` 按数组顺序显示；可直接参考 [区域检索设置](RegionSearchSettings.json)。区域检索的模型预设在 [profiles](../profiles/) 下，随发布包一起交付。

[配置读取](../../src/settings/SettingsConfig.h)供运行时和[类型化键生成器](../../tools/settings_keygen.cpp)共用。公共参数字段的解释见 [ParameterSchema](../../src/parameter/ParameterSchema.cpp)。
