# BedrockMap 架构与会话生命周期

当前实现见下文。后续调整建议与验收条件见[世界访问与应用入口的架构评审](architecture-review.md)。

## 模块边界

| 构建单元 | 职责与入口 |
| --- | --- |
| BedrockMap | [main.cpp](../src/quick/main.cpp) 启动 Qt Quick。[Main.qml](../src/qml/Main.qml) 管理窗口，[SessionHost](../src/qml/SessionHost.qml) 承载会话页面。界面位于 [qml](../src/qml)，Qt Quick C++ 实现位于 [quick](../src/quick)，其中 [render](../src/quick/render) 管理场景图与 GPU 绘制，[shaders](../src/quick/shaders) 保存体素视图着色器。 |
| BedrockMapRender | [gpu](../src/gpu) 负责地形着色器、共享参数、页表编码与离屏 QRhi 绘制。[export](../src/export) 调度 PNG 条带、瓦片和静态网页输出。链接 BedrockMapCore，不依赖 Qt Quick 或 QML。 |
| BedrockMapCore | [controller](../src/controller) 协调操作，[model](../src/model) 保存界面状态，[loader](../src/loader) 负责世界访问，[render](../src/render) 准备 CPU 数据。[base](../src/base) 和 [io](../src/io) 提供基础配置及文件访问。头文件位于 [include](../src/include)。 |
| bedrock-level | [独立 C++ 库](../bedrock-level/src/include/bedrock_level.h) 处理 LevelDB、NBT 和区块格式，无 Qt 依赖。 |

普通文件读写、枚举和元数据查询走 [io::fileSystem()](../src/include/io/vfs.h)，由文件系统选择平台实现。[DocumentIo](../src/include/io/documentio.h) 负责文档标识、另存为策略、格式识别和编码输出。世界数据库通过 LevelDB 环境访问。

### 单独构建渲染库

在已配置 Qt 与编译器的环境中，使用独立构建目录配置 `-DBEDROCKMAP_BUILD_GUI=OFF`，然后构建 `BedrockMapRender` 目标。默认构建仍包含 GUI。使用方通过 CMake 链接 `BedrockMapRender`，由 Qt 一起链接地形着色器、颜色表和离线网页资源。离屏渲染仍需要 Qt Gui 和可用的图形设备。调用方式见[离屏地图导出](qmlWorldRendering.md#离屏地图导出)。

## 打开与关闭

[WorldScanService](../src/loader/worldscanservice.cpp) 在工作线程发现存档来源后优先读取并发布最近世界，随后扫描全部来源，并复用本次扫描中已读取的最近世界元数据。打开世界后仅刷新最近列表时，复用上次发现的来源分类。

[AppController](../src/controller/appcontroller.cpp) 将会话管理交给 [SessionController](../src/controller/sessioncontroller.cpp)。打开期间由 WorkspaceSessionModel 独占会话对象。每个 [WorldSession](../src/controller/worldsession.cpp) 有自己的加载器、地图状态、编辑控制器和地形提供者。

设置保存成功后更新新会话的默认配置。每个 [WorkspaceSession](../src/include/controller/workspacesession.h) 在创建时复制一份不可变的设置，加载器、缓存、瓦片烘焙、渲染器和会话 QML 都使用这一份配置。切换标签或后台加载不会改变已有会话的配置。界面主题等应用级设置仍实时更新，世界列表在保存扫描来源设置后刷新；渲染后端、GPU 调试环境和全局实体图标边框需要重启应用。

关闭标签页时，先发出 `sessionAboutToClose` 让页面解绑，再由 `takeSession()` 移出模型。控制器接管对象，调用 `prepareClose()` 停止接收新任务，等后台工作及在途保存结束后再释放资源。关闭中的世界路径暂时不能重开。直接调用世界会话的 `close()` 会同步等待任务结束。

## 从编辑到保存

1. 选区操作从 [MapController](../src/controller/mapcontroller.cpp) 发起。单区块编辑由 [ChunkEditorController](../src/controller/chunkeditorcontroller.cpp) 的 `saveToCache()` 提交，体素编辑通过 [WorldVolumeSource](../src/controller/worldvolumesource.cpp) 写回。此时改动仍在内存中。
2. [ChunkEditService](../src/loader/chunkeditservice.cpp) 更新区块缓存、坐标索引和概览，返回成功、失败及受影响区域。[AsyncLevelLoader](../src/loader/asynclevelloader.cpp) 的 `publishEdit()` 统一处理失效和通知。界面通过 `chunksChanged → mapDataChanged` 刷新[受影响的地形](qmlWorldRendering.md)。
3. [SessionCloseFlow](../src/qml/SessionCloseFlow.qml) 通过 [WorkspaceSession](../src/include/controller/workspacesession.h) 的 `requestSave()` 区分已完成、异步启动、需要另存为和失败。异步保存启动后要等待成功信号，失败时保留会话。
4. 世界保存先用 `saveBlockReason()` 检查数据库和正在进行的任务。界面线程校验[全局数据](../src/controller/globaldatacontroller.cpp)、应用当前区块修改并收集 level.dat 快照，后台将区块与全局数据库变更合入一个 WriteBatch。level.dat 单独写入，两者没有跨文件事务保证。

## 区块编辑与未保存状态

世界的 dirty 状态汇总区块编辑器、区块缓存和全局数据的修改。编辑器有未应用的修改时，全局保存仍可用。保存与关闭弹窗根据当前区块状态显示「应用并保存」或「保存」，一次确认后调用 `requestSave()`。应用失败时保留编辑内容，写入失败时保留缓存，关闭流程随之停止。

编辑器内的「应用修改」只更新缓存。「放弃修改」经确认后重新读取当前区块，优先使用缓存中的版本。切换区块时可以应用、放弃或取消。关闭世界时选择放弃会丢弃整个会话的未保存修改。

读取已解码区块用 `readChunk()`，缓存与数据库路径都返回 `std::unique_ptr`，空指针表示未读到区块。导出原始数据用 `getRawChunk()`，可读取暂存变更。独立库对应的所有权接口为 `read_chunk()`。旧接口 `get_chunk()` 返回的对象仍由调用方释放。
