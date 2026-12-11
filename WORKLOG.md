# WORKLOG

## ⏳ 待你裁决

<!-- 仅记录必须由用户决定的阻塞事项；无则留空。 -->

- 2026-12-03｜AOCI 工具目录排除：规则已写好，是否批准当前仓库范围预览（包括已有的已删除路径）由你决定。审批通过后才能从旧基线清掉观察指纹，见下方同日日志。

## 示例条目（固定示例，请勿修改）

<!--
### YYYY-MM-DD｜示例
- **目标**：说明本轮要交付的结果。
- **当前状态**：说明已完成与未完成事项。
- **验证证据**：记录执行过的关键命令及关键结果。
- **下一步**：说明后续继续时应直接执行的动作。
-->

## 真实日志（最新在前）

### 2026-12-11｜AOCI 工作区差异已提交

- **目标**：提交工作区剩余的 AOCI 索引及对应基线。
- **当前状态**：`dev` 的 `db5164e` 已包含本机启动脚本的索引项及基线指纹；脚本文件本身未提交。
- **验证证据**：`git show --name-only db5164e` 列出 `aoci.code.txt` 和 `.aoci/baseline.json`；提交后 `git status --short` 只列出未跟踪的 `启动mcp.bat`。
- **下一步**：AOCI 无待提交改动；如需发布，再推送 `dev`。

### 2026-12-11｜手册与 AOCI 提交核验

- **目标**：确认原生 Mask、离线手册和仓库索引均可从 Git 取得，开发方案不随提交分发。
- **当前状态**：`dev` 已提交 Mask 实现（`96559a4`）、手册首页与样式（`b3bc21c`）、AOCI 索引和基线（`46c93b7`），尚未推送。
- **验证证据**：`git log -2 --name-only` 确认手册文件与两份 AOCI 资产已入库；AOCI 对提交快照返回 `aligned=true`、零异常。`git diff` 确认本地额外索引项仅对应未跟踪的 `启动mcp.bat`。
- **下一步**：若需发布，推送 `dev`；本机启动脚本不随之分发。

### 2026-12-11｜离线用户手册与仓库索引

- **目标**：交付离线手册首页、主题样式和 AOCI 正式资产；开发方案不随仓库分发。
- **当前状态**：[文档目录](docs/README.md)与[实图验收说明](docs/TESTING.md#mask-实图验收)均指向已入库的[标注操作手册](docs/manual/guide_annotation.md)。
- **验证证据**：`python -B tools/build_docs.py --output build/bin/doc` 构建成功，生成手册的链接和本地资源完整性检查通过。
- **下一步**：从 `build/bin/doc/index.html` 的“数据标注与质量检查”入口复查手册。

### 2026-12-11｜Mask 顶栏直达与实图验收

- **目标**：补齐 Mask 标注顶栏的直接操作入口，以真实缺陷图验证画布交互、精修及检查页。
- **当前状态**：形态顶栏和右键菜单共用[选区操作](src/data/qml/label/LabelShapeActions.qml)，五个像素工具可直接点击。已修复首次显示小图不居中、图像边界窄背景无种子，以及粗细相连裂纹的前景核受粗端影响。离线操作说明见[标注手册](docs/manual/guide_annotation.md)。
- **验证证据**：Release `dltool` 构建、启动烟测、离线手册完整性和 14/14 个定向 CTest 通过。用 `DLT_MASK_TEST_IMAGE` 指定 3404×3292 实拍划痕运行 Windows 原生窗口测试，8/8 通过：含真实指针连续涂擦、撤销重做、Alt 滚轮、种子、右键新增、Enter 更新与切图。检查页横竖缩略图都命中 428/428 个真值像素，无多涂。四张磁瓦裂纹以 2 px 带宽精修后 IoU 均高于粗标；默认 8 px 在一张弱边界样本上由 0.589 降至 0.477。4K 局部精修和笔刷耗时中位数分别为 5.33 ms、0.15 ms。
- **下一步**：`build/mask-acceptance/` 下的 `segmentation/segmentation.dlpro` 和 `anomaly/anomaly.dlpro` 可直接复查；两项目均经 `dltool.exe --project … --capture-screenshots …` 打开并加载 4/3 个标注，同目录保存原应用标注页与检查页截图。人工对操作手感和业务边界的认可仍需实际标注人员判断；自动化复跑入口见[测试文档](docs/TESTING.md#mask-实图验收)。

### 2026-12-11｜分割与异常检测的原生 Mask 标注

- **目标**：交付像素编辑、双形态持久化和导入、推理、训练数据链路。
- **当前状态**：MRLE 与既有 Polygon 共用原项目表；画布支持刷写、填孔、三种贴边、撤销、编辑与离开草稿确认。形态转换、同图同类合并、按连通域拆分复用 [原子操作](src/data/LabelShapeOperations.cpp)。Mask PNG 与 COCO RLE 支持逐像素往返；LabelMe 与 YOLO 的轮廓格式有精度损失。入口见 [标注手册](docs/manual/guide_annotation.md)。
- **验证证据**：Release 构建 `dltool`；`ctest --test-dir build -C Release -R "^(dltool_common_(geometry|mask_rle|watershed_refiner)|dltool_data_(data_geometry_formats|mask_edit_session|mask_canvas_ui_flow|label_class_ui_flow|data_ioexport|label_me_io)|dltool_database_database_repositories|dltool_model_(dataset|evaluation)|dltool_feature_lifecycle)_tests$|^tst_dltool_tool$" --output-on-failure` → 14/14。Windows 原生窗口画布 5/5（含分割与异常画布、切图保留/丢弃、双击和重开 SQLite）；`smartAnnotationRealModelInferenceVerification` 在 TensorRT 运行真实 EdgeSAM 成功。4096×3072 局部精修与笔刷中位数分别为 4.85 ms、0.13 ms。`build/bin/dltool.exe --smoke-test`、`tools/build_docs.py --output build/bin/doc` 和 `git diff --check` 均通过。
- **下一步**：启动 `build/bin/dltool.exe`，在实际业务样本上用手册中的 F4 工具复核贴边手感；未逐项执行人工目视验收。

### 2026-12-08｜统一离线帮助文档 1K/2K 全宽贴边布局、首页 4 张门户卡片与链接防变紫样式

- **目标**：与 `InferRT` / `VisionRT` 对齐升级 `DeepLearningTool` 离线用户手册布局，补齐首页 4 张快捷门户卡片并隐藏正文冗长目录树，完善 1K/2K 桌面端三栏排布并消除宽屏外留白与链接访问后变紫问题，重新部署至 `build/bin/doc` 与 `F:\tmp\DeepLearningTool\doc`。
- **当前状态**：已完成 [conf.py](docs/manual/conf.py)（增补 `--color-brand-visited`、暗色 `#26A69A`、note/tip 色彩与 `myst_enable_extensions`）、新增 [custom.css](docs/manual/_static/custom.css)（全宽贴边三栏响应式布局、`.sidebar-brand-text` `word-break: keep-all` 修复 `DeepLearningTool 帮助文档` 断词、`@media (min-width: 140em)` 2K 三栏 `19.5rem`/`17.5rem` 与字号微调、SVG `86rem` / PNG `92rem` 最大宽度对齐、`text-wrap: pretty`、`2×2` 门户卡片、三阶字号与已访问链接锁定）及 [index.md](docs/manual/index.md)（加入 4 张门户卡片、收紧卡片 1 与卡片 3 描述文案消除孤立尾字 `理。`/`重。`，并为 `{toctree}` 添加 `:hidden:`）；已重新构建部署至 `build/bin/doc` 与 `F:\tmp\DeepLearningTool\doc`（待在其自身 AOCI 独立会话中运行 `aoci_maintain`）。
- **验证证据**：
  - `D:\Software\anaconda3\python.exe -B tools/build_docs.py --output build/bin/doc` 与 `--output F:/tmp/DeepLearningTool/doc`、`--check-only F:/tmp/DeepLearningTool/doc` → 均 exit 0（Sphinx `-W --keep-going` 零警告，1K/2K 微调重编译后运行）。
  - `D:\Software\anaconda3\envs\py312\python.exe -m pytest tests/tools/test_package_docs.py -v` → `27 passed`（1K/2K CSS/卡片微调前运行）。
  - `D:\Software\anaconda3\envs\py312\python.exe audit_all.py` → `BOM: [] CRLF: [] U+00B7: [] CSS: []`，且 `index.html` 校验 `light_visited: True dark_visited: True has_yahei_override: False has_custom_css: True`。
  - Headless Edge 1K/2K 桌面截图（`dlt_1k_light` `1920×1080`、`dlt_2k_light` 与 `dlt_2k_dark` `2560×1440`）目视确认品牌标题断行正常、卡片无孤字、侧栏全宽贴边与 SVG 显示正常。
- **下一步**：直接打开 `F:\tmp\DeepLearningTool\doc\index.html`（或经 `dltool.exe` 帮助菜单）查看；在 `DeepLearningTool` 独立会话中执行一次 `aoci_maintain` 对齐索引。

### 2026-12-08｜修复检查页类别筛选编辑删除、类别选择器刷新及适配 InferRT 新接口并重新部署

- **目标**：修复【检查】页【类别筛选】修改/删除无响应、`LabelClassSelector` 改名/改色滞留旧值、顶部“按标签类别”筛选项未同步及当前图不含该类别时的表格全量冗余重刷；同步将 `src/feature/` 与设置 schema 适配至新版 `F:/tmp/InferRT` 接口并重新编译部署至 `F:\tmp\DeepLearningTool`。
- **当前状态**：已完成 `dltool_data` 与 `dltool_feature` 代码适配与清理（提取 [LabelClassCrudHost.qml](src/data/qml/label/LabelClassCrudHost.qml) 统一承载类别增改删弹窗并在 [LabelClassesViewBase.qml](src/data/qml/label/LabelClassesViewBase.qml)、[AnomalyLabelClassesView.qml](src/data/qml/label/AnomalyLabelClassesView.qml) 与 [ClassFilterView.qml](src/data/qml/review/ClassFilterView.qml) 复用；补齐 [LabelClassSelector.qml](src/data/qml/label/LabelClassSelector.qml) 与 [DataManager.cpp](src/data/DataManager.cpp) 监听；优化 [Labels.cpp](src/data/Labels.cpp) `ImageLabelsTableModel::labelClassUpdated` 仅命中匹配行时发射 `dataChanged`；移除 [RoiSearchSettings.json](config/settings/RoiSearchSettings.json)、[RoiClusterSettings.json](config/settings/RoiClusterSettings.json)、[SearchControllerUtils.h](src/feature/SearchControllerUtils.h)、[SearchControllerUtils.cpp](src/feature/SearchControllerUtils.cpp)、[RoiSearchController.cpp](src/feature/RoiSearchController.cpp)、[RoiClusterController.cpp](src/feature/RoiClusterController.cpp) 及 [test_FeatureLifecycle.cpp](tests/feature/test_FeatureLifecycle.cpp) 中已废弃的 `RoiFeatureMode` / `mode` 字段；新增 [test_LabelClassUiFlow.cpp](tests/data/test_LabelClassUiFlow.cpp)），并已完成 Release 打包与 `F:\tmp\DeepLearningTool` 部署（保留原有 `db` 与 `logs`，清理暂存备份/探针目录）。注：基于 `48` 标注样本复现的真实弹窗改名 + D3D11 渲染仅耗时 `sync_ms=4` / `total_with_render_ms=105`（`14` 帧），先前实机遇到的 `27s` `(未响应)` 在脱机复现中未触发。
- **验证证据**：`cmake --build build --config Release --target dltool dltool_feature_lifecycle_tests dltool_region_search_tests dltool_settings_save_behavior_tests tst_dltool_tool dltool_data_label_class_ui_flow_tests --parallel 8` 编译成功；`ctest --test-dir build -C Release -R "^(dltool_feature_lifecycle_tests|dltool_region_search_tests|dltool_settings_save_behavior_tests|tst_dltool_tool|dltool_data_label_class_ui_flow_tests)$" --output-on-failure -V` 5/5 通过；`QT_QPA_PLATFORM=windows` 运行 `build/tests/dltool_data_label_class_ui_flow_tests.exe` 6/6 通过（`sync_ms=4, total_with_render_ms=105, frames=14, table_dataChanged=0`）；`python tools/package_app.py --dependencies build/deploy-sm89-dependencies.json --install-dir build/deploy-rtx4060-stage --force-clean` 校验 `2,193` 个文件（`state=complete`）；`build/deploy-sm89-probe.py` 在暂存包与最终目录 `F:\tmp\DeepLearningTool` 均通过 `dltool.exe --smoke-test`（退出码 `0x0`）及 RTX 4060 `trtexec` 推理验证（`&&&& PASSED`，最终目录 `Throughput: 14866.8 qps`）。
- **下一步**：直接启动 `F:\tmp\DeepLearningTool\dltool.exe` 验证【检查】页类别编辑/删除及【标注】/【检查】界面类别改名同步效果；若实机仍偶发改名 `(未响应)`，复现时抓取主线程调用栈定位阻塞点。

### 2026-12-07｜切换 InferRT 依赖至 F:\tmp\InferRT、清理旧产物并重新部署

- **目标**：将工程 CMake/打包共享依赖清单中的 InferRT 默认根路径改为 `F:\tmp\InferRT`，清理无用旧备份与临时构建产物，并重新编译部署到 `F:\tmp\DeepLearningTool`。
- **当前状态**：已更新 [dependencies.json](tools/dependencies.json) 中 `inferrt.default` 为 `F:/tmp/InferRT` 并重新配置 `build/` 缓存（`INFERRT_ROOT=F:/tmp/InferRT`、`ORIGIN=project-default`）；已删除 `install/DeepLearningTool-0.0.2`（`8.35 GB`）、`build/deploy-sm89-previous-install` 及历史临时日志/测试目录；已基于新 InferRT 编译 Release 并完成 `F:\tmp\DeepLearningTool` 重新部署（保留原有 `db` 与 `logs`）。
- **验证证据**：`pytest tests/tools/test_dependency_defaults.py -k "hardcoded or expected_defaults or default_reader or precedence or resolve_dependency_root" -v` → 6/6 通过；`cmake --build build --config Release --target dltool --parallel 8` 编译成功；`python tools/package_app.py --dependencies build/deploy-sm89-dependencies.json --install-dir build/deploy-rtx4060-stage --force-clean` 校验 `2,193` 个文件（`state=complete`）；`build/deploy-sm89-probe.py` 在暂存包与最终目录 `F:\tmp\DeepLearningTool` 上均通过 `dltool.exe --smoke-test`（退出码 `0x0`）与 RTX 4060 `trtexec` 推理验证（`&&&& PASSED`，最终目录 `Throughput: 15284.2 qps`），已核对 `F:\tmp\DeepLearningTool\inferrt_*.dll` 与 `F:\tmp\InferRT\bin` 一致。
- **下一步**：直接启动 `F:\tmp\DeepLearningTool\dltool.exe` 使用或进行桌面端功能验证。

### 2026-12-07｜拉取最新子模块、Release 构建并部署至 F:\tmp\DeepLearningTool

- **目标**：拉取最新代码与子模块，构建 Release 版本并部署到 `F:\tmp\DeepLearningTool`。
- **当前状态**：`dev` 分支已处于最新 `528c989`（与 `origin/dev` 同步），子模块 `3rdparty/QuickUI`（`9f2861d`）与 `3rdparty/spdlog`（`a0bb8a3`）已更新至主仓库记录提交；Release 版 `dltool` 及依赖模块已构建并按 RTX 4060（SM 8.9）运行库清单打包部署至 `F:\tmp\DeepLearningTool`（保留原 `db` 与 `logs`，旧部署备份于 `build/deploy-sm89-previous-install/`）。
- **验证证据**：`git pull --ff-only` 与 `git submodule update --init --recursive` 同步完成；`cmake --build build --config Release --target dltool --parallel 8` 编译成功；`python build/deploy-sm89-manifest.py` 与 `python tools/package_app.py --dependencies build/deploy-sm89-dependencies.json --install-dir build/deploy-rtx4060-stage --force-clean` 完整校验 2,193 个文件（`state=complete`）；`build/deploy-sm89-probe.py` 在暂存包与最终目录 `F:\tmp\DeepLearningTool` 上均通过 `dltool.exe --smoke-test`（退出码 `0x0`）及 RTX 4060 `trtexec` 引擎构建/推理验证（`&&&& PASSED`，最终目录 `Throughput: 14881.7 qps`）。
- **下一步**：直接启动 `F:\tmp\DeepLearningTool\dltool.exe` 使用或进行桌面交互验收。

### 2026-12-04｜检查页所选标注信息 Tag 下拉框与筛选同步更新

- **目标**：将【检查】页【所选标注信息】的标注 Tag 展示改为与类别一致的下拉选择框（覆盖设置所选标注 Tag、无可用 Tag 时禁用、多选不同 Tag 时显示“不同Tag”），并修复顶部筛选栏筛选后所选标注信息（选区留存、选中数量/总数等）未同步刷新的问题。
- **当前状态**：已完成数据库原子替换接口（`TagRepository::replaceLabelsTag`、`ProjectDataBase::replaceLabelsTag`）、数据层接口与摘要同步（`ImageTagsListModel::replaceLabelsTag`、`DataManager::replaceLabelsTag`、`SelectionSupport::restoreIds` 原子重选、`SelectedLabelsInfoModel` 补齐 `layoutChanged` 及 Tag/类别/数据集变更监听）、QML 组件与布局（[LabelTagSelector.qml](src/data/qml/component/LabelTagSelector.qml)、[SelectedLabelsInfoPanel.qml](src/data/qml/review/SelectedLabelsInfoPanel.qml)、[ReviewPage.qml](src/data/qml/ReviewPage.qml)）及单测扩展（[test_GlobalFilterTags.cpp](tests/data/test_GlobalFilterTags.cpp)）。尚未在交互式桌面界面中手动点测【检查】页面；当前 CMake 构建缓存使用 `-DINFERRT_ROOT=F:/Projects/InferRT/InferRT-0.4.0`（因本机旧 `InferRT-0.0.3` 目录已不存在）。
- **验证证据**：`cmake --build build --config Release --target dltool dltool_data_global_filter_tags_tests dltool_database_database_repositories_tests tst_dltool_tool --parallel 4` 构建成功；`ctest --test-dir build -C Release -R "^(dltool_data_global_filter_tags_tests|dltool_database_database_repositories_tests|tst_dltool_tool)$" --output-on-failure` 3/3 全部通过（其中 `dltool_data_global_filter_tags_tests` 8 passed, 0 failed）；`.\build\bin\dltool.exe --smoke-test` 退出码 0。
- **下一步**：启动 `build/bin/dltool.exe` 打开包含标注的项目，在【检查】页面手动验证无 Tag 禁用、覆盖设置 Tag、多选不同 Tag 显示及顶部筛选栏联动更新。

### 2026-12-03｜面向 RTX 4060 的 Release 构建与部署

- **目标**：部署到 `F:\tmp\DeepLearningTool`，只携带本机 GPU、已编译 InferRT 后端及应用实际需要的运行库。
- **当前状态**：Release 已部署，原设置数据库和日志已保留；旧部署备份在 `build/deploy-sm89-previous-install/`。专用包 3.99 GiB，原包 8.35 GiB。构建资源只带 SM89；保留 TensorRT 主库、ONNX 解析器和插件，未携带其他 SM、通用 PTX、ONNX Runtime 或 OpenVINO。
- **验证证据**：`cmake --build build --config Release --target dltool --parallel 4` 构建成功；`tools/package_app.py --dependencies build/deploy-sm89-dependencies.json` 完整校验 2,193 个文件。最终目录的 `dltool.exe --smoke-test` 正常退出，20 份 JSON 与源码逐字节一致。`trtexec --onnx=… --saveEngine=…` 在 RTX 4060（8.9）构建卷积引擎成功，最终目录运行库的 `--loadEngine=… --iterations=10` 推理通过。
- **下一步**：从 `F:\tmp\DeepLearningTool\dltool.exe` 启动。重建同机专用清单可用 `build/deploy-sm89-manifest.py`；不同 GPU 或 InferRT 后端需要重新选库并验证。

### 2026-12-03｜将本地工具目录与发布副本排除出 AOCI

- **目标**：不再索引开发工具的私有配置、缓存和生成的发布副本，清除旧 OpenCode 锁文件的观察指纹。
- **当前状态**：[范围配置](.aoci/config.json) 已添加目录排除规则；pytest 缓存已有内置排除。预览已完成，旧基线等待 AOCI 真人授权；软件发布目录 `install/DeepLearningTool-0.0.2/` 不受影响。
- **验证证据**：`aoci scope explain` 确认旧锁文件原命中 `starter-vendored-npm-lock`，新策略既不索引也不记录指纹。`scope activate --reviewed-by codex --json` 返回 `managed_scope_human_approval_required`、`formal_writes_started=false`；预览列出 27 个原索引范围路径退出，其中有两个 Codex 钩子及既有删除路径。
- **下一步**：按最终 `scope activate` 返回的预览运行 `scope approve`、`scope apply`，再核验活动策略与基线指纹；无需恢复锁文件。

### 2026-12-03｜内部配置迁移到 JSON，发布包收录 InferRT 区域检索预设

- **目标**：以 JSON 作为设置、模型、区域索引范围及工具依赖的唯一配置格式，把两个 InferRT 预设随应用发布。
- **当前状态**：移除内部 YAML 读取和 yaml-cpp；保留 Ultralytics 数据集文件和 SAM2 上游路径。Release 包位于 `install/DeepLearningTool-0.0.2/`，包含 `config/profiles/` 与完整运行库。只有旧 `index_scope.yaml` 的项目首次使用区域检索时需要重建索引。
- **验证证据**：`cmake --build build --config Release` 构建应用及受影响测试；9 项相关 CTest 全部通过。18 份配置对照基线核验，重新运行 `dltool_settings_keygen` 生成的头文件 SHA-256 保持 `bd375945…02d077e6`。`tools/package_app.py` 完整校验 2,237 个文件（`state=complete`）；20 份安装配置与源码逐字节一致。`shippedProfilesParseWithInferRT` 从包内解析两个预设通过，pytest 的独立 CMake 消费项目、构建目录及隔离安装包两项桌面烟测均通过。
- **下一步**：可直接分发上述目录；旧区域索引首次使用时重建。AOCI 返回 `review_observed_evidence`：按 `aoci scope status --json` 复核当次报告的 25 项变动，其中 `.opencode/package-lock.json` 被列为已删除。工具未要求恢复旧文件；复核完变动对项目的影响后，按 Guide 确认，再更新索引。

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
