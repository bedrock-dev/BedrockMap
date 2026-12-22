# 世界访问与应用入口的架构评审

**状态　01–09 已实施，后续议题单列。** 本文根据当前工作区的 GUI、CLI 和数据管理代码评审。已实现的行为见 [架构与会话生命周期](BedrockMap.md) 和 [地形数据流](qmlWorldRendering.md)。

## 目标与范围

**保留 Controller 作为 QML 的 C++ 接口层。世界数据操作应能在没有 Controller、窗口和地图视图的情况下完成。** 近期先明确 Core 内部的数据与地形边界，按 [修改清单](../TODO.md) 逐项验收。暂缓 CLI 整理、地图导出优化和 MCP 实现。

```text
QML → Controller ─────┐
CLI → 命令处理 ───────┼→ Core 世界访问与业务服务 → bedrock-level
未来 MCP → 工具处理 ──┘
```

图中表示业务调用方向。Controller 和界面模型编入 BedrockMapWorkspace，数据与 CPU 准备代码编入 BedrockMapCore。

| 职责 | 归属 |
| --- | --- |
| Qt 属性、信号绑定、选区快照、操作确认、进度展示 | Controller 与 QML。保留现有 Controller 分工和对外接口 |
| 标签页生命周期、编辑器草稿、保存与关闭交互 | WorldSession 协调各 Controller |
| 世界读写、索引、暂存、操作合法性和结果 | AsyncLevelLoader 协调已有存储和 Service。可继续使用 Qt 类型、信号和线程设施 |
| 地形任务、缓存、阴影影响范围和重绘 | 地形模块消费数据变化，独立决定刷新范围 |
| 参数、退出码、终端日志或协议消息 | 各应用入口自行转换。Core 不依赖 CLI11、MCP、Qt Quick 或具体 Controller |

不增加统一命令层或第二套 GUI 接口。将来独立 MCP 进程可以自行持有世界。若集成到 GUI，需要通过会话所有者协调操作，复用已打开的加载器，遵守保存和关闭限制。相机、选区等界面操作仍走 Controller。独立进程看不到 GUI 尚未保存的内存变更。

### 用删除区块检验边界

Controller 把当前选区转换为维度和区块坐标，收集用户确认。Core 校验世界状态，执行删除，更新暂存与索引，返回成功数、失败数和受影响区域。地形模块根据结果刷新。调用者决定何时提交，删除成功只表示变更已暂存。未来其他入口应能跳过界面步骤，得到相同的数据结果。

## 从代码看现有边界

| 入口 | 实际调用链 | 应保留的差异 |
| --- | --- | --- |
| GUI 地图 | [WorldSession::open](../src/controller/worldsession.cpp) 创建加载器，在后台打开数据库，成功后将加载器交给编辑和地图控制器 | 工作区可以先进入世界，再显示索引进度。索引失败时提示用户，仍允许可用的操作 |
| CLI 导出 | [runExport](../src/cli/main.cpp) 在工作线程创建加载器，按任务选择索引策略，通过局部事件循环等待索引，再调用 [MapExporter](../src/export/mapexporter.cpp) | 一次执行一个任务。当前 XYZ 或全维度任务等待索引，矩形 PNG 跳过索引。要求索引时失败即退出 |
| 数据管理 | [DataManagerSession](../src/controller/datamanagersession.cpp) 直接打开底层世界并构建 `DataKeyIndex` | 处理原始键，无需地形加载器、区块概览和地图控制器 |

三条路径都使用 [world_database::open](../src/loader/worlddatabase.cpp) 处理平台文件环境、数据库访问和错误分类。这个层次已经复用。数据管理使用不同的索引，强制走地图加载器会增加无关依赖。[WorldScanService](../src/loader/worldscanservice.cpp) 的职责是发现存档及其元数据，也不属于单个已打开的世界。

[CMake 构建关系](../CMakeLists.txt) 已允许 GUI 和 CLI 共用 `BedrockMapRender`，后者依赖 `BedrockMapCore`。GUI 额外链接 BedrockMapWorkspace。离屏渲染仍使用 Qt Gui 和 QRhi。

## 评审发现与取舍

### P0 · 区分数据变化与地形刷新

已完成 01 和 02。[ChunkEditService::markChanged](../src/loader/chunkeditservice.cpp) 返回实际修改涉及的区域。[AsyncLevelLoader::publishEdit](../src/loader/asynclevelloader.cpp) 按维度汇总，交给 [InteractiveTerrain](../src/render/interactiveterrain.cpp) 计算重绘范围并清理失效缓存。所有维度处理完毕后，`chunksChanged` 发布数据范围，`terrainInvalidated` 发布地形范围。阴影邻区仅进入地形范围。区块烘焙与斜视绘制直接使用 [MapLayer](../src/include/render/mapcontent.h)。

04 已将区域调度器、缓存、计时和烘焙结果处理移入 InteractiveTerrain。加载器保留供地图使用的查询和通知接口，按需创建地形对象。具体规则见[地形刷新约束](qmlWorldRendering.md)。

### P0 · 世界对象寿命与打开协议

[AsyncLevelLoader](../src/include/loader/asynclevelloader.h) 持有不可变的设置副本，内部缓存引用该副本。索引与概览开关在打开前确定。数据库是否可用由 `isOpen()` 表达，`chunkIndexState()` 单独返回 Disabled、Loading、Ready、Failed 或 Stopped。索引加载失败时，已打开的世界仍可直接读取区块。

加载器串行执行打开和关闭，按打开批次过滤旧索引和编辑回调。工作线程关闭数据库无需等待所属线程处理事件。调度器和地形缓存的清理由所属线程完成。创建过交互式地形的世界在后台关闭后若要立即重用同一个加载器，应在所属线程上完成清理，或等待其处理清理事件再从后台打开。

应用入口继续决定索引策略和等待方式。GUI 保留异步 watcher，CLI 的等待和终端输出留在 CLI。后续按需评估是否合并两个入口的打开参数与数据库调用。

| 数据库状态 | 索引状态 | 调用规则 |
| --- | --- | --- |
| 打开中或失败 | 不可用 | 不发布可操作的加载器。失败后允许释放或重试 |
| 已打开 | 关闭或加载中 | 允许直接读区块。未知区块不能视为空白，不能宣称已知全维度范围 |
| 已打开 | 就绪 | 可查询包围盒和存在性。维度没有已索引区块与索引失败是两种结果 |
| 已打开 | 失败 | 保留原因。GUI 降级并提示，依赖索引的 CLI 任务失败退出 |
| 关闭中 | 任意 | 拒绝新工作，等待已启动的操作结束，忽略迟到的界面更新 |

[ChunkCoordsService](../src/loader/chunkcoordsservice.cpp) 可能在打开结果送达前完成索引。先连接进度和终态信号，再发起打开。等待方应同时检查就绪、失败和取消，避免遗漏终态。保留现有 [ChunkPresence](../src/include/loader/asynclevelloader.h) 的三态语义。

**暂缓拆分 WorldSession。** 它继承 `WorkspaceSession`，协调标签页、地图控制器、体素预览、全局数据和保存。把这些放入通用世界对象会迫使 CLI 构造不使用的对象。仅当多个入口都需要长期持有可编辑世界、复用操作仲裁和关闭流程时，再评估提取拥有设置与加载器的独立对象。

### P0 · 关闭顺序与任务寿命

[WorldSession::prepareClose](../src/controller/worldsession.cpp) 同时等待打开、保存、地图操作、地形任务、全局数据与编辑器任务。[AsyncLevelLoader::waitForBackgroundTasks](../src/loader/asynclevelloader.cpp) 只覆盖索引与区域调度。用后者代替完整关闭流程会漏等任务。

保留 [SessionController](../src/controller/sessioncontroller.cpp) 对关闭中路径的保护。直接关闭和应用退出必须能在无事件循环时完成。CLI 中的工作线程应在加载器销毁前结束导出，瓦片写入结束后才能发布目录。未来只在多个调用方出现相同需求时统一取消、进度与结果传递，继续允许不同工作使用各自的执行线程。

### P1 · 收紧世界访问范围

[ChunkStorage](../src/loader/chunkstorage.cpp) 已实现暂存优先读取。[ChunkCoordsIndex](../src/loader/chunkcoords.cpp) 在索引重建期间排队并回放更新。提取服务时保留这两条规则，禁止新增绕过暂存的查询路径。

05 已将维度和 level.dat 查询迁移到 `customDimensions()` 和 `levelDatSnapshot()`。Controller 不再直接调用 `level()`。区块迁移和结构导入仍需要世界分配实体 ID，见[底层访问约束](BedrockMap.md#底层访问约束)。

06 已将全局记录扫描、玩家和地图等记录的键规则、重复键检查及写入计划提取到 [GlobalDataService](../src/include/loader/globaldataservice.h)。Controller 负责异步调度、界面树模型、草稿和保存后的版本确认。

### P1 · 保留编辑与保存边界，按需提取并发规则

当前编辑链路已具备复用价值。[ChunkEditService](../src/loader/chunkeditservice.cpp) 处理区块变更，[AsyncLevelLoader::publishEdit](../src/loader/asynclevelloader.cpp) 统一执行缓存失效和通知。新入口应走加载器公开的编辑方法，避免直接调用存储层而漏掉索引更新或刷新。

- **未应用的编辑**由区块编辑器和全局数据控制器持有，加载器的 `isDirty()` 不能代表完整 GUI 脏状态。
- **已暂存的变更**属于当前加载器。读取时复用 `readChunk()` 和 `getRawChunk()`。同一 GUI 会话内的操作应使用已有加载器，另开进程无法读取这些内存变更。
- **持久化**由 `WorldSession::requestSave()` 收集快照，再调用 `commitEdits()`。数据库批量写入与 level.dat 写入没有跨文件事务保证。失败处理不得假定所有写入已回滚。

07 在每个 ChunkEditService 内串行执行区块编辑与提交。概览扫描前开始记录修改。批量失败包含逐区块原因，提交分别报告数据库和文件状态。跨多次调用的操作仍由入口协调，GUI 继续使用 `saveBlockReason()` 与 `refreshCapabilities()`。新入口需遵守[编辑与提交规则](BedrockMap.md#编辑与提交规则)。

## 后台任务和构建边界验收

08 的[任务清单](BedrockMap.md#后台任务与关闭顺序)列出每类工作如何停止、何处等待。数据管理会话统一了直接和异步关闭的等待逻辑。世界列表只保留最后一次排队的扫描请求。保留线程池、停止标志和 Qt future 各自的用途。

09 检查了 loader、io、render 和 GPU 代码。世界访问不需要 Controller 或视图模型。模型目录中只有 ChunkArea 与 VoxelSelection 几何代码仍由 Core 编译。着色器直接使用 MapLayer。加载器显式接收设置，世界列表扫描仍在请求时从已保存设置复制路径。base 下的配置、翻译、字体、资源和剪贴板仍含应用级依赖，数据读写无需初始化这些界面服务。

关闭 GUI 目标后，以临时世界执行读取、删除、提交、重开、恢复、再次提交和读取。拆分前，静态链接结果仍含 AppController、WorldSession 和 MapController 的构造函数。拆分后，同一流程只链接 Core 和临时世界辅助库即可执行。Windows 下检查可执行文件和 CLI，均未发现上述构造符号或 Qt Quick、QML 动态库依赖。保留 Qt Gui 和 Qt Network 依赖。

## 实施与验证

[TODO.md](../TODO.md) 是修改顺序和验收条件的唯一清单。优先验证同一组数据操作在启用和停用地形功能时的结果一致，包括索引扫描中编辑、跨维度修改、部分成功、保存失败和关闭中任务返回。现有 `tst_worldsession`、`tst_worldfiles`、`tst_mapstate` 可覆盖部分回归场景。记录未覆盖项，编译通过不能替代行为验证。

先前评审发现的 CLI 入口职责集中、GUI 与导出器重复调用 `MapExportJob::prepare()` 仍保留为后续议题。两者不阻塞 Core 边界调整。
