# DeepLearningTool 文档

这是仓库级文档入口。文档只保留跨模块、跨命令的稳定约定；具体接口、文件清单和参数定义以源码、CMake 与 JSON 为准。

## 按目的阅读

| 目的 | 文档 |
| --- | --- |
| 理解模块边界、对象关系和任务链路 | [架构](ARCHITECTURE.md) |
| 查找模块入口和模块级说明 | [模块索引](MODULES.md) |
| 使用受治理的仓库认知索引 | [AOCI 入口](../aoci.txt)；[索引和观察范围](../.aoci/config.json)；运行合同见 [AGENTS.md](../AGENTS.md) |
| 理解项目、模型和任务文件如何落盘 | [数据模型与存储](DATA_MODEL.md) |
| 配置环境、构建程序和开发构建 | [开发指南](DEVELOPMENT.md) |
| 运行普通测试和项目级分层测试 | [测试指南](TESTING.md) |
| 查看离线帮助与用户手册的功能规格 | [离线帮助规格](HELP_DOCUMENTATION_SPEC.md) |
| 领取离线帮助与用户手册的纵向任务 | [离线帮助票据](help-documentation-tickets/README.md) |
| 使用 Mask 标注、贴边工具及形态转换 | [标注操作手册](manual/guide_annotation.md) |
| 查看当前代码结构、运行链路和架构风险 | [代码结构分析](分析.md) |
| 查看可交互架构图与源码证据 | [系统架构图](系统架构图.html) |
| 按阶段实施架构改进并核对验收范围 | [架构收敛实施规格](REFACTOR_SPEC.md) |
| 领取具有明确依赖和验收条件的开发任务 | [架构收敛任务](refactor-tickets/README.md) |
| 查看已确认的专项设计决策 | [访谈记录](#设计记录) |

## 单一事实源

- 构建入口和选项：[`CMakeLists.txt`](../CMakeLists.txt) 与 [`cmake/`](../cmake/)。
- 模块目标和依赖：[`src/CMakeLists.txt`](../src/CMakeLists.txt) 及各模块的 `CMakeLists.txt`。
- 模型和设置参数：[`config/models/`](../config/models/) 与 [`config/settings/`](../config/settings/)。
- 数据库表结构：[`src/database/include/database/ddl/`](../src/database/include/database/ddl/)。
- 测试注册和执行实现：[`tests/`](../tests/)、[`tools/run_model_tests.py`](../tools/run_model_tests.py)、[`tools/run_project_tests.py`](../tools/run_project_tests.py)。

文档中的接口名称只用于定位源码，不替代头文件注释或实现。发生代码、CMake 或配置变更时，应优先更新对应事实源，再检查本目录中的导航和稳定约定。

## 设计记录

以下文件是已确认的专项访谈记录，保留原文作为设计决策依据：

- [模型模块重构访谈](GRILL_ME_MODEL_REFACTOR.md)
- [推理与评估参数拆分访谈](GRILL_ME_EVALUATION_PARAMETER_SPLIT.md)
- [异常检测实例分割与热力图访谈](GRILL_ME_ANOMALY_SEGMENTATION_HEATMAP.md)
- [动态自适应最优阈值搜索访谈](GRILL_ME_ADAPTIVE_THRESHOLD_SEARCH.md)
