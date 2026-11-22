# WORKLOG

## ⏳ 待你裁决

<!-- 仅记录必须由用户决定的阻塞事项；无则留空。 -->

## 示例条目（固定示例，请勿修改）

<!--
### YYYY-MM-DD｜示例
- **目标**：说明本轮要交付的结果。
- **当前状态**：说明已完成与未完成事项。
- **验证证据**：记录执行过的关键命令及关键结果。
- **下一步**：说明后续继续时应直接执行的动作。
-->

## 真实日志（最新在前）
### 2026-11-22｜建立 AOCI 项目索引

- **目标**：接入本机 AOCI MCP，为当前仓库建立完整索引并提供面板链接。
- **当前状态**：AOCI MCP 已通过 stdio 握手验证，服务为 `aoci-code 0.2.0-rc3`；项目配置见 `.codex/config.toml`，索引入口见 [aoci.txt](aoci.txt)。597 个文本文件条目及项目概览已建立，7 个二进制文件由工具跳过；生产范围的测试与子模块保留 Observe 策略。本地面板已后台启动于 `http://127.0.0.1:4018/`。
- **验证证据**：`aoci verify --json` 返回 `structure_valid=true`、`governance_aligned=true`，597 个条目尺度全部匹配，missing/orphan/stale 均为空；`aoci check --json` 返回 `ok=true`、退出码 0；全部 R 引用路径已核查存在。`aoci ui --detach --json` 返回后台 PID 17656；面板首页、带访问令牌的 `/api/repos` 与 `/api/state` 均为 HTTP 200，状态确认 597 条、Guide complete、Codex MCP 配置有效。未修改业务源码，未运行应用测试。
- **下一步**：使用 `E:/Softwares/aoci/aoci.exe --repo D:/Project/DeepLearningTool ui --detach --json` 取得含访问令牌的完整面板链接；新会话加载项目 MCP 配置后按 AGENTS 中的 AOCI 入口读取认知。源码变化后在稳定状态维护索引，不应重复初始化或全量扫描。

### 2026-11-22｜拉取最新代码并完成 Release 构建

- **目标**：拉取 `dev` 分支最新代码及子模块，并完成 Release 构建与基础烟测。
- **当前状态**：完成 `git pull --ff-only` 同步到 `2ee5b63`；更新子模块 `3rdparty/QuickUI` 至 `840962c`；保留 `3rdparty/sqlpp11` 已有工作区改动；完成 CMake 配置与 MSVC Release 全量编译；执行 `tst_dltool_tool` 烟测通过。
- **验证证据**：
  - `git pull --ff-only` → 成功快进（同步 `3rdparty/QuickUI` 和 `tools/dependencies.yaml`）。
  - `git submodule update --init --recursive 3rdparty/QuickUI` → 检出 `840962c3656147ac912b78e801d23dca1c07dc34`。
  - `cmake -S . -B build -DDLT_BUILD_TESTS=ON` → 配置完成（exit code 0）。
  - `cmake --build build --config Release --parallel 8` → 编译成功（exit code 0，产出 `build/bin/quickui.dll` 与 `build/bin/dltool.exe`）。
  - `ctest --test-dir build -C Release -R "^tst_dltool_tool$" --output-on-failure` → 1/1（100%）通过。
- **下一步**：按需启动 `build/bin/dltool.exe` 进行真实界面测试或根据需求进行发布部署。

### 2026-11-08｜还原顶部菜单栏Tab字号与悬浮效果、解耦QuickUI与VisionRT主题边界

- **目标**：还原顶部菜单栏（Header / TabBar）的默认字体大小（恢复为 20px / Subtitle 规格）与悬浮高亮反馈（消除 32px 突兀断截悬空灰方块及文字隐形消失缺陷）；解耦 QuickUI 的 Dark / Light 双主题机制，明确 QuickUI 负责通用调色板、VisionRT 专属配色由其自身 Theme 定义的职责边界；重新编译、运行单元测试并打包部署到 `E:\Softwares\dltool`。
- **当前状态**：
  1. QuickUI：重构 `3rdparty/QuickUI/src/controls/QuiTabButton.qml`，恢复默认字体为 `QuiFont.Subtitle`（20px DemiBold），移除写死 `implicitHeight: 32` 恢复自然充满，恢复 `normalColor: QuiColor.Primary`（深色模式下与 Header 背景一体融为纯色），重构状态机内建文字色彩驱动（常态 `QuiColor.FontPrimary`、选中 `QuiColor.Highlight`、悬停 `#FFFFFF` 亮白高亮、禁用 `QuiColor.FontDark`），彻底消除悬浮吞字与悬空灰方块问题。
  2. QuickUI 契约测试：在 `3rdparty/QuickUI/tests/qml/QuiLayoutContainerControlsTest.qml` 中扩展对 `QuiTabButton` 默认字体、基础色及选中状态颜色反色的断言。
  3. 项目层 QML 净化：优化 `src/tool/qml/header/Header.qml` 中 TabButton 的高度约束为 `height: parent ? parent.height : 36`，并清理 `Header.qml`、`TrainPanel.qml`、`SettingsDialog.qml` 中外部多余的手动三元文字颜色绑定，完全由组件内建单一真相源驱动。
  4. 梳理并向用户明确 `D:\Project\VisionRT` 的关联范围：`VisionTools`（算子扩展包强依赖）、`E:\Softwares\VisionRT`（现场发布包）、与本项目共享的 `QuickUI` 和 `InferRT`；明确 QuickUI 通用调色板与 VisionRT 专属 `Theme` 的隔离架构。
  5. 增量编译 `quickui` 与 `dltool`，运行相关 CTest 测试全部通过；执行 `package_app.py` 完成部署验证（3162 个文件校验一致）。
- **验证证据**：
  - `cmake --build build --config Release --target quickui dltool` → 编译退出码 0，成功生成 `build/bin/quickui.dll` 与 `build/bin/dltool.exe`。
  - `ctest --test-dir build -C Release -R "tst_dltool_tool|tst_dltool_ui" --output-on-failure` → 2/2（100%）通过。
  - `python tools/package_app.py --install-dir E:\Softwares\dltool --force-clean` → 校验通过（3162 files, package complete: `E:\Softwares\dltool`）。
- **下一步**：启动 `E:\Softwares\dltool\dltool.exe` 验证顶栏 Tab 字体饱满度、指示线跟随与鼠标悬停高亮反白交互。

### 2026-11-08｜拉取最新代码、编译并打包部署至 E:\Softwares\dltool

- **目标**：拉取 `dev` 分支最新代码及子模块，编译 Release 版本并完整打包部署至 `E:\Softwares\dltool`。
- **当前状态**：完成 `git pull --ff-only` 同步到 `049eb71`，更新 `3rdparty/EasyTrain` 与 `3rdparty/QuickUI`；安装锁定版本离线文档依赖（Sphinx 7.4.7、myst-parser 3.0.1、furo、jieba）；修复 `tests/tool/CMakeLists.txt` 中 Qt 6.7+ 生成 RCC 源文件位于 `.qt/rcc` 导致构建 `tst_dltool_tool` 报错的问题；更新 `tools/dependencies.yaml` 本机依赖默认路径（恢复 MKL、OMP、Py312 环境单一真相源）；编译 Release 全量目标；运行 `package_app.py` 成功将 3162 个运行时文件及离线文档完整打包部署至 `E:\Softwares\dltool`。
- **验证证据**：`pytest tests/tools/test_package_docs.py` → 27/27 测试全部通过；`cmake --build build --config Release --parallel 8` → 退出码 0，`dltool.exe` 生成；`ctest --test-dir build -C Release -R "^tst_dltool_tool$" --output-on-failure` → 100% 通过；`python tools/package_app.py --install-dir E:\Softwares\dltool --force-clean` → 校验通过（3162 files, package complete: `E:\Softwares\dltool`）。
- **下一步**：双击运行 `E:\Softwares\dltool\dltool.exe` 验证应用界面启动与各功能模块交互。

### 2026-09-13｜完成全局代码结构分析与交互式架构图交付

- **目标**：交付当前仓库的模块边界、构建依赖、运行链路、持久化模型、测试资产与架构风险分析，并提供可交互架构图。
- **当前状态**：已完成静态代码与 CMake/YAML/文档审计，形成 `docs/分析.md`；更新 `docs/README.md` 导航；交付 `docs/系统架构图.architecture.json` 与 `docs/系统架构图.html`，包含应用主路径、持久化与产物、外部运行时三个视图及源码证据索引；保留 Archify 浏览器校验 sidecar。
- **验证证据**：`node bin/archify.mjs validate architecture docs/系统架构图.architecture.json --repo-root D:/Project/DeepLearningTool --quality showcase --json` → 9/9 检查通过、0 错误、0 警告；`node bin/archify.mjs deliver architecture ... --repo-root D:/Project/DeepLearningTool --quality showcase --json` → HTML 交付成功，artifact SHA-256 为 `18011d0ac90390c15e3358f84530ca2b8a02216bad023ee9edad2bce236f320c`；`node bin/archify.mjs visual-check docs/系统架构图.html --json` → 1440×900、1600×1000、1920×1080、2048×1320 视口及深色/浅色采样均无溢出，可读性与 Viewer chrome 通过；浏览器人工检查上述桌面尺寸，主路径、边界、关系线和结论卡片均完整可见。
- **下一步**：后续源码、CMake 或配置边界发生变化时，以 `docs/分析.md` 和 `docs/系统架构图.architecture.json` 为入口重新核对事实源并重新交付 HTML。

### 2026-09-13｜实现数据集导入标签类别颜色冲突自动规避机制

- **目标**：实现统一的标签类别颜色冲突规避机制，解决跨批次导入（如先导入只含 `good` 的 `train`，再导入包含 `bent_lead` 等缺陷的 `test`）时两批次各自以 0 索引分配首色导致撞色（均为 `#e62e2e` 红色）的问题。
- **当前状态**：在 `DatasetIO` 封装单一颜色分配源 `DatasetIO::allocateUniqueColor(const std::set<QString> &used_colors)`；在 `ImportDatabaseWriter` 初始化时读取已有类别颜色集合，并在入库新类别遇到颜色重叠时递增选取未被占用的黄金分割色；在 `DataImportService::scanImportLabelClasses` 同步加入扫描预览层防碰撞；在 `tests/data/test_LabelClassesModel.cpp` 增加跨批次导入防撞色单元测试；全量数据单元测试及主程序均编译通过。
- **验证证据**：`ctest --test-dir build -C Release -R "^dltool_data_label_classes_model_tests$" --output-on-failure` → 通过（含 `importWriterAvoidsColorCollisionsAcrossImports` 断言）；`ctest --test-dir build -C Release -L "^data$" --output-on-failure` → 9/9 测试 100% 全部通过；`cmake --build build --config Release --target dltool` → 编译生成 `build/bin/dltool.exe` 成功（exit code 0）。
- **下一步**：在实际应用中导入含不同类别的数据集目录，验证各批次新类别颜色自动分配且互不重叠。

### 2026-09-13｜修复数据集导入后类别序号偏离 0 导致黑块及末尾类别不可见问题

- **目标**：解决导入 Folder 格式数据集时新类别 `ordinal_index` 从 1 开始导致前端模型首行产生无名称黑块幽灵类别、末尾类别（如 `misplaced`）超出模型范围不可见的问题。
- **当前状态**：已移除所有过度兜底与自愈补丁，仅针对根因在 `ImportDatabaseWriter` 中修正类别初始最大序号为 `-1`，确保新入库类别始终严格从 0 连续自增；为 `LabelClassesListModel` 补充 `DATA_API` 导出；添加并执行单元测试 `test_LabelClassesModel.cpp`；主程序 `dltool.exe` 编译成功。
- **验证证据**：`ctest --test-dir build -C Release -R "^dltool_data_label_classes_model_tests$" --output-on-failure` → 100% 测试通过（耗时 0.09s）；回归测试 `dltool_data_data_io_tests`、`dltool_database_database_repositories_tests` 均通过；`cmake --build build --config Release --target dltool` → 编译生成成功。
- **下一步**：在新项目或新建数据集中重新导入数据，验证所有类别均从 0 正确建立映射，不再出现无名黑块类别。

### 2026-09-12｜拉取代码并编译

- **目标**：拉取 `dev` 分支最新代码并完成 Release 编译。
- **当前状态**：根仓库已从 `55b930d` 快进到 `f6c4eb9`；已同步 `3rdparty/EasyTrain` 到 `8a21cfe`；Release 应用已生成。未运行测试或真实 GUI 烟测。既有 `3rdparty/sqlpp11` 子模块工作区变更及两个未跟踪启动脚本保持不动。
- **验证证据**：`git -c http.version=HTTP/1.1 pull --ff-only` → 快进更新 272 个文件；`git submodule update --init --recursive` → EasyTrain 检出成功；`cmake -S . -B build -DDLT_BUILD_TESTS=ON && cmake --build build --config Release --parallel 4` → 配置与编译成功；`build/bin/dltool.exe` 存在（927744 bytes）。构建输出含缺少 Vulkan 头文件提示及若干编译警告，未阻断构建。
- **下一步**：如需继续验收，运行相关 CTest 或启动 `build/bin/dltool.exe` 做真实环境烟测。

### 2026-09-11｜同步当前工作树状态
- **目标**：为当前已有项目文件变更建立可恢复的任务账本记录。
- **当前状态**：本轮仅核对技能安装位置，未修改项目代码；工作树已有 `3rdparty/sqlpp11` 子模块工作区变更，以及未跟踪的 `run_agy.ps1` 和 `run_antigravity.ps1`，其来源和完成状态尚未确认。
- **验证证据**：执行 `git -c safe.directory='D:/Project/DeepLearningTool' status --short`，结果为 `m 3rdparty/sqlpp11`、`?? run_agy.ps1`、`?? run_antigravity.ps1`。
- **下一步**：继续项目开发前，先确认上述变更是否属于当前工作；若属于当前工作，再补充其目标、验证结果和后续动作。
