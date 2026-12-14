# BedrockMap C++ 测试

测试 `BedrockMapCore`（控制器、模型、加载器），不涉及 QML 和渲染输出。
框架使用 Qt Test，每个 `tst_*.cpp` 是一个独立的测试程序，由 CTest 运行。

## 运行

```powershell
./scripts/build.ps1      # 先配置并构建一次
./scripts/run_test.ps1       # 构建测试并运行 ctest
./scripts/run_test.ps1 -Filter globaldata   # 只运行名字匹配的测试程序
```

未实现的测试项调用 `QSKIP`，在输出中显示为 SKIP。实现一项后删除对应的 `QSKIP` 并更新下表状态。

CTest 使用 TAP 格式输出（`-o -,tap`），因为 Windows 上 Qt 的纯文本输出在管道中会丢失。直接在终端运行某个 `tst_*.exe` 可以看到普通文本输出。

## 优先级

- **P0**：会写入世界或文件的路径，出错会丢数据。
- **P1**：编辑器和模型的行为。
- **P2**：纯计算和工具函数。

## 测试数据

- 归档导入、世界会话和生物群系测试在运行时生成 `generated.mcworld`，再为各用例解包到独立临时目录。
- `bedrock-level/tests/data/mcstructures/*.mcstructure`：结构文件。
- `support/testworld.*`：生成带合法 `level.dat` 和 LevelDB 的临时世界，可按测试需要写入全局 NBT、结构和原始 key。
- 区块编辑、体素操作和归档导出用例会生成程序化地形。默认世界含主世界的 3×3 区块，以及下界和末地各一个区块。固定种子控制不等高地表、地下空隙、每区块 16 种测试方块名和第二方块层。生成区块还带有高度图和沙漠生物群系的 Data3D 数据。测试方块无需配置颜色。

## 测试项

状态：⬜ 未实现，✅ 已实现并通过，❌ 已实现但发现 bug。

### P0 NBT 文档（`tst_nbtdocument.cpp`）

被测对象：NbtDocumentController

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `loadFile_singleRoot` | 读取单根 .nbt 文件，rootCount 和标签正确 | ✅ |
| `loadFile_recordStack` | 读取 .nbts 多记录文件，记录顺序与文件一致 | ✅ |
| `loadFile_invalid` | 损坏文件返回错误，不创建文档 | ✅ |
| `save_roundTrip` | 另存后重新读取，内容和类型正确 | ✅ |
| `saveAs_changesTarget` | 另存为后路径和标题更新 | ✅ |
| `importFile_appendsRecords` | 导入追加记录并标记 dirty | ✅ |
| `replaceFile_replacesCurrent` | 单记录模式替换当前内容 | ✅ |
| `exportItems_selection` | 按选中索引和顺序导出记录栈，重复索引去重 | ✅ |
| `addRemoveClear` | 新增、删除、清空后的 rootCount 和 currentIndex | ✅ |
| `dirty_tracking` | 修改后 dirty 为 true，markPersisted 后恢复 false | ✅ |
| `readOnly_rejectsEdits` | 只读文档拒绝修改、删除、清空和保存 | ✅ |
| `singleRecord_mode` | 单记录模式禁止新增和第二份导入 | ✅ |
| `levelDbPlan_changes` | 内存文档生成新增、修改和删除 key 计划 | ✅ |
| `levelDbPlan_keyResolver` | key resolver 生成新 key，并拒绝重复 key | ✅ |

### P0 全局数据（`tst_globaldata.cpp`）

被测对象：GlobalDataController / GlobalNbtSection

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `load_sections` | 生成并加载 level.dat、Other、Portals、Maps、Players、Villages | ✅ |
| `load_absentKeys` | 缺失 key 不报错，对应 section 为空 | ✅ |
| `levelDat_editSave` | 修改 LevelName，保存并重新读取 level.dat | ✅ |
| `levelDat_writeFailureRetainsEditsForRetry` | 区块批次已写入但 level.dat 保存失败，保留待保存状态，恢复路径后重试并重开验证 | ✅ |
| `globalNbt_modifyRoundTrip` | 修改全局 NBT 的字符串和整数，commit 后逐字段比较 | ✅ |
| `players_editSave` | 删除玩家记录并提交，重开后记录消失 | ✅ |
| `maps_editSave` | 删除地图记录并提交，重开后记录消失 | ✅ |
| `villages_editSave` | 删除村庄记录并提交，重开后记录消失 | ✅ |
| `portals_fixedKey` | Portals 使用单记录模式并生成固定 `portals` 删除项 | ✅ |
| `collectChanges_batch` | Other、Players、Maps 修改合并到同一变更表 | ✅ |
| `collectChanges_error` | 无合法 key 的新记录使整体收集失败 | ✅ |
| `markPersisted_clearsDirty` | 收集成功后所有 section dirty 清零 | ✅ |
| `reload_discardsChanges` | 不提交直接关闭，重新打开后原数据仍存在 | ✅ |

### P0 全局结构模板（`tst_globalstructure.cpp`）

被测对象：GlobalStructureSection / StructureRecordModel

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `load_rawRecords` | 加载原始记录并移除 key 前缀 | ✅ |
| `import_valid` | 导入有效 mcstructure，追加记录并选中 | ✅ |
| `import_invalid` | 无效文件返回错误且记录不变 | ✅ |
| `import_uniqueKey` | 同名导入生成 `_2`、`_3`，并避开待删除 key | ✅ |
| `replace_current` | 替换当前结构，key 不变、raw 更新并 dirty | ✅ |
| `export_current` | 单条导出字节与记录一致 | ✅ |
| `export_multiple` | 多选按索引顺序拼接导出 | ✅ |
| `remove_selection` | 删除其他项时保留当前项，删除当前项后选择相邻项 | ✅ |
| `collectChanges` | 新增、替换、删除分别生成写入和删除 | ✅ |
| `markPersisted` | 保存后 dirty 和待删除 key 清空 | ✅ |
| `modelSignals` | 模型插入、删除和 dirty 信号正确 | ✅ |

### P0 世界会话（`tst_worldsession.cpp`）

被测对象：WorldSession / WorkspaceSession / ChunkStorage

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `open_fixtureWorld` | 打开样例世界：ready、opened 信号一次、无错误、可保存；重复 open 无效 | ✅ |
| `open_invalidPath` | 打开不存在的路径失败并给出错误信息 | ✅ |
| `open_notAWorld` | 打开不是世界的空目录失败 | ✅ |
| `close_releasesDb` | 关闭后释放 LevelDB 锁，新会话可以打开 | ✅ |
| `open_lockedByOtherSession` | 同一世界已被打开时，第二个会话报 DatabaseUnavailable | ✅ |
| `open_loadsGlobalData` | 打开后全局数据 section 加载完成 | ✅ |
| `generatedWorld_opens` | 生成的临时世界可被 WorldSession 打开并读取原始 key | ✅ |
| `generatedWorld_loadsGlobalNbt` | 生成的临时世界可加载全局 NBT | ✅ |
| `generatedWorld_loadsGlobalSections` | Other、Portals、Maps、Players、Structures 基础分类加载正确 | ✅ |
| `generatedWorld_indexesChunkKeys` | 区块 key 被扫描并计入区块索引 | ✅ |
| `generatedWorld_commitReopen` | 修改并 commit 后重新打开，LevelDB 数据持久化 | ✅ |
| `chunkStorage_commitBatch` | 同一次提交新增和删除区块、写入和删除全局 key，重开后验证结果 | ✅ |
| `chunkStorage_writeFailureRetainsEdits` | 注入 LevelDB 日志写入失败，验证无部分写入、保留区块修改，重开数据库后重试成功 | ✅ |

### P0 区块编辑（`tst_chunkedit.cpp`）

被测对象：ChunkEditorController / ChunkEditService

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `openChunk_snapshot` | 从真实世界索引打开区块并验证坐标、Y 范围和快照 | ✅ |
| `openChunk_absent` | 打开不存在的区块不崩溃且返回错误 | ✅ |
| `hsa_addEditRemove` | 添加、修改边界和类型、删除 HSA，并验证 dirty | ✅ |
| `saveToCache_persists` | commit 后重开，HSA 的 type 和完整边界一致 | ✅ |
| `exportStatistic` | 区块统计项可导出，文件大小与快照一致 | ✅ |
| `chunkStorage_commitBatch` | 一个区块修改和一个区块删除通过一次世界提交持久化 | ✅ |
| `transferRegionAcrossWorlds` | 通过剪贴板或 `.bchks` 文件跨世界转移区块，验证预览取消、选区空洞、方块实体坐标平移和重开后的区块数据 | ✅ |
| `rejectsCorruptRegion` | 拒绝损坏的区块剪贴板数据和 `.bchks` 文件，目标世界保持无修改 | ✅ |

### P0 方块区域操作（`tst_blockvolume.cpp`）

被测对象：BlockVolumeOperator / MapController

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `deleteArea` | 删除选区内区块，选区外不受影响 | ✅ |
| `deleteOutsideSelection` | 删除选区外区块，保留选区内区块 | ✅ |
| `createVoid` | 清空 terrain payload，commit 后重开仍为空 | ✅ |
| `setBiome` | 设置 biome，commit 后重开读取相同值 | ✅ |
| `copySelection` | 复制世界选区到 mcstructure 剪贴板并验证格式 | ✅ |
| `importStructure` | 导入并 commit 后重开，逐层逐方块比较整个结构区域 | ✅ |
| `pasteStructure` | 从剪贴板创建结构导入预览并取消 | ✅ |
| `pasteStructure_preservesUndefinedAndHonorsOverwrite` | 从剪贴板确认导入并重开世界，验证两种覆盖模式对显式空气、未定义位置和方块实体的处理 | ✅ |
| `exportSelection` | 导出世界选区为可重新解析的 mcstructure | ✅ |

### P0 世界文件（`tst_worldfiles.cpp`）

被测对象：LevelOperator / WorldSource / RecentWorldStore / leveldb_xor

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `mcworld_import` | 解压样例 .mcworld，得到完整世界，暂存目录被清理 | ✅ |
| `mcworld_importInvalid` | 非 ZIP 文件和不存在的文件返回错误，不创建目标目录 | ✅ |
| `mcworld_importExistingTarget` | 拒绝覆盖完整世界，重开后验证原世界名和数据库标记 | ✅ |
| `isCompleteWorld` | 完整世界、缺失目录、空目录、损坏的 level.dat | ✅ |
| `generatedWorld_isComplete` | 生成的临时世界结构完整，元数据可读取 | ✅ |
| `worldSource_metadata` | 读取路径、名称、修改时间、XOR 标记；无效路径 isValid 为 false | ✅ |
| `worldSource_scan` | 扫描目录只返回有效世界，跳过普通目录和文件；缺失目录返回空 | ✅ |
| `mcworld_export` | 导出程序化世界后重新导入，核对世界名称和三个维度各一个区块的地形字节 | ✅ |
| `internalWorld_delete` | 导入到内部存储后可删除 | ✅ |
| `internalWorld_rejectsExternal` | 拒绝删除内部存储以外的世界 | ✅ |
| `recentWorldStore_addDedup` | 最近列表按时间倒序去重，忽略空路径 | ✅ |
| `recentWorldStore_limit` | 最多保留 MaxHistory 条 | ✅ |
| `recentWorldStore_persist` | 保存后新实例能读回 | ✅ |
| `recentWorldStore_pruneMissing` | 移除已删除的世界并持久化 | ✅ |
| `leveldbXor_plainWorld` | 普通世界和缺失路径不判定为 XOR 加密 | ✅ |
| `worldScan_service` | 分批发布自定义目录的世界，过滤失效路径，规范化并去重最近世界 | ✅ |
| `worldScan_keepsLatestQueuedRequest` | 扫描期间提交多个刷新，当前扫描完成后只执行最新请求 | ✅ |
| `exportFolder` | 导出到已存在的文件夹，覆盖同名文件，保留无关文件，重开后读取源数据库键 | ✅ |

### P1 NBT 树模型（`tst_nbttreemodel.cpp`）

被测对象：NbtTreeModel

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `modelTester` | 挂载 QAbstractItemModelTester，基础角色和行数正确 | ✅ |
| `expandCollapse` | toggleExpanded、expandAll、collapseAll 的可见行 | ✅ |
| `updateNode_valueTypes` | 数值边界、浮点、字符串和非法输入 | ✅ |
| `updateNode_rename` | 重命名子节点，同名冲突被拒绝 | ✅ |
| `addChild_types` | 向 compound/list 添加子节点，list 元素类型受约束 | ✅ |
| `removeNode_clearChildren` | 删除节点和清空子节点 | ✅ |
| `copyPaste` | copyNode 到 BinaryClipboard 后 pasteInto，值一致 | ✅ |

### P1 记录过滤（`tst_recordfilter.cpp`）

被测对象：RecordFilterModel / RecordListFilterModel / NbtRecordFilterModel

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `plainText_caseFolded` | 普通文本按大小写折叠的子串匹配 | ✅ |
| `regex_caseInsensitive` | 正则模式不区分大小写 | ✅ |
| `regex_invalid` | 非法正则不匹配任何记录 | ✅ |
| `debounce_flush` | 过滤编辑防抖，flushFilter 立即生效 | ✅ |
| `currentIndex_mapping` | 当前记录在过滤结果中的行号，被过滤掉时为 -1 | ✅ |
| `dialogItems` | dialogItems 返回可见行的 {text, value} | ✅ |
| `listSource_updates` | RecordListFilterModel 跟随源模型增删和标签变化 | ✅ |
| `nbtSource_followsDocument` | NbtRecordFilterModel 跟随文档记录和当前项变化 | ✅ |

### P1 mcstructure（`tst_mcstructure.cpp`）

被测对象：McstructureVolumeSource / BlockVolumeController

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `validate_valid` | 有效结构通过校验 | ✅ |
| `validate_invalid` | 空数据、截断数据和尺寸为 0 被拒绝 | ✅ |
| `load_fromBytes` | 从字节加载，尺寸、场景和进度正确 | ✅ |
| `load_fromFile` | 通过 BlockVolumeController 从文件异步加载 | ✅ |
| `load_large` | 64x384x64 结构可加载 | ✅ |
| `export_roundTrip` | 全范围导出 mcstructure 后重新加载尺寸一致 | ✅ |
| `exportGlb` | 异步导出 GLB，校验文件头和总长度 | ✅ |

### P1 数据管理（`tst_datamanager.cpp`）

被测对象：DataManagerSession / DataKey* / DataValueHexModel

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `keyIndex_build` | key 分类、维度区间、值大小和索引进度 | ✅ |
| `searchModel_query` | 精确、前缀、二进制 key 搜索，值大小排序和非法输入 | ✅ |
| `bulkIndexPagingAndLatestSearch` | 验证索引分页、2,000 项搜索截断和连续搜索只发布最新结果 | ✅ |
| `treeModel_expand` | key 树展开折叠和排序 | ✅ |
| `hexModel_rows` | 8/16 字节行宽、末行和偏移 | ✅ |
| `exportValue` | 原样导出二进制值，包含 NUL 和非 ASCII 字节 | ✅ |

### P1 会话管理（`tst_sessions.cpp`）

被测对象：SessionController / NbtSession / McstructureSession

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `openWorld_reusesExisting` | 同一世界路径只创建一个工作区会话 | ✅ |
| `activeSession_followsIndex` | 多个世界会话的激活索引与当前会话一致 | ✅ |
| `close_removesCleanSession` | 关闭干净会话后剩余会话和激活项正确 | ✅ |
| `firstDirtySessionIndex` | 返回第一个未保存会话 | ✅ |
| `discardSession` | 丢弃脏会话且不写入世界数据库 | ✅ |

### P1 设置（`tst_settings.cpp`）

被测对象：SettingsViewModel / RuntimeSettings

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `saveLoad_roundTrip` | 保存设置后重新加载一致 | ✅ |
| `reset_defaults` | 重置为默认值 | ✅ |
| `customWorldPaths` | 添加和删除自定义世界路径，去重并持久化 | ✅ |
| `invalidValues_clamped` | 非法设置值被修正 | ✅ |

### P1 崩溃处理（`tst_crashhandler.cpp`）

被测对象：platform::installCrashHandler（Windows MinGW）。`helpers/crash_helper.cpp` 故意触发访问违例，测试检查它输出的崩溃报告。

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `accessViolation_report` | 报告包含异常类型、访问地址、模块偏移及调用顺序，故障帧包含正整数源码行号 | ✅ |
| `install_noCrash` | 安装处理器并预加载符号不输出错误，进程正常退出 | ✅ |

### P2 地图状态（`tst_mapstate.cpp`）

被测对象：MapViewState / ChunkSelection / MapFilter / ChunkCoords

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `camera_zoomPan` | 缩放、平移和视图变换信号 | ✅ |
| `blockAt_conversion` | 屏幕坐标、区块坐标和方块坐标互相转换 | ✅ |
| `selection_drag` | 选区拖动、替换、减选和清空 | ✅ |
| `chunkArea_bounds` | ChunkArea 边界和包含判断 | ⬜ |
| `mapFilter_options` | 图层、维度和覆盖选项的默认值与切换 | ✅ |
| `chunkCoords_index` | 区块坐标索引的加载统计和边界 | ✅（由生成世界区块索引测试覆盖） |
| `voxelSelection` | 体素选区状态 | ⬜ |

### P2 基础工具（`tst_base.cpp`）

被测对象：byte_format / clipboard_data / BinaryClipboard / app_paths / NotificationCenter

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `byteFormat_size` | 字节大小格式化（B/KB/MB/GB 边界） | ✅ |
| `byteFormat_hex` | 十六进制输出的大小写和分隔符 | ✅ |
| `byteFormat_parseHex` | 解析十六进制：空白、奇数位、非法字符、非 ASCII | ✅ |
| `byteFormat_hexRoundTrip` | 0x00–0xFF 全部字节 hex → parseHex 往返一致 | ✅ |
| `clipboardData_mimePayload` | 三种载荷各自的 MIME 读写，互不串读 | ✅ |
| `clipboardData_textFallback` | 只有文本时按前缀和 Base64 读取，前缀或编码错误时为空 | ✅ |
| `binaryClipboard_roundTrip` | 系统剪贴板按类型写入读出，其他类型读不到 | ✅ |
| `binaryClipboard_rejectsEmpty` | 拒绝写入空数据 | ✅ |
| `appPaths_testMode` | 应用路径跟随 QStandardPaths 测试目录，目录会被创建 | ✅ |
| `notifications_post` | 发布消息后的行顺序、各 role 和 countChanged | ✅ |
| `notifications_ignoresEmpty` | 空文本不发布 | ✅ |
| `notifications_foldRepeats` | 重复的最新消息合并计数；来源或级别不同则另起一条 | ✅ |
| `notifications_dismiss` | 按 id 关闭、未知 id 忽略、全部关闭 | ✅ |
| `notifications_maxEntries` | 超过上限时先丢弃会过期的消息，再丢最旧的错误 | ✅ |
| `notifications_expiry` | info 和 warning 到期自动消失，error 保留 | ✅ |
| `logModel` | 日志模型追加、过滤和清空（依赖 loguru 回调，后续） | ⬜ |
| `worldListModel` | 世界列表模型刷新和角色数据（会扫描真实启动器目录，后续） | ⬜ |

### P2 渲染数据准备（`tst_render.cpp`）

被测对象：VoxelMesh / VoxelMeshExport / RegionCacheManager / TerrainTiles

| 测试函数 | 内容 | 状态 |
| --- | --- | --- |
| `voxelMesh_build` | 网格生成的面数和剔除 | ⬜ |
| `voxelMeshExport_glb` | GLB 导出头和缓冲区长度有效 | ⬜ |
| `regionCache_limits` | 区域缓存遵守容量上限 | ⬜ |
| `terrainTiles_keys` | 地形瓦片坐标和 key 计算 | ⬜ |
