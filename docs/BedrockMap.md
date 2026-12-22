# BedrockMap 架构与会话生命周期

当前实现见下文。后续调整建议与验收条件见[世界访问与应用入口的架构评审](architecture-review.md)。

## 模块边界

| 构建单元 | 职责与入口 |
| --- | --- |
| BedrockMap | [main.cpp](../src/quick/main.cpp) 启动 Qt Quick。[Main.qml](../src/qml/Main.qml) 管理窗口，[SessionHost](../src/qml/SessionHost.qml) 承载会话页面。界面位于 [qml](../src/qml)，Qt Quick C++ 实现位于 [quick](../src/quick)，其中 [render](../src/quick/render) 管理场景图与 GPU 绘制，[shaders](../src/quick/shaders) 保存体素视图着色器。 |
| BedrockMapRender | [gpu](../src/gpu) 负责地形着色器、共享参数、页表编码与离屏 QRhi 绘制。[export](../src/export) 调度 PNG 条带、瓦片和静态网页输出。链接 BedrockMapCore，不依赖 Qt Quick 或 QML。 |
| BedrockMapWorkspace | [controller](../src/controller) 协调会话、编辑器与 QML 交互，[model](../src/model) 保存界面状态。依赖 BedrockMapCore。 |
| BedrockMapCore | [loader](../src/loader) 负责世界访问，[render](../src/render) 准备 CPU 数据。[base](../src/base) 和 [io](../src/io) 提供基础配置及文件访问。头文件位于 [include](../src/include)。 |
| bedrock-level | [独立 C++ 库](../bedrock-level/src/include/bedrock_level.h) 处理 LevelDB、NBT 和区块格式，无 Qt 依赖。 |

普通文件读写、枚举和元数据查询走 [io::fileSystem()](../src/include/io/vfs.h)，由文件系统选择平台实现。[DocumentIo](../src/include/io/documentio.h) 负责文档标识、另存为策略、格式识别和编码输出。世界数据库通过 LevelDB 环境访问。

### 无界面构建

在已配置的 Qt 工具链中，用独立目录构建需要的目标。

```powershell
cmake -S . -B build/core09 -G Ninja -DBEDROCKMAP_BUILD_GUI=OFF
cmake --build build/core09 --target BedrockMapCore
```

数据调用方链接 BedrockMapCore，显式传入 `setting::Settings` 创建 `AsyncLevelLoader`。同步区块操作无需创建 AppContext、WorldSession 或视图。需要接收异步信号时，由所属线程处理事件。只使用世界读写的控制台程序可创建 QCoreApplication。图像、颜色和几何类型仍依赖 Qt Gui。

GUI 同时链接 BedrockMapWorkspace 和 BedrockMapRender。CLI 链接 BedrockMapRender，基准程序直接链接 BedrockMapCore。使用 Controller 或界面模型的 CMake 调用方需链接 BedrockMapWorkspace。单独构建 Core 无需编译 Workspace。当前项目配置仍会查找渲染和测试所需的 Qt 开发模块。

### 单独构建渲染库

在已配置 Qt 与编译器的环境中，使用独立构建目录配置 `-DBEDROCKMAP_BUILD_GUI=OFF`，然后构建 `BedrockMapRender` 目标。默认构建仍包含 GUI。使用方通过 CMake 链接 `BedrockMapRender`，由 Qt 一起链接地形着色器、颜色表和离线网页资源。离屏渲染仍需要 Qt Gui 和可用的图形设备。调用方式见[离屏地图导出](qmlWorldRendering.md#离屏地图导出)。

## 打开与关闭

[WorldScanService](../src/loader/worldscanservice.cpp) 在工作线程发现存档来源后优先读取并发布最近世界，随后扫描全部来源，并复用本次扫描中已读取的最近世界元数据。打开世界后仅刷新最近列表时，复用上次发现的来源分类。

[AppController](../src/controller/appcontroller.cpp) 将会话管理交给 [SessionController](../src/controller/sessioncontroller.cpp)。打开期间由 WorkspaceSessionModel 独占会话对象。每个 [WorldSession](../src/controller/worldsession.cpp) 有自己的加载器、地图状态、编辑控制器和地形提供者。

设置保存成功后更新新会话的默认配置。每个 [WorkspaceSession](../src/include/controller/workspacesession.h) 在创建时复制一份不可变的设置，加载器在构造时保存独立的不可变副本。缓存、瓦片烘焙、渲染器和会话 QML 使用同一组初始值。切换标签或后台加载不会改变已有会话的配置。界面主题等应用级设置仍实时更新，世界列表在保存扫描来源设置后刷新；渲染后端、GPU 调试环境和全局实体图标边框需要重启应用。

加载器在启用交互式地形或首次请求烘焙时创建 [InteractiveTerrain](../src/render/interactiveterrain.cpp)。它持有区域调度器和缓存。切换维度、图层、投影或采样精度时，调度器撤销旧任务的版本，已完成的区域仍可复用。过滤器刷新会同时清空区域缓存。只读写区块时无需创建这些资源。

数据库打开与坐标索引完成分别由 `isOpen()` 和 `chunkCoordsReady()` 判断。需要区分索引失败与停止时使用 `chunkIndexState()`。单独关闭 `ChunkStorage` 保留暂存，以便写入失败后重新打开数据库重试。加载器结束世界会话时停止后台任务、释放数据库并显式丢弃未提交的区块缓存。调用方需先完成保存或确认放弃，并等待外部读写任务结束。后台关闭不阻塞等待界面事件，地形缓存清理在所属线程执行。

关闭标签页时，先发出 `sessionAboutToClose` 让页面解绑，再由 `takeSession()` 移出模型。控制器接管对象，调用 `prepareClose()` 停止接收新任务，等后台工作及在途保存结束后再释放资源。关闭中的世界路径暂时不能重开。直接调用世界会话的 `close()` 会同步等待任务结束。

## 后台任务与关闭顺序

[SessionController](../src/controller/sessioncontroller.cpp) 保留正在关闭的会话和路径。所属线程先调用 `prepareClose()` 停止派发并取得完成通知，再在任务结束后执行 `close()` 和释放对象。同步退出也会等待任务，不能要求界面事件循环先交付完成信号。

| 任务及所有者 | 停止条件 | 等待位置和结果处理 |
| --- | --- | --- |
| WorldSession 打开、保存 | 关闭后拒绝新操作，已启动的打开和写入继续完成 | [prepareClose](../src/controller/worldsession.cpp) 等待打开后停止加载器任务，同时等待保存。关闭期间忽略完成通知 |
| ChunkCoordsService 索引与采样 | stopPreload 设置停止标志并清空待执行任务，采样流水线检查停止标志 | 扫描线程结束采样，服务等待线程池。数据库和就绪索引保留到其他读取结束 |
| InteractiveTerrain 区域烘焙 | 暂停、视图变更和编辑撤销相应版本，关闭时停止派发 | 调度器等待工作线程，所属线程清理缓存并丢弃过期回调 |
| TerrainDataProvider 瓦片和概览 | 失活时清除待处理瓦片，按世界批次和请求版本丢弃旧结果 | waitForBackgroundTasks 等待两个线程池。切换加载器前先等借用索引的概览任务 |
| MapController 选区操作、区域导入 | 停止接收编辑，取消导入预览，已运行的操作和文件解码自然结束 | prepareClose 汇合操作与 RegionImportController 的读取任务。析构时也等待 |
| ChunkEditorController 和 BlockVolumeController | 清掉后续加载请求并断开结果回调 | 各自返回当前任务的 future，WorldSession 汇合后再解除加载器引用 |
| GlobalDataController | requestStop 通知扫描退出，取消的结果不发布 | WorldSession 等待返回的 future，stopAndWait 清理结果 |
| DataManagerSession | 停止扫描和搜索，清掉待搜索项，已启动的导出完成写入 | [prepareClose](../src/controller/datamanagersession.cpp) 与直接关闭共用同一组等待，清理 watcher 后再重用会话。旧批次进度被忽略 |
| WorldScanService 世界列表 | 当前扫描完成后仅启动最新请求，保留请求时的路径和发布选项 | 按批次过滤分段结果，析构等待当前扫描 |
| AppController 文件操作、权限检查和设置路径验证 | 文件操作完成写入，路径探测只持有输入副本 | 文件操作由 AppController 析构等待。探测和验证的后续回调绑定接收对象 |
| UpdateChecker | 桌面网络请求设置超时，Android 后台请求只捕获值 | 网络对象或 watcher 交付结果，后台请求不借用世界 |
| 离屏导出 | 导出任务检查取消标记，停止提交新烘焙和写入 | 导出线程持有渲染资源，工作线程池结束后才能释放其借用的世界和进度对象 |

## 从编辑到保存

1. 选区操作从 [MapController](../src/controller/mapcontroller.cpp) 发起。单区块编辑由 [ChunkEditorController](../src/controller/chunkeditorcontroller.cpp) 的 `saveToCache()` 提交，体素编辑通过 [WorldVolumeSource](../src/controller/worldvolumesource.cpp) 写回。此时改动仍在内存中。
2. [ChunkEditService](../src/loader/chunkeditservice.cpp) 更新区块缓存、坐标索引和概览，返回成功、失败及受影响区域。[AsyncLevelLoader](../src/loader/asynclevelloader.cpp) 的 `publishEdit()` 按维度汇总编辑涉及的区域，在所属线程完成地形失效后发布两种通知。`chunksChanged` 只包含编辑涉及的区域，按区域对齐，不能按面积推算修改的区块数。界面通过 `terrainInvalidated → mapDataChanged` 刷新[受影响的地形](qmlWorldRendering.md)。
3. [SessionCloseFlow](../src/qml/SessionCloseFlow.qml) 通过 [WorkspaceSession](../src/include/controller/workspacesession.h) 的 `requestSave()` 区分已完成、异步启动、需要另存为和失败。异步保存启动后要等待成功信号，失败时保留会话。
4. 世界保存先用 `saveBlockReason()` 检查数据库和正在进行的任务。界面线程校验[全局数据](../src/controller/globaldatacontroller.cpp)、应用当前区块修改并收集 level.dat 快照，后台将区块与全局数据库变更合入一个 WriteBatch。level.dat 单独写入，两者没有跨文件事务保证。

### 编辑与提交规则

每个世界的 `ChunkEditService` 将单次编辑的读取、暂存、坐标和概览更新与提交串行执行。扫描期间，坐标更新按顺序排队，在切换到交互模式前回放。概览在派发扫描前开始记录编辑，等采样线程结束后再回放，避免旧采样覆盖新值。

调用方负责协调跨调用的读改写、草稿快照和关闭。开始保存前先等已启动的写操作结束，保存结束前暂停新的写操作。关闭前停止派发并等待全部读写完成。耗时操作放在工作线程。服务锁的范围是一次调用，无法保护调用之间的草稿或原始区块副本。

`ChunkEditResult.changed` 表示实际暂存数量。`failures` 按输入顺序包含失败坐标、维度和原因。删除缺失区块会跳过该项。部分成功时只更新成功项的索引和缓存，调用方可按失败明细选择重试范围。

`CommitResult.levelDb` 和 `levelDat` 各自报告 NotRequested（无此项）、Pending（尚未执行）、Written（已写入）或 Failed（准备或写入失败）。数据库批次包含区块和全局记录。

| 失败位置 | 已写入和待处理的内容 |
| --- | --- |
| level.dat 快照准备 | 尚未写入任何存储，保留全部修改 |
| LevelDB 批次 | 未确认批次写入，跳过文件写入，保留全部修改 |
| level.dat 文件 | 若 `partial()` 为真，数据库批次已经写入，文件仍需重试。若本次仅保存文件，数据库状态为 NotRequested |

失败后会话保留暂存与草稿。重试时会重新收集并提交当前变更，可能再次写入已成功的数据库批次。放弃草稿无法撤销已写入数据库的内容。读取 level.dat 快照和提交后替换内存根节点共用存储锁。

### 全局数据读取与写入计划

在工作线程调用 `AsyncLevelLoader::loadGlobalData()`，加载器将当前世界和读取选项交给 [GlobalDataService](../src/loader/globaldataservice.cpp)。调用方保持世界打开，直到扫描结束。结果独占解析后的标签。取消时丢弃结果，读取异常写入 `error`。GlobalDataController 仅在成功后发布分组和预览。

无界面调用方可以用 `NbtWriteRecord` 描述记录，提供原始键列表、键生成规则及修改状态，调用 `NbtLevelDbPlan::prepare()`。标签仅在调用期间借用。校验失败返回错误，不保留部分变更。成功后 `changes` 包含序列化值及以空值表示的删除项。生成计划不会写入数据库。

NbtDocumentController 持有草稿。保存成功后按记录 ID 和版本确认已写入的快照，保存期间发生的新修改仍保留。结构记录沿用独立的二进制编辑流程，level.dat 单独提交。

## 区块编辑与未保存状态

世界的 dirty 状态汇总区块编辑器、区块缓存和全局数据的修改。编辑器有未应用的修改时，全局保存仍可用。保存与关闭弹窗根据当前区块状态显示「应用并保存」或「保存」，一次确认后调用 `requestSave()`。应用失败时保留编辑内容，写入失败时保留缓存，关闭流程随之停止。

编辑器内的「应用修改」只更新缓存。「放弃修改」经确认后重新读取当前区块，优先使用缓存中的版本。切换区块时可以应用、放弃或取消。关闭世界时选择放弃会丢弃整个会话的未保存修改。

### 底层访问约束

`AsyncLevelLoader::customDimensions()` 返回维度表副本，显示顺序由 MapController 决定。`levelDatSnapshot()` 深拷贝当前加载的 level.dat 根标签，所有权交给调用方。关闭世界后两个结果仍然有效。世界未打开时分别返回空列表和空指针。快照不包含界面尚未提交的草稿。

业务代码中仅以下操作借用 `AsyncLevelLoader::level()` 分配实体 ID。

- [ChunkOperator::importRegion](../src/loader/chunkoperator.cpp) 在来源副本上调用 `raw_chunk::move_to()`，再将迁移后的区块暂存。
- [BlockVolumeOperator](../src/loader/blockvolumeoperator.cpp) 导入结构时调用 `chunk::add_actor()`，将实体加入目标区块。

调用者必须保持世界打开，在操作结束前禁止关闭或重开世界。底层引用仅在本次调用中有效，不能缓存。两条路径使用同一个世界的原子计数器分配实体 ID。直接读取数据库会绕过暂存记录，仅适合检查磁盘状态。

`chunkPresence()` 优先读取暂存记录，包括删除标记。没有暂存记录且索引未就绪时返回 Unknown，需要确切内容时仍可读取区块。

读取已解码区块用 `readChunk()`，缓存与数据库路径都返回 `std::unique_ptr`，空指针表示未读到区块。导出原始数据用 `getRawChunk()`，可读取暂存变更。独立库对应的所有权接口为 `read_chunk()`。旧接口 `get_chunk()` 返回的对象仍由调用方释放。
