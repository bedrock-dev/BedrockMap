# BedrockMap 1.8.0-beta1 更新日志

发布日期：2026-12-19

## 新增功能

- 大幅重做大地图渲染器，改善地形着色、阴影、环境光遮蔽（AO）和缩小时的光照效果，并新增悬空结构下方缝隙透光选项。
- 新增固定斜视角（预览，仅浏览），支持维度切换、地图过滤器及生物群系显示。
- 新增洞穴图层，可自动识别地下洞穴，支持俯视和斜视两种视角。
- 大地图新增沉浸浏览模式，可以隐藏导航栏、工具栏和状态信息。
- 新增世界数据管理器，可直接浏览 LevelDB 数据库的键、搜索记录、查看十六进制数据和导出原始值（实验性功能，目前仅支持只读操作）。
- 设置新增过滤空地图物品的选项。
- 优化设置生效机制，地图、渲染和缓存设置在新打开的会话中生效，无需重启应用。
- 优化世界列表的启动扫描和刷新速度，优先显示最近打开的世界，并减少重复扫描。
- 优化 mcworld 存档导出流程，减少重复压缩的开销。
- 新增历史日志查看功能，桌面端可以从工具页面直接打开用户数据目录，更新窗口和设置页面增加历史更新日志入口。
- 优化整体界面、设置页面、世界列表和 3D 视图布局，改善小窗口及移动端横竖屏体验，降低强调色饱和度，并更新应用图标。
- 大幅优化3D视图和结构导入的内存占用、结构加载及导入速度，改善结构导入时的进度显示。

## Android 专属更新

- 重做 Shizuku 文件访问机制，现在有权限的minecraft外部存储的存档可以直接原地读写
- 移除不完善的 Root 授权方式
- 支持自定义存档扫描目录和网易版存档扫描
- 优化大地图渲染性能，改善放大地图后拖动时的流畅度。
- 修复部分 Android 文件访问、时间戳判断及存档导出问题。

## Bug 修复

- 修复Web端中文字体缺失的问题
- 修复 3D 预览中体素错位、选区深度冲突等问题。
- 修复批量区块操作、区块缓存刷新及坐标索引更新中的状态不一致以及可能导致的卡死的问题
- 修复区块坐标索引构建失败导致无法打开整个世界的问题。
- 修复受 Minecraft 市场内容加密保护的存档被错误提示为数据库锁定或无法读取的问题。
- 修复村庄数据保存后原始键名变化、HSA 重复显示和大型地图 overlay 渲染问题。
- 修复地图物品替换图片时未保留原始地图尺寸的问题。
- 修复若干界面布局和交互异常。

---

# BedrockMap 1.8.0-beta1 Changelog

Release date: 2026-12-19

## New Features

- Overhauled the map renderer, improving terrain shading, shadows, ambient occlusion (AO), and lighting when zoomed out, and added an option to let light pass through gaps beneath overhangs.
- Added a fixed oblique view (preview, browsing only), with support for dimension switching, map filters, and biome display.
- Added a cave layer that automatically detects underground caves, available in both top-down and oblique views.
- Added an immersive map browsing mode that hides navigation bars, toolbars, and status information.
- Added a world data manager for browsing LevelDB keys, searching records, viewing hexadecimal data, and exporting raw values (experimental, currently read-only).
- Added a setting to filter out empty map items.
- Improved how settings are applied. Map, rendering, and cache settings now take effect in newly opened sessions without requiring an application restart.
- Improved world list scanning at startup and refresh performance, displaying recently opened worlds first and reducing redundant scans.
- Optimized mcworld exports to reduce redundant compression overhead.
- Added a historical log viewer, direct access to the user data directory from Tools on desktop, and changelog links in the update dialog and settings page.
- Improved the overall interface and the layouts of the settings page, world list, and 3D view, with better support for small windows and mobile portrait and landscape orientations. Reduced accent color saturation and updated the application icon.
- Significantly reduced memory usage for 3D views and structure imports, accelerated structure loading and importing, and improved structure import progress display.

## Android-Specific Updates

- Overhauled Shizuku file access, allowing worlds in Minecraft's external storage to be read and written directly in place when permission is granted.
- Removed the incomplete root access method.
- Added support for custom world scan folders and scanning worlds from the NetEase edition of Minecraft.
- Improved map rendering performance for smoother panning when zoomed in.
- Fixed several Android file access, timestamp comparison, and world export issues.

## Bug Fixes

- Fixed missing Chinese fonts in the web version.
- Fixed voxel misalignment and selection depth fighting in the 3D preview.
- Fixed inconsistencies and potential freezes during batch chunk operations, chunk cache refreshes, and chunk coordinate index updates.
- Fixed worlds failing to open when the chunk coordinate index could not be built.
- Fixed incorrect database-locked or unreadable errors when opening worlds encrypted by Minecraft Marketplace content.
- Fixed original village keys changing after saving, duplicate HSA overlays, and rendering issues with large map overlays.
- Fixed replacement images for map items failing to retain the original map dimensions.
- Fixed several interface layout and interaction issues.

---

# BedrockMap 1.6.0 更新日志

发布日期：2026-11-27

## 新增功能

- 优化整体界面与导航效果，改善控件间距、圆角以及小窗口和移动端布局，并支持调节界面边框宽度。
- 大幅重做 3D 视图的结构导入和导出流程，支持实体、空气、结构空位、新版格式、虚空区域结构和区块网格参考平面。
- 世界导出新增“导出到文件夹”，可直接生成 `level.dat` 和 `db/` 等内容，无需再经过压缩包步骤。
- 导入世界时自动检测文件实际格式，避免文件被错误解析成NBT。
- 新增地图初始位置设置，可在打开世界时定位到原点、世界出生点或玩家位置。
- NBT 记录表新增正则搜索和多选批量操作
- 关闭未保存的会话时新增保存、放弃或取消确认流程。
- 新增自定义背景图片和透明度调节功能。
- 新增在线教程（工具->教程，更新中可能不完善）
- 兼容 LeviLauncher 新版实例目录结构
- 补充和修复部分缺失的文本和翻译

## Bug 修复

- 修复把mcstructure导入到世界内可能发生的存档格式不兼容进而造成闪退的问题。
- 修复mcstructure导入到全局数据的名称异常问题。
- 修复空文件夹被误判为非空、空存档导出和文件夹导出状态判断错误的问题。
- 修复若干界面布局、图标和交互状态异常。

---

# BedrockMap 1.6.0 Changelog

Release date: 2026-11-27

## New Features

- Improved the overall interface and navigation, including control spacing, corner radii, small-window and mobile layouts, and a configurable interface border width.
- Overhauled 3D-view structure import and export, with support for entities, air, structure voids, the new format, structures in empty areas, and a chunk-grid reference plane.
- Added "Export to Folder" for worlds, which writes `level.dat`, `db/`, and other contents directly without requiring an intermediate archive.
- Added automatic detection of the actual file format when importing worlds, preventing files from being incorrectly parsed as NBT.
- Added an initial map position setting that can open a world at the origin, world spawn, or player position.
- Added regular-expression search and multi-select batch operations to NBT record tables.
- Added a save, discard, or cancel confirmation flow when closing sessions with unsaved changes.
- Added custom background images and opacity adjustment.
- Added online tutorials under Tools → Tutorial; they are still being updated and may be incomplete.
- Added compatibility with the new LeviLauncher instance directory layout.
- Added and fixed some missing text and translations.

## Bug Fixes

- Fixed crashes caused by save-format incompatibilities when importing an mcstructure into a world.
- Fixed incorrect names when importing mcstructures into global data.
- Fixed empty folders being incorrectly detected as non-empty, as well as incorrect status handling for empty-world and folder exports.
- Fixed several interface layout, icon, and interaction-state issues.

---

# BedrockMap 1.5.0-beta5 更新日志

发布日期：2026-11-15

## 新增功能

- 区块编辑器新增 HSA（硬编码出生区域）编辑，并提供 HSA 显示开关。
- 大地图新增可配置准心，开启后使用准心位置显示实时坐标；Android 默认开启，桌面端默认关闭。
- Android 大地图坐标输入新增跳转按钮，避免不同软键盘确认键行为不一致。
- NBT 编辑器支持节点复制和粘贴。
- 3D 视图不再受 256 格范围限制，并重新整理结构、选区和体素预览区域。
- 新增地图图层面板和紧凑窗口工作区导航，改善移动端和小窗口操作。
- 地图状态栏、维度边界和地形轮廓改为可配置，并加入对比度感知的地形轮廓渲染。

## Bug 修复

- 修复 NBT 编辑器复制、粘贴及部分节点操作异常。
- 修复 3D 预览、区块编辑器和选区切换中的若干体素显示与状态同步问题。
- 修复阴影、环境光遮蔽和地形轮廓的部分渲染问题。
- 修复坐标输入框回车无法按预期跳转的问题。
- 修复区块编辑器保存后地形、HSA 和实体 overlay 缓存未及时刷新的问题。
- 世界保存失败时现在会显示具体原因，包括 LevelDB 状态、`level.dat` 路径和文件 I/O 错误。
- 修复 Web/WASM 版本包体过大的问题。

---

# BedrockMap 1.5.0-beta5 Changelog

Release date: 2026-11-15

## New Features

- Added HSA (hardcoded spawn area) editing to the chunk editor, with a visibility toggle for HSA overlays.
- Added a configurable map crosshair that also drives the live center coordinate display. It is enabled by default on Android and disabled by default on desktop.
- Added an Android coordinate jump button to avoid inconsistent soft-keyboard confirmation behavior.
- Added copy and paste support to the NBT editor.
- Removed the 256-block limit from the 3D view and reorganized its structure, selection, and voxel preview sections.
- Added a map layer panel and compact-workspace navigation for mobile and small-window layouts.
- Made the map status bar, dimension border, and terrain outline configurable, and added contrast-aware terrain outlines.

## Bug Fixes

- Fixed NBT editor copy, paste, and several node operation issues.
- Fixed several voxel rendering and state synchronization issues in the 3D preview, chunk editor, and selection workflow.
- Fixed rendering issues affecting shadows, ambient occlusion, and terrain outlines.
- Fixed coordinate input fields not jumping as expected when Return is pressed.
- Fixed terrain, HSA, and entity overlay caches not refreshing after the chunk editor saved data.
- World save failures now report specific causes, including LevelDB status, the `level.dat` path, and file I/O errors.
- Fixed the oversized Web/WASM distribution.

---

# BedrockMap 1.5.0-beta4 更新日志

发布日期：2026-11-10

## 新增功能

- 大地图支持自定义维度，并可通过 `Alt+4` 快捷打开。
- Android 支持导出世界后直接调用其他应用打开。
- 世界导入和导出增加进度浮层。
- Windows 支持通过文件关联或命令行直接打开 NBT、mcstructure 和 mcworld。
- 日志页面新增复制功能，并优化导出时的默认文件名。
- 新增纯黑主题，恢复世界卡片/列表切换。
- 当前打开的区块新增橙色轮廓高亮。
- 导入后的世界目录改为“世界名称 + 短哈希”，更容易辨认。

## Bug 修复

- 修复包含空目录的 mcworld 被误判为非法存档的问题。
- 修复 Shizuku 授权成功后世界列表不自动刷新的问题。
- 修复 Android 外部存储和特权文件访问不稳定的问题。
- 修复地图过滤、视图和下拉面板无法正确展开、关闭或切换的问题。
- 修复移动端操作地图后输入框未失焦、软键盘不收起的问题。
- 修复大地图状态区背景透明、超出窗口或完全不可见的问题。
- 修复颜色选择器打开独立原生窗口、样式与应用不一致的问题。
- 修复部分标题栏、侧边栏和世界列表控件的对齐与显示异常。

---

# BedrockMap 1.5.0-beta4 Changelog

Release date: 2026-11-10

## New Features

- Added custom dimension switching to the map, with `Alt+4` as a shortcut.
- Added an Android "Export and Open" workflow for worlds.
- Added progress overlays for world imports and exports.
- Windows can now open NBT, mcstructure, and mcworld files through file associations or command-line paths.
- Added log copying and improved the default log export filename.
- Added a pure black theme and restored the world card/list switcher.
- Added an orange outline around the currently opened chunk.
- Imported world folders now use a readable world name plus a short hash.

## Bug Fixes

- Fixed mcworld files containing empty directories being incorrectly rejected during import.
- Fixed the Android world list not refreshing after Shizuku authorization.
- Improved the reliability of Android external storage and privileged file access.
- Fixed map filter, view, and dropdown panels not opening, closing, or toggling correctly.
- Fixed mobile map interaction leaving text fields focused and the keyboard visible.
- Fixed the bottom-right map status area being transparent, clipped, or invisible.
- Fixed color pickers opening as native standalone windows with inconsistent styling.
- Fixed title bar, sidebar, and world-list alignment and display issues.
