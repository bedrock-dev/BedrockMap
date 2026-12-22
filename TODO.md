# BedrockMap 架构与维护待办

保留 Qt Quick、BedrockMapCore 和独立的 bedrock-level。优先统一业务规则和数据流，减少调用方必须知道的内部细节。每项独立提交，按条目中的验收条件核对后勾选。

## 本轮 · Core 职责与依赖

依据[架构评审](docs/architecture-review.md)，保留 Controller 作为 QML 接口层。按以下顺序推进，暂缓 CLI、MCP 和地图导出。勾选代表修改和验收均已完成。

### P0 · 优先处理数据与渲染边界

- [x] **01 分开数据变更范围与地形失效范围**。同一次编辑在不同投影下返回相同的数据范围。斜视阴影仍刷新负 Z 邻区，其他维度不受影响。无变更时不刷新。
- [x] **02 移除地形代码对 MapViewState 的依赖**。区块烘焙与斜视绘制改用共享 MapLayer，三种图层的值和显示行为保持一致。可与 01 独立实施。

01、02 已通过 PC 构建和五组现有测试。阴影邻区的失效范围和图层映射已核对源码，尚未进行画面验证。

- [x] **03 明确世界配置、索引与关闭的生命周期**。设置快照覆盖加载器的整个寿命。区分数据库已打开与索引已就绪。索引失败、打开中关闭和无事件循环退出都能结束，关闭后不发布迟到结果。

03 已通过 PC 构建和七组现有测试，包括保存失败后的重开重试。索引中断、打开与关闭竞争和无事件循环退出仅核对了代码路径。

- [x] **04 分离交互式地形调度与缓存**。InteractiveTerrain 按需创建，负责调度、区域缓存和编辑失效。纯数据读写无需地图视图。

### P1 · 让数据业务可以独立调用

- [x] **05 收紧 level() 直接访问**。维度和 level.dat 使用独立快照，Controller 不再借用数据库。区块存在性查询优先检查暂存记录。底层写操作的寿命要求见[架构文档](docs/BedrockMap.md)。
- [x] **06 梳理全局数据读取和编辑职责**。[全局数据服务](src/include/loader/globaldataservice.h) 提供读取、键规则和 NBT 写入计划校验。界面模型、草稿和交互确认留在原有 Controller。
- [x] **07 明确编辑、索引与提交的一致性**。概览扫描派发前开始记录编辑，批量失败返回区块坐标和原因。提交按存储分别报告写入状态。见[编辑与提交规则](docs/BedrockMap.md#编辑与提交规则)。

### P2 · 按实际依赖收尾

- [x] **08 复查后台任务与取消职责**。统一数据管理会话的关闭等待，按批次过滤旧进度，保留最新扫描请求。见[任务清单](docs/BedrockMap.md#后台任务与关闭顺序)。
- [x] **09 验证 Core 构建边界**。Controller 和界面模型拆入 BedrockMapWorkspace。已用 QCoreApplication 在临时世界完成读写、提交与重开，见[构建边界验收](docs/architecture-review.md#后台任务和构建边界验收)。

## 历史已完成事项

### P0 · 编辑与保存的一致性

- [x] **统一世界编辑和保存条件**

  在 [WorldSession](src/controller/worldsession.cpp) 集中计算地图能否编辑、世界能否保存及拒绝原因。标题栏、快捷键和实际提交复用同一规则。保存、地图操作、体素导入预览等限制仍有效时不能误解锁。区块有未应用的修改时允许全局保存，确认后先应用再写入。
- [x] **让批量编辑结果表达部分成功**

  在 [ChunkEditService](src/loader/chunkeditservice.cpp) 合并重复的暂存、索引和概览更新逻辑。让结果携带实际修改范围、成功数和失败数，避免在 [AsyncLevelLoader](src/loader/asynclevelloader.cpp) 丢失信息。对包含缺失区块的选区修改生物群系时，已修改部分可见、可保存，失败部分有明确提示。
- [x] **统一区块修改后的缓存失效与通知**

  梳理 [地图操作](src/controller/mapcontroller.cpp)、[区块编辑](src/controller/chunkeditorcontroller.cpp) 和 [体素操作](src/loader/blockvolumeoperator.cpp) 的完成路径。工作线程返回修改结果，所属线程先清理受影响的区域缓存，再通知地形数据提供者。一次编辑只触发一次失效流程，空操作不刷新，调用方无需传入 `invalidate_tiles`。
- [x] **统一会话保存和关闭协议**

  在 [WorkspaceSession](src/include/controller/workspacesession.h) 区分同步完成、异步启动、需要另存为和失败。只读会话明确禁用保存。[SessionCloseFlow.qml](src/qml/SessionCloseFlow.qml) 不再访问具体文档或猜测返回值。逐个关闭多个会话时，保存失败或取消另存为应保留当前会话并停止退出，只有保存成功且无剩余修改或明确放弃时才关闭。

PC 构建和 17 组现有测试已通过。尚未手动验证含缺失区块的生物群系修改、交错操作时的按钮状态、多会话退出和取消另存为。

### P1 · 简化模块边界

- [x] **让会话列表只有一份数据**

  合并 [SessionController 与 WorkspaceSessionModel](src/controller/sessioncontroller.cpp) 的平行容器，两个关闭入口共用判断。关闭活动标签后，即使下一标签索引不变也要通知会话切换。页面解绑后再安全销毁对象。
- [x] **一次提交完整地形请求**

  由 [TerrainQuickItem](src/quick/render/terrainquickitem.cpp) 一次传入视口、维度、图层、LOD 和概览模式。[TerrainDataProvider](src/render/terraindataprovider.cpp) 对比完整请求后决定复用或重建。平移保留重叠区域，同时缩放与切层时不按旧视口重建，核实并移除无调用的独立设置入口。
- [x] **简化区块读取和遍历**

  保留世界打开状态检查，让纯读取直接使用 [ChunkStorage](src/loader/chunkstorage.cpp)。合并 [ChunkOperator](src/loader/chunkoperator.cpp) 和 [BlockVolumeOperator](src/loader/blockvolumeoperator.cpp) 的区域遍历。读取仍能看到暂存修改，负坐标、非连续选区和不同维度的遍历结果保持一致。
- [x] **用实体类型标识聚合数据**

  [ChunkRegion](src/loader/chunkregion.cpp) 保存类型和位置，显示时再解析图标。两个缺少专属图标的实体类型仍能分别统计，切换展示方式无需重新读取世界。
- [x] **分离 NBT 编辑与持久化**

  将 [NbtDocumentController](src/controller/nbtdocumentcontroller.cpp) 中的数据库键映射和写入计划交给全局数据模块。打开、导入和替换共享读取与解析逻辑。解析失败保留原文档，独立文件另存为与世界内记录提交互不影响。
- [x] **减少关闭会话时的同步等待**

  从 [WorldSession::close](src/controller/worldsession.cpp) 和 [DataManagerSession::close](src/controller/datamanagersession.cpp) 排查界面线程等待。先解绑页面并停止接收任务，再等待后台安全退出并释放资源。关闭期间旧结果不得回写，未完成的保存不能被丢弃，同一数据库不可重复打开。

PC 应用和 BedrockMapBenchmark 已编译，17 组现有测试通过。尚未手动验证连续缩放切层、缺失图标的实体分组，以及大世界关闭期间的响应和快速重开。基准程序仅编译，未测量性能。

### P2 · 按需优化与维护

- [x] **明确 QML 状态归属**

  [MapCanvas.qml](src/qml/MapCanvas.qml) 保留手势和临时交互，复用 MapViewState 的相机与选区状态，业务操作交给 MapController。[SettingsPage.qml](src/qml/SettingsPage.qml) 让分类和内容通过稳定标识关联，调整分类顺序无需同步修改多处数字。
- [x] **厘清文档访问和文件系统职责**

  核对 [DocumentIo](src/io/documentio.cpp) 与 [VFS](src/io/vfs.cpp) 的纯转发接口。保留文档格式、标识和另存为策略，合并无额外语义的入口。所有平台继续经过统一路由、权限与错误处理。
- [x] **明确区块对象所有权**

  从 [bedrock_level::get_chunk](bedrock-level/src/include/bedrock_level.h) 开始核对库内外调用方，逐步让转移所有权的返回值使用智能指针。缓存和数据库读取遵守同一约定，保持库独立于 Qt。
- [x] **修正开发文档与构建目标说明**

  对照 [CMakeLists.txt](CMakeLists.txt) 更新 [AGENTS.md](AGENTS.md) 中的 GUI 目标和 src/io 职责，修复失效链接。记录世界编辑、保存和地形请求的入口、线程归属及生命周期，确保文档所述路径与实现一致。

单区块读取速度已满足当前需求，保留区块编辑器现有加载方式。架构说明见 [会话与保存](docs/BedrockMap.md) 和 [地图渲染](docs/qmlWorldRendering.md)。

PC 应用与基准目标编译通过，17 组应用测试和项目 MinGW 下的 9 组独立库测试通过。系统 GCC 16 下的 PaletteLeak.DuplicateKeyParse 计数断言在改动前后均失败。未手动验证界面或构建 Android。
