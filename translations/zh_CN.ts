<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="zh_CN">
<context>
    <name>AboutDialog</name>
    <message>
        <source>aboutDialog.title.about</source>
        <translation>关于</translation>
    </message>
    <message>
        <source>aboutDialog.copyright</source>
        <translation>采用GNU AGPL v3.0协议</translation>
    </message>
    <message>
        <source>aboutDialog.description</source>
        <translation>BedrockMap 是一个完全开源的 Minecraft 基岩版地图编辑器，使用 Qt6 和 C++20 构建。它提供了一套全面的工具，用于浏览、检查和编辑所有维度的LevelDB格式的基岩版世界存档。</translation>
    </message>
    <message>
        <source>aboutDialog.changelog</source>
        <translation>历史更新日志</translation>
    </message>
    <message>
        <source>aboutDialog.joinQQGroup</source>
        <translation>加入QQ群</translation>
    </message>
    <message>
        <source>aboutDialog.github</source>
        <translation>Github</translation>
    </message>
</context>
<context>
    <name>AppBusyOverlay</name>
    <message>
        <source>Working…</source>
        <translation>正在处理……</translation>
    </message>
    <message>
        <source>Please wait…</source>
        <translation>请稍候……</translation>
    </message>
</context>
<context>
    <name>AppColorField</name>
    <message>
        <source>Color</source>
        <translation>颜色</translation>
    </message>
    <message>
        <source>Choose color</source>
        <translation>选择颜色</translation>
    </message>
</context>
<context>
    <name>AppController</name>
    <message>
        <source>Directory nesting is too deep.</source>
        <translation>目录嵌套过深。</translation>
    </message>
    <message>
        <source>Invalid file name in world directory.</source>
        <translation>世界目录中存在无效文件名。</translation>
    </message>
    <message>
        <source>Unsupported file in world directory: %1</source>
        <translation>世界目录中存在不支持的文件：%1</translation>
    </message>
    <message>
        <source>The world is too large for this ZIP format (2 GiB or 65534 entries).</source>
        <translation>世界超出当前 ZIP 格式限制（2 GiB 或 65534 个条目）。</translation>
    </message>
    <message>
        <source>Could not write the world archive.</source>
        <translation>无法写入世界压缩包。</translation>
    </message>
    <message>
        <source>Cannot read world file: %1</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>The world changed during export. Close Minecraft and try again.</source>
        <translation>导出过程中世界发生了变化，请关闭 Minecraft 后重试。</translation>
    </message>
    <message>
        <source>Cannot replace destination entry: %1</source>
        <translation>无法替换目标条目：%1</translation>
    </message>
    <message>
        <source>Cannot create import directory: %1</source>
        <translation>无法创建导入目录：%1</translation>
    </message>
    <message>
        <source>The source world changed while copying. Close Minecraft and try again.</source>
        <translation>复制期间原世界发生了变化。请关闭 Minecraft 后重试。</translation>
    </message>
    <message>
        <source>Could not delete the world completely. Some files may remain.</source>
        <translation>未能完整删除世界，部分文件可能仍然存在。</translation>
    </message>
    <message>
        <source>The world archive is invalid or unsupported.</source>
        <translation>世界压缩包无效或格式不受支持。</translation>
    </message>
    <message>
        <source>The world archive contains an unsupported or damaged file: %1</source>
        <translation>世界压缩包中包含不受支持或已损坏的文件：%1</translation>
    </message>
    <message>
        <source>Save the archive outside the source world folder.</source>
        <translation>请将压缩包保存到源世界目录之外。</translation>
    </message>
    <message>
        <source>The export destination is not a folder.</source>
        <translation>导出目标不是文件夹。</translation>
    </message>
    <message>
        <source>Choose an export folder outside the source world.</source>
        <translation>请选择源世界文件夹之外的导出文件夹。</translation>
    </message>
    <message>
        <source>Folder export requires access to global shared storage.</source>
        <translation>导出到文件夹需要访问全局共享存储。</translation>
    </message>
    <message>
        <source>Cannot create the world import directory.</source>
        <translation>无法创建世界导入目录。</translation>
    </message>
    <message>
        <source>The selected directory must contain a valid level.dat file and a db directory.</source>
        <translation>选中目录必须包含有效的 level.dat 文件和 db 目录。</translation>
    </message>
    <message>
        <source>The internal copy already exists and cannot be replaced.</source>
        <translation>内部副本已存在，无法覆盖。</translation>
    </message>
    <message>
        <source>Cannot remove the incomplete internal copy.</source>
        <translation>无法删除未完成导入的内部副本。</translation>
    </message>
    <message>
        <source>The world archive does not contain a valid level.dat file and db directory.</source>
        <translation>世界压缩包不包含有效的 level.dat 文件和 db 目录。</translation>
    </message>
    <message>
        <source>Cannot save the imported world.</source>
        <translation>无法保存导入的世界。</translation>
    </message>
    <message>
        <source>Save successful</source>
        <translation>保存成功</translation>
    </message>
    <message>
        <source>Save failed</source>
        <translation>保存失败</translation>
    </message>
    <message>
        <source>Import failed</source>
        <translation>导入失败</translation>
    </message>
    <message>
        <source>Only worlds in the app&apos;s internal storage can be deleted.</source>
        <translation>只能删除应用内部存储中的世界。</translation>
    </message>
    <message>
        <source>Close the world and any files inside it before deleting it.</source>
        <translation>删除前请先关闭该世界及其目录内打开的文件。</translation>
    </message>
    <message>
        <source>Deleting world...</source>
        <translation>正在删除世界…</translation>
    </message>
    <message>
        <source>World deleted.</source>
        <translation>世界已删除。</translation>
    </message>
    <message>
        <source>Could not build the chunk coordinate index. Opening the world without it.</source>
        <translation>无法构建区块坐标索引，将跳过索引并打开世界。</translation>
    </message>
    <message>
        <source>The world file operation worker failed.</source>
        <translation>世界文件操作后台任务失败。</translation>
    </message>
    <message>
        <source>world import</source>
        <translation>世界导入</translation>
    </message>
    <message>
        <source>world deletion</source>
        <translation>世界删除</translation>
    </message>
    <message>
        <source>world export</source>
        <translation>世界导出</translation>
    </message>
    <message>
        <source>Wait for the current %1 to finish.</source>
        <translation>请等待当前%1完成。</translation>
    </message>
    <message>
        <source>World deletion failed.</source>
        <translation>世界删除失败。</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>No export destination was provided.</source>
        <translation>未提供导出目标。</translation>
    </message>
    <message>
        <source>Could not create the temporary export directory.</source>
        <translation>无法创建临时导出目录。</translation>
    </message>
    <message>
        <source>Exporting world</source>
        <translation>正在导出世界</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>Open exported world</source>
        <translation>打开导出的世界</translation>
    </message>
    <message>
        <source>Could not open the exported world</source>
        <translation>无法打开导出的世界</translation>
    </message>
    <message>
        <source>Extracting world archive</source>
        <translation>正在解压世界存档</translation>
    </message>
    <message>
        <source>Copying world</source>
        <translation>正在复制世界</translation>
    </message>
    <message>
        <source>Import successful</source>
        <translation>导入成功</translation>
    </message>
    <message>
        <source>Could not open the user data directory.</source>
        <translation>无法打开用户数据目录。</translation>
    </message>
    <message>
        <source>Already up to date.</source>
        <translation>已是最新版本。</translation>
    </message>
    <message>
        <source>Unable to check for updates.</source>
        <translation>无法检查更新。</translation>
    </message>
    <message>
        <source>Close the world and any files inside it before exporting it.</source>
        <translation>导出前请先关闭该世界及其目录内打开的文件。</translation>
    </message>
    <message>
        <source>No source file was provided.</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>The selected file location could not be identified.</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Could not create a destination path for the imported world.</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Could not open the containing folder.</source>
        <translation type="unfinished"></translation>
    </message>
</context>
<context>
    <name>AppDirtyIndicator</name>
    <message>
        <source>Unsaved changes</source>
        <translation>未保存的更改</translation>
    </message>
</context>
<context>
    <name>AppLogView</name>
    <message>
        <source>Copy</source>
        <translation>复制</translation>
    </message>
</context>
<context>
    <name>AppSidebar</name>
    <message>
        <source>Collapse sidebar</source>
        <translation>收起侧栏</translation>
    </message>
    <message>
        <source>Dark mode</source>
        <translation>暗色模式</translation>
    </message>
    <message>
        <source>Light mode</source>
        <translation>亮色模式</translation>
    </message>
    <message>
        <source>Black mode</source>
        <translation>纯黑模式</translation>
    </message>
</context>
<context>
    <name>AppTitleBar</name>
    <message>
        <source>Back</source>
        <translation>返回</translation>
    </message>
</context>
<context>
    <name>BlockVolumeController</name>
    <message>
        <source>Could not copy the selected blocks.</source>
        <translation>无法复制选中的方块。</translation>
    </message>
    <message>
        <source>The clipboard does not contain a copied structure.</source>
        <translation>剪贴板中没有已复制的结构。</translation>
    </message>
    <message>
        <source>The clipboard is not available.</source>
        <translation>剪贴板不可用。</translation>
    </message>
    <message>
        <source>Could not import the structure.</source>
        <translation>无法导入结构。</translation>
    </message>
    <message>
        <source>Could not generate the structure data.</source>
        <translation>无法生成结构数据。</translation>
    </message>
    <message>
        <source>Could not export the structure: %1</source>
        <translation>无法导出结构：%1</translation>
    </message>
    <message>
        <source>Could not export GLB.</source>
        <translation>无法导出 GLB。</translation>
    </message>
    <message>
        <source>Could not export GLB: %1</source>
        <translation>无法导出 GLB：%1</translation>
    </message>
    <message>
        <source>Could not read the import structure.</source>
        <translation>无法读取要导入的结构。</translation>
    </message>
    <message>
        <source>Could not read the import structure: %1</source>
        <translation>无法读取要导入的结构：%1</translation>
    </message>
    <message>
        <source>Could not build the block volume.</source>
        <translation>无法生成方块体。</translation>
    </message>
    <message>
        <source>Could not build the block volume: %1</source>
        <translation>无法生成方块体：%1</translation>
    </message>
    <message>
        <source>Could not delete the selected blocks.</source>
        <translation>无法删除选中的方块。</translation>
    </message>
    <message>
        <source>No terrain was found in the current area.</source>
        <translation>当前区域内未找到地形。</translation>
    </message>
    <message>
        <source>The world is not open.</source>
        <translation>世界尚未打开。</translation>
    </message>
    <message>
        <source>Invalid or unsupported mcstructure file.</source>
        <translation>无效或不支持的 mcstructure 文件。</translation>
    </message>
    <message>
        <source>Could not read the structure: %1</source>
        <translation>无法读取结构：%1</translation>
    </message>
</context>
<context>
    <name>BlockVolumeOperator</name>
    <message>
        <source>The structure has an invalid size.</source>
        <translation>结构尺寸无效。</translation>
    </message>
    <message>
        <source>The import range does not cover a valid chunk region.</source>
        <translation>导入范围未覆盖有效的区块区域。</translation>
    </message>
    <message>
        <source>Target chunk (%1, %2) could not be parsed.</source>
        <translation>无法解析目标区块（%1，%2）。</translation>
    </message>
    <message>
        <source>Could not replace a target block column.</source>
        <translation>无法替换目标方块列。</translation>
    </message>
    <message>
        <source>The structure did not change any target blocks.</source>
        <translation>该结构没有改变任何目标方块。</translation>
    </message>
    <message>
        <source>Could not update the in-memory chunk cache.</source>
        <translation>无法更新内存区块缓存。</translation>
    </message>
</context>
<context>
    <name>BrowserVfsBackend</name>
    <message>
        <source>Could not read selected files: %1</source>
        <translation>无法读取所选文件：%1</translation>
    </message>
    <message>
        <source>The file is too large.</source>
        <translation>文件过大。</translation>
    </message>
    <message>
        <source>No file reader was provided.</source>
        <translation>未提供文件读取操作。</translation>
    </message>
    <message>
        <source>The file reader failed.</source>
        <translation>文件读取操作失败。</translation>
    </message>
    <message>
        <source>No file writer was provided.</source>
        <translation>未提供文件写入操作。</translation>
    </message>
    <message>
        <source>The file writer failed.</source>
        <translation>文件写入操作失败。</translation>
    </message>
</context>
<context>
    <name>CLI</name>
    <message>
        <source>Failed to index chunks.</source>
        <translation>建立区块索引失败。</translation>
    </message>
    <message>
        <source>Indexing: %1 keys, %2 chunks</source>
        <translation>正在建立索引：%1 个键，%2 个区块</translation>
    </message>
    <message>
        <source>Export maps from a Bedrock world</source>
        <translation>从基岩版世界导出地图</translation>
    </message>
    <message>
        <source>World directory containing level.dat and db</source>
        <translation>包含 level.dat 和 db 的世界目录</translation>
    </message>
    <message>
        <source>Print live throughput and the final average</source>
        <translation>显示实时速度和最终平均速度</translation>
    </message>
    <message>
        <source>PNG file or output directory</source>
        <translation>PNG 文件或输出目录</translation>
    </message>
    <message>
        <source>Empty output path.</source>
        <translation>输出路径为空。</translation>
    </message>
    <message>
        <source>[benchmark] Wall time (ms): world open=%1, index wait=%2, renderer init=%3</source>
        <translation>[benchmark] Wall time (ms): world open=%1, index wait=%2, renderer init=%3</translation>
    </message>
    <message>
        <source>[benchmark] Bake workers (ms, summed): LevelDB read=%1, decode=%2, other load=%3, terrain bake=%4, chunks=%5</source>
        <translation>[benchmark] Bake workers (ms, summed): LevelDB read=%1, decode=%2, other load=%3, terrain bake=%4, chunks=%5</translation>
    </message>
    <message>
        <source>[benchmark] Render thread (ms): bake wait=%1, draw commands=%2, submit + readback=%3</source>
        <translation>[benchmark] Render thread (ms): bake wait=%1, draw commands=%2, submit + readback=%3</translation>
    </message>
    <message>
        <source>[benchmark] Tiles (ms): combine=%1, queue wait=%2</source>
        <translation>[benchmark] Tiles (ms): combine=%1, queue wait=%2</translation>
    </message>
    <message>
        <source>[benchmark] PNG (ms, summed): encode=%1, file I/O=%2</source>
        <translation>[benchmark] PNG (ms, summed): encode=%1, file I/O=%2</translation>
    </message>
    <message>
        <source>[benchmark] Encoder (ms): waiting for strips=%1</source>
        <translation>[benchmark] Encoder (ms): waiting for strips=%1</translation>
    </message>
    <message>
        <source>Render style JSON file</source>
        <translation>渲染样式 JSON 文件</translation>
    </message>
    <message>
        <source>Space-separated dimension IDs, or -1 for all</source>
        <translation>用空格分隔维度 ID，-1 表示全部维度</translation>
    </message>
    <message>
        <source>Inclusive block corners X1 Z1 X2 Z2</source>
        <translation>矩形的两个对角方块坐标 X1 Z1 X2 Z2，包含边界</translation>
    </message>
    <message>
        <source>Write only the highest zoom level</source>
        <translation>仅写入最高精度的瓦片层</translation>
    </message>
    <message>
        <source>Omit the offline viewer</source>
        <translation>不生成离线地图网页</translation>
    </message>
    <message>
        <source>Use an opaque background</source>
        <translation>使用不透明背景</translation>
    </message>
    <message>
        <source>Tile options require --format tile.</source>
        <translation>瓦片选项需要指定 --format tile。</translation>
    </message>
    <message>
        <source>Area exceeds the supported coordinate range.</source>
        <translation>选区超出支持的坐标范围。</translation>
    </message>
    <message>
        <source>Invalid dimension. Use -1 alone for all dimensions.</source>
        <translation>维度无效。导出全部维度时请单独使用 -1。</translation>
    </message>
    <message>
        <source>[benchmark] Average over %1 s</source>
        <translation>[benchmark] 总耗时 %1 秒，平均速度</translation>
    </message>
    <message>
        <source>[benchmark] %1% · Last %2 s</source>
        <translation>[benchmark] %1% · 最近 %2 秒</translation>
    </message>
    <message>
        <source> · %1 keys/s</source>
        <translation> · %1 个键/秒</translation>
    </message>
    <message>
        <source> · %1 tiles/s · %2 tiles written</source>
        <translation> · %1 张/秒 · 已写入 %2 张瓦片</translation>
    </message>
    <message>
        <source> · %1 MPix/s · %2 pixels rendered</source>
        <translation> · %1 百万像素/秒 · 已渲染 %2 个像素</translation>
    </message>
    <message>
        <source>No dimensions with indexed chunks.</source>
        <translation>没有找到包含已索引区块的维度。</translation>
    </message>
    <message>
        <source>Invalid world directory: %1</source>
        <translation>世界目录无效：%1</translation>
    </message>
    <message>
        <source>Unsafe output file: %1</source>
        <translation>输出文件可能覆盖存档或配置：%1</translation>
    </message>
    <message>
        <source>Cannot initialize the offscreen renderer.</source>
        <translation>无法初始化离屏渲染器。</translation>
    </message>
    <message>
        <source>Map %1/%2 · %3%</source>
        <translation>地图 %1/%2 · %3%</translation>
    </message>
    <message>
        <source> · %1 tiles written</source>
        <translation> · 已写入 %1 张瓦片</translation>
    </message>
    <message>
        <source>Export complete. Output path:</source>
        <translation>导出完成。输出路径如下</translation>
    </message>
</context>
<context>
    <name>ChunkEditService</name>
    <message>
        <source>The world database is not open.</source>
        <translation>世界数据库未打开。</translation>
    </message>
</context>
<context>
    <name>ChunkEditorController</name>
    <message>
        <source>Nether Fortress</source>
        <translation>下界要塞</translation>
    </message>
    <message>
        <source>Swamp Hut</source>
        <translation>沼泽小屋</translation>
    </message>
    <message>
        <source>Ocean Monument</source>
        <translation>海底神殿</translation>
    </message>
    <message>
        <source>Pillager Outpost</source>
        <translation>掠夺者前哨站</translation>
    </message>
    <message>
        <source>Unknown</source>
        <translation>未知</translation>
    </message>
    <message>
        <source>The world is not open.</source>
        <translation>世界尚未打开。</translation>
    </message>
    <message>
        <source>No chunk data was found at this position.</source>
        <translation>此位置未找到区块数据。</translation>
    </message>
    <message>
        <source>%1 to %2</source>
        <translation>%1 至 %2</translation>
    </message>
    <message>
        <source>Entity data is too large to preview.</source>
        <translation>实体数据过大，无法预览。</translation>
    </message>
    <message>
        <source>Block entity data is too large to preview.</source>
        <translation>方块实体数据过大，无法预览。</translation>
    </message>
    <message>
        <source>Pending tick data is too large to preview.</source>
        <translation>计划刻数据过大，无法预览。</translation>
    </message>
    <message>
        <source>Could not read this chunk.</source>
        <translation>无法读取此区块。</translation>
    </message>
    <message>
        <source>Entities</source>
        <translation>实体</translation>
    </message>
    <message>
        <source>Block entities</source>
        <translation>方块实体</translation>
    </message>
    <message>
        <source>Pts</source>
        <translation>计划刻</translation>
    </message>
    <message>
        <source>An entity could not be written to the chunk.</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>The chunk could not be written to the world.</source>
        <translation type="unfinished"></translation>
    </message>
</context>
<context>
    <name>ChunkEditorPanel</name>
    <message>
        <source>Chunk %1, %2</source>
        <translation>区块 %1, %2</translation>
    </message>
    <message>
        <source>Chunk editor</source>
        <translation>区块编辑器</translation>
    </message>
    <message>
        <source>Dimension %1 · Y %2</source>
        <translation>维度 %1 · Y %2</translation>
    </message>
    <message>
        <source>Loading chunk data…</source>
        <translation>正在加载区块数据…</translation>
    </message>
    <message>
        <source>No chunk selected</source>
        <translation>未选择区块</translation>
    </message>
    <message>
        <source>Pts</source>
        <translation>计划刻</translation>
    </message>
    <message>
        <source>Close chunk editor</source>
        <translation>关闭区块编辑器</translation>
    </message>
    <message>
        <source>3D</source>
        <translation>3D</translation>
    </message>
    <message>
        <source>Terrain</source>
        <translation>地形</translation>
    </message>
    <message>
        <source>Entities</source>
        <translation>实体</translation>
    </message>
    <message>
        <source>Block entities</source>
        <translation>方块实体</translation>
    </message>
    <message>
        <source>HSA</source>
        <translation>HSA</translation>
    </message>
    <message>
        <source>Stats</source>
        <translation>统计数据</translation>
    </message>
    <message>
        <source>Discard changes</source>
        <translation>放弃修改</translation>
    </message>
    <message>
        <source>Apply changes</source>
        <translation>应用修改</translation>
    </message>
    <message>
        <source>Failed to apply changes</source>
        <translation>应用修改失败</translation>
    </message>
    <message>
        <source>Changes applied</source>
        <translation>修改已应用</translation>
    </message>
    <message>
        <source>Discard unapplied changes to this chunk? Previously applied changes will be kept.</source>
        <translation>是否放弃当前区块尚未应用的修改？已应用的修改会保留。</translation>
    </message>
    <message>
        <source>Records</source>
        <translation>记录</translation>
    </message>
</context>
<context>
    <name>ChunkStatsPage</name>
    <message>
        <source>Export binary data</source>
        <translation>导出二进制数据</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <source>Size</source>
        <translation>大小</translation>
    </message>
    <message>
        <source>Hash</source>
        <translation>哈希</translation>
    </message>
    <message>
        <source>Actions</source>
        <translation>操作</translation>
    </message>
    <message>
        <source>View binary</source>
        <translation>查看二进制</translation>
    </message>
    <message>
        <source>Export</source>
        <translation>导出</translation>
    </message>
    <message>
        <source>No chunk statistics</source>
        <translation>暂无区块统计数据</translation>
    </message>
</context>
<context>
    <name>ChunkStorage</name>
    <message>
        <source>Could not prepare level.dat data for saving.</source>
        <translation>无法准备 level.dat 保存数据。</translation>
    </message>
    <message>
        <source>Could not save LevelDB data: %1</source>
        <translation>LevelDB 数据保存失败：%1</translation>
    </message>
    <message>
        <source>LevelDB data was saved, but level.dat could not be written to %1: %2</source>
        <translation>LevelDB 数据已保存，但无法将 level.dat 写入 %1：%2</translation>
    </message>
    <message>
        <source>Could not write level.dat to %1: %2</source>
        <translation>无法将 level.dat 写入 %1：%2</translation>
    </message>
</context>
<context>
    <name>ChunkTerrainPage</name>
    <message>
        <source>Copy position</source>
        <translation>复制坐标</translation>
    </message>
    <message>
        <source>Copy block name</source>
        <translation>复制方块名称</translation>
    </message>
    <message>
        <source>Copy block palette</source>
        <translation>复制方块调色板</translation>
    </message>
    <message>
        <source>Copy biome</source>
        <translation>复制生物群系</translation>
    </message>
    <message>
        <source>Y</source>
        <translation>Y</translation>
    </message>
    <message>
        <source>Layer</source>
        <translation>图层</translation>
    </message>
    <message>
        <source>Grid</source>
        <translation>网格</translation>
    </message>
</context>
<context>
    <name>ConfirmDialog</name>
    <message>
        <source>OK</source>
        <translation type="unfinished">确定</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
</context>
<context>
    <name>CustomDimensionDialog</name>
    <message>
        <source>Custom dimension</source>
        <translation>自定义维度</translation>
    </message>
    <message>
        <source>ID: %1</source>
        <translation>ID: %1</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Apply</source>
        <translation>应用</translation>
    </message>
</context>
<context>
    <name>DataKeyTreeModel</name>
    <message>
        <source>load more…</source>
        <translation>加载更多…</translation>
    </message>
</context>
<context>
    <name>DataManagerPage</name>
    <message>
        <source>Copy readable key</source>
        <translation>复制可读键</translation>
    </message>
    <message>
        <source>Copy binary key</source>
        <translation>复制二进制键</translation>
    </message>
    <message>
        <source>Export value…</source>
        <translation>导出值…</translation>
    </message>
    <message>
        <source>Export value</source>
        <translation>导出值</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>LevelDB keys</source>
        <translation>LevelDB 键</translation>
    </message>
    <message>
        <source>Tree</source>
        <translation>树</translation>
    </message>
    <message>
        <source>Search</source>
        <translation>搜索</translation>
    </message>
    <message>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <source>Size</source>
        <translation>大小</translation>
    </message>
    <message>
        <source>No keys</source>
        <translation>没有键</translation>
    </message>
    <message>
        <source>Exact</source>
        <translation>固定</translation>
    </message>
    <message>
        <source>Prefix</source>
        <translation>前缀</translation>
    </message>
    <message>
        <source>String</source>
        <translation>字符串</translation>
    </message>
    <message>
        <source>Byte string</source>
        <translation>字节串</translation>
    </message>
    <message>
        <source>For example: 2B 3A</source>
        <translation>例如：2B 3A</translation>
    </message>
    <message>
        <source>Search key</source>
        <translation>搜索键</translation>
    </message>
    <message>
        <source>Clear search</source>
        <translation>清空搜索</translation>
    </message>
    <message>
        <source>Showing the first %1 results</source>
        <translation>仅显示前 %1 个结果</translation>
    </message>
    <message>
        <source>No matching keys</source>
        <translation>没有匹配的键</translation>
    </message>
    <message>
        <source>Records</source>
        <translation>记录</translation>
    </message>
    <message>
        <source>Select a key</source>
        <translation>选择一个键</translation>
    </message>
    <message>
        <source>Scanning database keys…</source>
        <translation>正在扫描数据库键…</translation>
    </message>
    <message>
        <source>%1 keys scanned</source>
        <translation>已扫描 %1 个键</translation>
    </message>
</context>
<context>
    <name>DataManagerSession</name>
    <message>
        <source>The selected key is unavailable.</source>
        <translation>所选键不可用。</translation>
    </message>
    <message>
        <source>Could not read the selected value.</source>
        <translation>无法读取所选值。</translation>
    </message>
    <message>
        <source>Enter a search value.</source>
        <translation>请输入搜索内容。</translation>
    </message>
    <message>
        <source>Byte input must contain pairs of hexadecimal digits.</source>
        <translation>字节输入必须由成对的十六进制数字组成。</translation>
    </message>
    <message>
        <source>The world database is not open.</source>
        <translation>世界数据库未打开。</translation>
    </message>
    <message>
        <source>The database search failed.</source>
        <translation>数据库搜索失败。</translation>
    </message>
    <message>
        <source>The world database could not be scanned.</source>
        <translation>无法扫描世界数据库。</translation>
    </message>
</context>
<context>
    <name>DocumentIo</name>
    <message>
        <source>The image or destination is invalid.</source>
        <translation>图片或目标位置无效。</translation>
    </message>
    <message>
        <source>Could not write the PNG image.</source>
        <translation>无法写入 PNG 图片。</translation>
    </message>
</context>
<context>
    <name>FileDialogSupport</name>
    <message>
        <source>All files (*)</source>
        <translation>所有文件 (*)</translation>
    </message>
    <message>
        <source>Binary files (*.bin)</source>
        <translation>二进制文件 (*.bin)</translation>
    </message>
    <message>
        <source>GLB models (*.glb)</source>
        <translation>GLB 模型 (*.glb)</translation>
    </message>
    <message>
        <source>Images (*.png *.jpg *.jpeg *.bmp *.webp)</source>
        <translation>图像 (*.png *.jpg *.jpeg *.bmp *.webp)</translation>
    </message>
    <message>
        <source>Log files (*.log *.txt)</source>
        <translation>日志文件 (*.log *.txt)</translation>
    </message>
    <message>
        <source>Minecraft structures (*.mcstructure)</source>
        <translation>Minecraft 结构文件 (*.mcstructure)</translation>
    </message>
    <message>
        <source>Minecraft worlds (*.mcworld)</source>
        <translation>我的世界存档 (*.mcworld)</translation>
    </message>
    <message>
        <source>Minecraft files (*.mcworld *.nbt *.nbts *.mcstructure *.palette)</source>
        <translation>Minecraft 文件 (*.mcworld *.nbt *.nbts *.mcstructure *.palette)</translation>
    </message>
    <message>
        <source>NBT files (*.nbt *.nbts *.mcstructure *.palette)</source>
        <translation>NBT 文件 (*.nbt *.nbts *.mcstructure *.palette)</translation>
    </message>
    <message>
        <source>NBT files (*.nbt *.nbts)</source>
        <translation>NBT 文件 (*.nbt *.nbts)</translation>
    </message>
    <message>
        <source>PNG images (*.png)</source>
        <translation>PNG 图像 (*.png)</translation>
    </message>
    <message>
        <source>BedrockMap regions (*.bchks)</source>
        <translation>BedrockMap 区域 (*.bchks)</translation>
    </message>
</context>
<context>
    <name>FilterPresets</name>
    <message>
        <source>Invalid or unsupported filter preset file.</source>
        <translation>过滤预设文件无效或版本不受支持。</translation>
    </message>
    <message>
        <source>Invalid filter preset.</source>
        <translation>过滤预设无效。</translation>
    </message>
    <message>
        <source>Filter preset not found.</source>
        <translation>未找到过滤预设。</translation>
    </message>
</context>
<context>
    <name>GlobalDataController</name>
    <message>
        <source>%1: %2</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Failed to load global data.</source>
        <translation>加载全局数据失败。</translation>
    </message>
</context>
<context>
    <name>GlobalNbtPage</name>
    <message>
        <source>Records</source>
        <translation>记录</translation>
    </message>
    <message>
        <source>No map image available</source>
        <translation>暂无地图图像</translation>
    </message>
    <message>
        <source>Save image</source>
        <translation>保存图像</translation>
    </message>
    <message>
        <source>Save successful</source>
        <translation>保存成功</translation>
    </message>
    <message>
        <source>Save failed</source>
        <translation>保存失败</translation>
    </message>
    <message>
        <source>Modify image</source>
        <translation>修改图像</translation>
    </message>
    <message>
        <source>Import successful</source>
        <translation>导入成功</translation>
    </message>
    <message>
        <source>Import failed</source>
        <translation>导入失败</translation>
    </message>
    <message>
        <source>Lock map image</source>
        <translation>锁定地图</translation>
    </message>
</context>
<context>
    <name>GlobalStructurePage</name>
    <message>
        <source>Select structures</source>
        <translation>选择结构</translation>
    </message>
    <message>
        <source>Structures</source>
        <translation>结构</translation>
    </message>
</context>
<context>
    <name>GlobalStructureSection</name>
    <message>
        <source>Select a structure to replace.</source>
        <translation>请选择要替换的结构。</translation>
    </message>
    <message>
        <source>Select a structure to export.</source>
        <translation>请选择要导出的结构。</translation>
    </message>
    <message>
        <source>There are no selected structure records to export.</source>
        <translation>没有选中要导出的结构记录。</translation>
    </message>
    <message>
        <source>Cannot write file: %1</source>
        <translation>无法写入文件：%1</translation>
    </message>
</context>
<context>
    <name>HistoryLogDialog</name>
    <message>
        <source>View historical log</source>
        <translation>查看历史日志</translation>
    </message>
    <message>
        <source>Could not open historical log</source>
        <translation>无法打开历史日志</translation>
    </message>
    <message>
        <source>No historical logs</source>
        <translation>没有历史日志</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation type="unfinished">取消</translation>
    </message>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清空</translation>
    </message>
    <message>
        <source>Clear historical logs</source>
        <translation>清空历史日志</translation>
    </message>
    <message>
        <source>Delete all historical logs?</source>
        <translation>删除所有历史日志？</translation>
    </message>
    <message>
        <source>Clear failed</source>
        <translation>清空失败</translation>
    </message>
</context>
<context>
    <name>HsaEditorPage</name>
    <message>
        <source>Add</source>
        <translation>添加</translation>
    </message>
    <message>
        <source>Type</source>
        <translation>类型</translation>
    </message>
    <message>
        <source>Range</source>
        <translation>范围</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation type="unfinished">删除</translation>
    </message>
    <message>
        <source>Edit</source>
        <translation>编辑</translation>
    </message>
    <message>
        <source>Hide HSA</source>
        <translation>隐藏 HSA</translation>
    </message>
    <message>
        <source>Show HSA</source>
        <translation>显示 HSA</translation>
    </message>
    <message>
        <source>Editing</source>
        <translation>编辑中</translation>
    </message>
    <message>
        <source>Delete HSA</source>
        <translation>删除 HSA</translation>
    </message>
    <message>
        <source>No hardcoded spawn areas in this chunk.</source>
        <translation>此区块没有硬编码生成区域。</translation>
    </message>
</context>
<context>
    <name>LogModel</name>
    <message>
        <source>Could not read the historical log: %1</source>
        <translation>无法读取历史日志：%1</translation>
    </message>
    <message>
        <source>Could not read the historical log.</source>
        <translation>无法读取历史日志。</translation>
    </message>
    <message>
        <source>Some log files could not be deleted.</source>
        <translation>部分日志文件无法删除。</translation>
    </message>
    <message>
        <source>The selected log destination is not supported.</source>
        <translation>不支持所选的日志保存位置。</translation>
    </message>
    <message>
        <source>Choose a different file from the active log file.</source>
        <translation>请选择其他文件，不能覆盖当前日志文件。</translation>
    </message>
    <message>
        <source>Could not save logs: %1</source>
        <translation>无法保存日志：%1</translation>
    </message>
</context>
<context>
    <name>LogPage</name>
    <message>
        <source>Export logs</source>
        <translation>导出日志</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>Copy</source>
        <translation>复制</translation>
    </message>
    <message>
        <source>Copy displayed logs</source>
        <translation>复制当前显示的日志</translation>
    </message>
    <message>
        <source>Search logs</source>
        <translation>搜索日志</translation>
    </message>
    <message>
        <source>View historical log</source>
        <translation>查看历史日志</translation>
    </message>
    <message>
        <source>All levels</source>
        <translation>所有级别</translation>
    </message>
    <message>
        <source>Info and above</source>
        <translation>信息及以上</translation>
    </message>
    <message>
        <source>Warnings and above</source>
        <translation>警告及以上</translation>
    </message>
    <message>
        <source>Errors</source>
        <translation>错误</translation>
    </message>
    <message>
        <source>Show prefix</source>
        <translation>显示前缀</translation>
    </message>
    <message>
        <source>Return to current log</source>
        <translation>返回当前日志</translation>
    </message>
    <message>
        <source>Export</source>
        <translation>导出</translation>
    </message>
    <message>
        <source>Export the complete log file</source>
        <translation>导出完整日志文件</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清空</translation>
    </message>
    <message>
        <source>Clear the view; keep the log file</source>
        <translation>清空视图，保留日志文件</translation>
    </message>
    <message>
        <source>No matching logs</source>
        <translation>没有匹配的日志</translation>
    </message>
    <message>
        <source>No logs</source>
        <translation>暂无日志</translation>
    </message>
    <message>
        <source>%1 displayed / %2 retained | %3 older entries omitted</source>
        <translation>显示 %1 条 / 保留 %2 条 | 已省略 %3 条较早日志</translation>
    </message>
</context>
<context>
    <name>Main</name>
    <message>
        <source>BedrockMap</source>
        <translation>BedrockMap</translation>
    </message>
    <message>
        <source>Open world folder</source>
        <translation>打开世界文件夹</translation>
    </message>
    <message>
        <source>Settings saved. Map, rendering and cache settings apply to newly opened sessions. Graphics backend, map diagnostics and entity icon borders require an application restart.</source>
        <translation>设置已保存。地图、渲染和缓存设置将在下次打开会话时生效，渲染后端、地图调试及实体图标边框需要重启应用。</translation>
    </message>
    <message>
        <source>Save active session</source>
        <translation>保存当前会话</translation>
    </message>
    <message>
        <source>Close active session</source>
        <translation>关闭当前会话</translation>
    </message>
    <message>
        <source>Reset all settings to their default values? The reset will not be saved until you click Save.</source>
        <translation>将所有设置恢复为默认值？在点击“保存”之前，重置不会保存。</translation>
    </message>
    <message>
        <source>Reset</source>
        <translation>重置</translation>
    </message>
    <message>
        <source>That drop is not a Bedrock world folder, mcworld archive or mcstructure file.</source>
        <translation>拖入的内容不是基岩版世界文件夹、mcworld 压缩包或 mcstructure 文件。</translation>
    </message>
    <message>
        <source>Open world</source>
        <translation>打开世界</translation>
    </message>
    <message>
        <source>Reset settings</source>
        <translation>重置设置</translation>
    </message>
    <message>
        <source>Reset to defaults, not saved yet</source>
        <translation>已恢复默认值，尚未保存</translation>
    </message>
    <message>
        <source>Copy world to internal storage</source>
        <translation>复制世界到软件内部</translation>
    </message>
    <message>
        <source>This world cannot be edited in place with the current access permissions. Copy it to internal storage and open the copy? Changes will be saved only to the internal copy. Close Minecraft before copying.</source>
        <translation>当前权限不足以原地编辑此世界。是否复制到软件内部并打开副本？修改仅保存在内部副本中。复制前请先关闭 Minecraft。</translation>
    </message>
    <message>
        <source>Copy and open</source>
        <translation>复制并打开</translation>
    </message>
    <message>
        <source>Save settings</source>
        <translation>保存设置</translation>
    </message>
</context>
<context>
    <name>MapBiomeDialog</name>
    <message>
        <source>Set biome</source>
        <translation type="unfinished">设置生物群系</translation>
    </message>
    <message>
        <source>Filter biomes</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation type="unfinished">取消</translation>
    </message>
    <message>
        <source>Apply</source>
        <translation type="unfinished">应用</translation>
    </message>
</context>
<context>
    <name>MapCanvas</name>
    <message>
        <source>Export selected chunks</source>
        <translation>导出所选区块</translation>
    </message>
    <message>
        <source>Import chunks</source>
        <translation>导入区块</translation>
    </message>
    <message>
        <source>Map operation completed</source>
        <translation>地图操作已完成</translation>
    </message>
    <message>
        <source>Map operation failed</source>
        <translation>地图操作失败</translation>
    </message>
    <message>
        <source>Export PNG</source>
        <translation>导出 PNG 图片</translation>
    </message>
    <message>
        <source>Could not start the map export.</source>
        <translation>无法开始地图导出。</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Loading region…</source>
        <translation>正在读取区域……</translation>
    </message>
</context>
<context>
    <name>MapContextMenu</name>
    <message>
        <source>Unselect</source>
        <translation type="unfinished">取消选择</translation>
    </message>
    <message>
        <source>Selection operations</source>
        <translation>选区操作</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation type="unfinished">删除</translation>
    </message>
    <message>
        <source>Delete outside selection</source>
        <translation>删除选区外区块</translation>
    </message>
    <message>
        <source>Create void</source>
        <translation type="unfinished">创建虚空</translation>
    </message>
    <message>
        <source>Set biome</source>
        <translation type="unfinished">设置生物群系</translation>
    </message>
    <message>
        <source>Copy</source>
        <translation type="unfinished">复制</translation>
    </message>
    <message>
        <source>Export</source>
        <translation type="unfinished">导出</translation>
    </message>
    <message>
        <source>Paste selection</source>
        <translation>粘贴选区</translation>
    </message>
    <message>
        <source>Import selection</source>
        <translation>导入选区</translation>
    </message>
    <message>
        <source>Copy info</source>
        <translation type="unfinished">复制信息</translation>
    </message>
    <message>
        <source>Block name</source>
        <translation>方块名称</translation>
    </message>
    <message>
        <source>Biome name</source>
        <translation>生物群系名称</translation>
    </message>
    <message>
        <source>Altitude</source>
        <translation>高度</translation>
    </message>
    <message>
        <source>TP command</source>
        <translation>传送命令</translation>
    </message>
    <message>
        <source>View in 3D</source>
        <translation type="unfinished">在 3D 中查看</translation>
    </message>
    <message>
        <source>Open chunk editor</source>
        <translation type="unfinished">打开区块编辑器</translation>
    </message>
</context>
<context>
    <name>MapController</name>
    <message>
        <source>Exporting PNG…</source>
        <translation>正在导出 PNG 图片…</translation>
    </message>
    <message>
        <source>Deleting selected chunks…</source>
        <translation>正在删除所选区块……</translation>
    </message>
    <message>
        <source>Some selected chunks could not be deleted.</source>
        <translation>部分选中的区块无法删除。</translation>
    </message>
    <message>
        <source>Deleting chunks outside the selection…</source>
        <translation>正在删除选区外的区块…</translation>
    </message>
    <message>
        <source>Some chunks outside the selection could not be deleted.</source>
        <translation>部分选区外的区块无法删除。</translation>
    </message>
    <message>
        <source>Clearing selected chunks…</source>
        <translation>正在清空所选区块……</translation>
    </message>
    <message>
        <source>Some selected chunks could not be cleared.</source>
        <translation>部分选中的区块无法清空。</translation>
    </message>
    <message>
        <source>Applying biome…</source>
        <translation>正在应用生物群系……</translation>
    </message>
    <message>
        <source>Biome applied to %1 chunks. Failed to update %2 chunks.</source>
        <translation>已为 %1 个区块设置生物群系，另有 %2 个区块更新失败。</translation>
    </message>
    <message>
        <source>The clipboard is not available.</source>
        <translation>剪贴板不可用。</translation>
    </message>
    <message>
        <source>Copying selected chunks…</source>
        <translation>正在复制所选区块……</translation>
    </message>
    <message>
        <source>No chunks were found in the selection.</source>
        <translation>选区内没有可复制的区块。</translation>
    </message>
    <message>
        <source>Exporting selected chunks…</source>
        <translation>正在导出所选区块……</translation>
    </message>
    <message>
        <source>The clipboard does not contain any copied chunks.</source>
        <translation>剪贴板中没有已复制的区块数据。</translation>
    </message>
    <message>
        <source>Clipboard</source>
        <translation>剪贴板</translation>
    </message>
    <message>
        <source>Importing chunks…</source>
        <translation>正在导入区块……</translation>
    </message>
    <message>
        <source>Some imported chunks could not be written.</source>
        <translation>部分导入区块未能写入。</translation>
    </message>
    <message>
        <source>The region could not be imported: %1</source>
        <translation>无法导入区域：%1</translation>
    </message>
    <message>
        <source>The region could not be imported.</source>
        <translation>无法导入区域。</translation>
    </message>
</context>
<context>
    <name>MapExportConfig</name>
    <message>
        <source>Missing or invalid setting at %1.</source>
        <translation>%1 处的设置缺失或无效。</translation>
    </message>
    <message>
        <source>Unknown setting at %1.</source>
        <translation>%1 处的设置无法识别。</translation>
    </message>
    <message>
        <source>Expected a JSON style object.</source>
        <translation>渲染样式必须是 JSON 对象。</translation>
    </message>
    <message>
        <source>A local configuration file is required.</source>
        <translation>请使用本地配置文件。</translation>
    </message>
    <message>
        <source>Invalid JSON at byte %1 (%2).</source>
        <translation>JSON 格式错误，字节偏移量为 %1（%2）。</translation>
    </message>
</context>
<context>
    <name>MapExporter</name>
    <message>
        <source>Invalid map export size or resolution.</source>
        <translation>地图导出尺寸或分辨率无效。</translation>
    </message>
    <message>
        <source>Invalid map export settings.</source>
        <translation>地图导出设置无效。</translation>
    </message>
    <message>
        <source>Invalid or duplicate map ID: %1</source>
        <translation>地图 ID 无效或重复：%1</translation>
    </message>
    <message>
        <source>Invalid dimension, layer or projection.</source>
        <translation>维度、图层或投影无效。</translation>
    </message>
    <message>
        <source>Invalid block height.</source>
        <translation>方块高度无效。</translation>
    </message>
    <message>
        <source>No indexed chunks in dimension %1.</source>
        <translation>维度 %1 中没有已索引的区块。</translation>
    </message>
    <message>
        <source>Map exporter or world is unavailable.</source>
        <translation>地图导出器或世界不可用。</translation>
    </message>
    <message>
        <source>Choose a writable local folder for map export.</source>
        <translation>请选择可写的本地文件夹用于导出地图。</translation>
    </message>
</context>
<context>
    <name>MapFilterPanel</name>
    <message>
        <source>Blocks</source>
        <translation>方块</translation>
    </message>
    <message>
        <source>Exclude</source>
        <translation>排除</translation>
    </message>
    <message>
        <source>Preset name</source>
        <translation>预设名称</translation>
    </message>
    <message>
        <source>Save</source>
        <translation>保存</translation>
    </message>
    <message>
        <source>Delete filter preset</source>
        <translation>删除过滤预设</translation>
    </message>
    <message>
        <source>Save filter preset as</source>
        <translation>过滤预设另存为</translation>
    </message>
    <message>
        <source>This name is already in use.</source>
        <translation>此名称已被使用，请换一个名称。</translation>
    </message>
    <message>
        <source>All filter settings, including fixed Y, are shared across worlds.</source>
        <translation>保存所有过滤设置（包括固定高度），供所有存档使用。</translation>
    </message>
    <message>
        <source>Save as</source>
        <translation>另存为</translation>
    </message>
    <message>
        <source>Delete preset %1 from all worlds?</source>
        <translation>确定删除所有存档共享的预设“%1”吗？</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Include</source>
        <translation>包含</translation>
    </message>
    <message>
        <source>Block IDs, separated by spaces or commas</source>
        <translation>方块 ID，用空格或逗号分隔</translation>
    </message>
    <message>
        <source>Biomes</source>
        <translation>生物群系</translation>
    </message>
    <message>
        <source>Biome IDs, separated by spaces or commas</source>
        <translation>生物群系 ID，用空格或逗号分隔</translation>
    </message>
    <message>
        <source>Entities</source>
        <translation>实体</translation>
    </message>
    <message>
        <source>Entity keys, separated by spaces or commas</source>
        <translation>实体键，用空格或逗号分隔</translation>
    </message>
    <message>
        <source>Fixed Y layer</source>
        <translation>固定 Y 层</translation>
    </message>
    <message>
        <source>Reset</source>
        <translation>重置</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Custom</source>
        <translation>自定义</translation>
    </message>
    <message>
        <source>Apply</source>
        <translation>应用</translation>
    </message>
</context>
<context>
    <name>MapImportPlacementOverlay</name>
    <message>
        <source>%1 · %2 chunks · %3 × %4</source>
        <translation>%1 · %2 个区块 · %3 × %4</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation type="unfinished">取消</translation>
    </message>
    <message>
        <source>Import</source>
        <translation type="unfinished">导入</translation>
    </message>
</context>
<context>
    <name>MapItemController</name>
    <message>
        <source>No editable map record is selected.</source>
        <translation>尚未选择可编辑的地图记录。</translation>
    </message>
    <message>
        <source>No map image is available to save.</source>
        <translation>没有可保存的地图图像。</translation>
    </message>
    <message>
        <source>Could not save map image: %1</source>
        <translation>无法保存地图图像：%1</translation>
    </message>
    <message>
        <source>The selected map has no colors byte array.</source>
        <translation>所选地图没有 colors 字节数组。</translation>
    </message>
    <message>
        <source>The selected map has an invalid image size.</source>
        <translation>所选地图的图片尺寸无效。</translation>
    </message>
    <message>
        <source>Could not load map image: %1</source>
        <translation>无法加载地图图像：%1</translation>
    </message>
    <message>
        <source>Could not prepare map image.</source>
        <translation>无法处理地图图像。</translation>
    </message>
    <message>
        <source>Could not update the map record.</source>
        <translation>无法更新地图记录。</translation>
    </message>
</context>
<context>
    <name>MapLayerPanel</name>
    <message>
        <source>Grid</source>
        <translation type="unfinished">网格</translation>
    </message>
    <message>
        <source>Coords</source>
        <translation>坐标</translation>
    </message>
    <message>
        <source>Transparent void</source>
        <translation>透明虚空</translation>
    </message>
    <message>
        <source>Dimension border</source>
        <translation>维度边框</translation>
    </message>
    <message>
        <source>Terrain outline</source>
        <translation>地形边界</translation>
    </message>
    <message>
        <source>Debug panels</source>
        <translation>调试面板</translation>
    </message>
    <message>
        <source>Dimension</source>
        <translation>维度</translation>
    </message>
    <message>
        <source>Overworld</source>
        <translation>主世界</translation>
    </message>
    <message>
        <source>Nether</source>
        <translation>下界</translation>
    </message>
    <message>
        <source>The End</source>
        <translation>末地</translation>
    </message>
    <message>
        <source>Custom</source>
        <translation>自定义</translation>
    </message>
    <message>
        <source>Layer</source>
        <translation>图层</translation>
    </message>
    <message>
        <source>Terrain</source>
        <translation>地形</translation>
    </message>
    <message>
        <source>Biomes</source>
        <translation>生物群系</translation>
    </message>
    <message>
        <source>Cave</source>
        <translation>洞穴</translation>
    </message>
    <message>
        <source>Overlays</source>
        <translation>叠加层</translation>
    </message>
    <message>
        <source>Slime</source>
        <translation>史莱姆</translation>
    </message>
    <message>
        <source>Entities</source>
        <translation>实体</translation>
    </message>
    <message>
        <source>Villages</source>
        <translation>村庄</translation>
    </message>
    <message>
        <source>HSA</source>
        <translation>HSA</translation>
    </message>
    <message>
        <source>Portal</source>
        <translation>传送门</translation>
    </message>
    <message>
        <source>Selection</source>
        <translation>选择</translation>
    </message>
    <message>
        <source>Replace</source>
        <translation>替换</translation>
    </message>
    <message>
        <source>Add</source>
        <translation>添加</translation>
    </message>
    <message>
        <source>Subtract</source>
        <translation>减去</translation>
    </message>
</context>
<context>
    <name>MapRenderDebugPanel</name>
    <message>
        <source>Memory usage: %1 MiB</source>
        <translation type="unfinished">内存占用：%1 MiB</translation>
    </message>
</context>
<context>
    <name>MapScreenshotDialog</name>
    <message>
        <source>Overworld</source>
        <translation>主世界</translation>
    </message>
    <message>
        <source>Nether</source>
        <translation>下界</translation>
    </message>
    <message>
        <source>The End</source>
        <translation>末地</translation>
    </message>
    <message>
        <source>Terrain</source>
        <translation>地形</translation>
    </message>
    <message>
        <source>Biomes</source>
        <translation>生物群系</translation>
    </message>
    <message>
        <source>Cave</source>
        <translation>洞穴</translation>
    </message>
    <message>
        <source>Dimension %1</source>
        <translation>维度 %1</translation>
    </message>
    <message>
        <source>Map export</source>
        <translation>地图导出</translation>
    </message>
    <message>
        <source>Distant chunks can leave large gaps in a single image. Select a smaller area.</source>
        <translation>相距较远的区块会在图片中留下大片空白，建议缩小导出范围。</translation>
    </message>
    <message>
        <source>PNG image</source>
        <translation>PNG 图片</translation>
    </message>
    <message>
        <source>Area</source>
        <translation>导出范围</translation>
    </message>
    <message>
        <source>Current view</source>
        <translation>当前视口</translation>
    </message>
    <message>
        <source>Selection (%1 chunks)</source>
        <translation>选区（%1 个区块）</translation>
    </message>
    <message>
        <source>Entire dimension</source>
        <translation>整个维度</translation>
    </message>
    <message>
        <source>Resolution</source>
        <translation>输出精度</translation>
    </message>
    <message>
        <source>%1 pixels / block</source>
        <translation>%1 像素 / 方块</translation>
    </message>
    <message>
        <source>1 block / pixel</source>
        <translation>1 方块 / 像素</translation>
    </message>
    <message>
        <source>2 blocks / pixel</source>
        <translation>2 方块 / 像素</translation>
    </message>
    <message>
        <source>4 blocks / pixel</source>
        <translation>4 方块 / 像素</translation>
    </message>
    <message>
        <source>8 blocks / pixel</source>
        <translation>8 方块 / 像素</translation>
    </message>
    <message>
        <source>Transparent background for missing chunks</source>
        <translation>未生成区块使用透明背景</translation>
    </message>
    <message>
        <source>Image dimensions exceed the PNG limit. Reduce the area or resolution.</source>
        <translation>图片尺寸超出 PNG 限制，请缩小范围或降低输出精度。</translation>
    </message>
    <message>
        <source>No indexed chunks in this dimension. Enable chunk indexing and reopen the world.</source>
        <translation>该维度没有已索引的区块。请确认已启用区块索引并重新打开世界。</translation>
    </message>
    <message>
        <source>Image too wide. Reduce the area or resolution.</source>
        <translation>图片过宽，请缩小范围或降低输出精度。</translation>
    </message>
    <message>
        <source>Oblique terrain with the current layer and filters. Selected chunks include their full projected height.</source>
        <translation>按当前图层和过滤器导出斜视地形。选中区块会保留完整的投影高度。</translation>
    </message>
    <message>
        <source>One PNG image using the current layer and map filters.</source>
        <translation>使用当前图层和地图筛选设置生成一张 PNG 图片。</translation>
    </message>
    <message>
        <source>%1 × %2 px</source>
        <translation>%1 × %2 像素</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Export</source>
        <translation>导出</translation>
    </message>
</context>
<context>
    <name>Navigation</name>
    <message>
        <source>Welcome</source>
        <translation type="unfinished">欢迎</translation>
    </message>
    <message>
        <source>Open sessions</source>
        <translation type="unfinished">打开的会话</translation>
    </message>
    <message>
        <source>Sessions</source>
        <translation type="unfinished">会话</translation>
    </message>
    <message>
        <source>Tools</source>
        <translation type="unfinished">工具</translation>
    </message>
    <message>
        <source>Settings</source>
        <translation type="unfinished">设置</translation>
    </message>
</context>
<context>
    <name>NbtDocumentActions</name>
    <message>
        <source>No NBT document is open.</source>
        <translation>没有打开的 NBT 文档。</translation>
    </message>
    <message>
        <source>Import NBT file</source>
        <translation>导入 NBT 文件</translation>
    </message>
    <message>
        <source>Import failed</source>
        <translation>导入失败</translation>
    </message>
    <message>
        <source>Import successful</source>
        <translation>导入成功</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>Export current NBT record</source>
        <translation>导出当前 NBT 记录</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清空</translation>
    </message>
    <message>
        <source>Clear failed</source>
        <translation>清空失败</translation>
    </message>
    <message>
        <source>Replace NBT record</source>
        <translation>替换 NBT 记录</translation>
    </message>
    <message>
        <source>Export NBT file</source>
        <translation>导出 NBT 文件</translation>
    </message>
    <message>
        <source>Clear all records</source>
        <translation>清空所有记录</translation>
    </message>
    <message>
        <source>Remove all records from this NBT section? This cannot be undone.</source>
        <translation>从此 NBT 分区中移除所有记录？此操作无法撤销。</translation>
    </message>
</context>
<context>
    <name>NbtDocumentController</name>
    <message>
        <source>No LevelDB key rule is configured for record %1.</source>
        <translation>记录 %1 没有配置 LevelDB 键生成规则。</translation>
    </message>
    <message>
        <source>Cannot generate a LevelDB key for record %1.</source>
        <translation>无法为记录 %1 生成 LevelDB 键，请检查相关 NBT 字段。</translation>
    </message>
    <message>
        <source>Duplicate LevelDB key: %1.</source>
        <translation>LevelDB 键重复：%1。</translation>
    </message>
    <message>
        <source>A single-record section requires exactly one NBT root.</source>
        <translation>单例数据区域只能导入一个 NBT 根节点。</translation>
    </message>
    <message>
        <source>A single-record section already contains a record. Clear it before importing.</source>
        <translation>单例数据区域已包含记录，请先清空再导入。</translation>
    </message>
</context>
<context>
    <name>NbtDocumentView</name>
    <message>
        <source>Records</source>
        <translation>记录</translation>
    </message>
    <message>
        <source>Select records</source>
        <translation>选择记录</translation>
    </message>
    <message>
        <source>Select multiple records</source>
        <translation>选择多条记录</translation>
    </message>
    <message>
        <source>Hex</source>
        <translation>十六进制</translation>
    </message>
    <message>
        <source>Expand all</source>
        <translation>全部展开</translation>
    </message>
    <message>
        <source>Collapse all</source>
        <translation>全部折叠</translation>
    </message>
    <message>
        <source>No records</source>
        <translation>没有记录</translation>
    </message>
    <message>
        <source>Search nodes</source>
        <translation>搜索节点</translation>
    </message>
</context>
<context>
    <name>NbtEditorPage</name>
    <message>
        <source>NBT editor</source>
        <translation>NBT 编辑器</translation>
    </message>
    <message>
        <source>Import an NBT, NBTS, mcstructure or palette file to inspect and edit its tree.</source>
        <translation>导入 NBT、NBTS、mcstructure 或 palette 文件以查看和编辑其树结构。</translation>
    </message>
    <message>
        <source>Import file</source>
        <translation>导入文件</translation>
    </message>
    <message>
        <source>New document</source>
        <translation>新建文档</translation>
    </message>
    <message>
        <source>NBT roots</source>
        <translation>NBT 根节点</translation>
    </message>
</context>
<context>
    <name>NbtEditorSurface</name>
    <message>
        <source>NBT roots</source>
        <translation>NBT 根节点</translation>
    </message>
    <message>
        <source>Clear children</source>
        <translation>清空子项</translation>
    </message>
    <message>
        <source>Remove all children of this tag?</source>
        <translation>移除此标签的所有子项？</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清空</translation>
    </message>
    <message>
        <source>Add child</source>
        <translation>添加子项</translation>
    </message>
    <message>
        <source>Edit</source>
        <translation>编辑</translation>
    </message>
    <message>
        <source>Remove</source>
        <translation>移除</translation>
    </message>
    <message>
        <source>Copy</source>
        <translation>复制</translation>
    </message>
    <message>
        <source>Tag copied</source>
        <translation>已复制标签</translation>
    </message>
    <message>
        <source>Paste</source>
        <translation>粘贴</translation>
    </message>
</context>
<context>
    <name>NbtTagDialog</name>
    <message>
        <source>Add NBT tag</source>
        <translation>添加 NBT 标签</translation>
    </message>
    <message>
        <source>Edit NBT tag</source>
        <translation>编辑 NBT 标签</translation>
    </message>
    <message>
        <source>Key</source>
        <translation>键</translation>
    </message>
    <message>
        <source>Type</source>
        <translation>类型</translation>
    </message>
    <message>
        <source>Value</source>
        <translation>值</translation>
    </message>
    <message>
        <source>Container children are edited in the tree</source>
        <translation>容器子项请在树中编辑</translation>
    </message>
    <message>
        <source>Enter a value; arrays accept spaces or commas</source>
        <translation>输入值；数组可用空格或逗号分隔</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Add</source>
        <translation>添加</translation>
    </message>
    <message>
        <source>Apply</source>
        <translation>应用</translation>
    </message>
    <message>
        <source>Byte</source>
        <translation>字节</translation>
    </message>
    <message>
        <source>Short</source>
        <translation>短整型</translation>
    </message>
    <message>
        <source>Int</source>
        <translation>整数</translation>
    </message>
    <message>
        <source>Long</source>
        <translation>长整型</translation>
    </message>
    <message>
        <source>Float</source>
        <translation>单精度浮点</translation>
    </message>
    <message>
        <source>Double</source>
        <translation>双精度浮点</translation>
    </message>
    <message>
        <source>Byte Array</source>
        <translation>字节数组</translation>
    </message>
    <message>
        <source>String</source>
        <translation>字符串</translation>
    </message>
    <message>
        <source>List</source>
        <translation>列表</translation>
    </message>
    <message>
        <source>Compound</source>
        <translation>复合标签</translation>
    </message>
    <message>
        <source>Int Array</source>
        <translation>整数数组</translation>
    </message>
    <message>
        <source>Long Array</source>
        <translation>长整型数组</translation>
    </message>
</context>
<context>
    <name>NbtTreeModel</name>
    <message>
        <source>The current view is read-only.</source>
        <translation>当前视图为只读。</translation>
    </message>
    <message>
        <source>A tag with this key already exists.</source>
        <translation>已存在同名标签。</translation>
    </message>
    <message>
        <source>Invalid value for this tag type.</source>
        <translation>该标签类型的值无效。</translation>
    </message>
    <message>
        <source>This tag cannot contain children.</source>
        <translation>此标签不能包含子项。</translation>
    </message>
    <message>
        <source>All items in this list must have the same type.</source>
        <translation>此列表中的所有项目必须具有相同类型。</translation>
    </message>
    <message>
        <source>The clipboard is not available.</source>
        <translation>剪贴板不可用。</translation>
    </message>
    <message>
        <source>Failed to write the clipboard.</source>
        <translation>写入剪贴板失败。</translation>
    </message>
    <message>
        <source>Tags can only be pasted into a compound or list.</source>
        <translation>标签只能粘贴到 compound 或 list 中。</translation>
    </message>
    <message>
        <source>The clipboard does not contain a copied NBT tag.</source>
        <translation>剪贴板中没有复制的 NBT 标签。</translation>
    </message>
    <message>
        <source>The clipboard does not contain a valid NBT tag.</source>
        <translation>剪贴板中的 NBT 标签无效。</translation>
    </message>
</context>
<context>
    <name>NotificationStack</name>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <source>×%1</source>
        <translation>×%1</translation>
    </message>
</context>
<context>
    <name>OffscreenRenderer</name>
    <message>
        <source>Some terrain regions could not be read.</source>
        <translation>部分地形区域读取失败。</translation>
    </message>
    <message>
        <source>Failed to render or read back the terrain.</source>
        <translation>地形渲染或图像读回失败。</translation>
    </message>
    <message>
        <source>Could not initialize the offscreen terrain renderer.</source>
        <translation>无法初始化离屏地形渲染器。</translation>
    </message>
</context>
<context>
    <name>OpenWorldPage</name>
    <message>
        <source>Building world coordinate index</source>
        <translation>正在构建世界坐标索引</translation>
    </message>
    <message>
        <source>Opening world</source>
        <translation>正在打开世界</translation>
    </message>
    <message>
        <source>The map will be available when indexing is complete.</source>
        <translation>索引完成后即可使用地图。</translation>
    </message>
    <message>
        <source>Opening LevelDB and preparing the world...</source>
        <translation>正在打开 LevelDB 并准备世界……</translation>
    </message>
    <message>
        <source>Scanned keys: %1   Chunks: %2</source>
        <translation>已扫描键：%1   区块：%2</translation>
    </message>
    <message>
        <source>Please wait...</source>
        <translation>请稍候...</translation>
    </message>
</context>
<context>
    <name>OpenWorldsPage</name>
    <message>
        <source>1 session open</source>
        <translation>已打开 1 个会话</translation>
    </message>
    <message>
        <source>%1 sessions open</source>
        <translation>已打开 %1 个会话</translation>
    </message>
    <message>
        <source>No open sessions</source>
        <translation>没有打开的会话</translation>
    </message>
    <message>
        <source>Open a world or NBT document from the Welcome page.</source>
        <translation>从“欢迎”页面打开世界或 NBT 文档。</translation>
    </message>
</context>
<context>
    <name>PermissionsPage</name>
    <message>
        <source>All files access</source>
        <translation>所有文件访问权限</translation>
    </message>
    <message>
        <source>Allow access to shared storage. Tap the button to request access in Android.</source>
        <translation>允许访问共享存储。点击按钮前往 Android 系统申请权限。</translation>
    </message>
    <message>
        <source>Granted</source>
        <translation>已授权</translation>
    </message>
    <message>
        <source>Not granted</source>
        <translation>未授权</translation>
    </message>
    <message>
        <source>Shizuku service</source>
        <translation>Shizuku 服务</translation>
    </message>
    <message>
        <source>Install and start Shizuku, then return here to request access.</source>
        <translation>请安装并启动 Shizuku，然后返回此页面申请权限。</translation>
    </message>
    <message>
        <source>Update Shizuku to version 11 or later.</source>
        <translation>请将 Shizuku 更新到 11 或更高版本。</translation>
    </message>
    <message>
        <source>Access was permanently denied. Allow this app in Shizuku&apos;s authorized applications.</source>
        <translation>已永久拒绝授权。请在 Shizuku 的已授权应用中允许本应用。</translation>
    </message>
    <message>
        <source>Tap the button to request Shizuku access.</source>
        <translation>点击按钮申请 Shizuku 权限。</translation>
    </message>
    <message>
        <source>Waiting for authorization…</source>
        <translation>等待授权……</translation>
    </message>
    <message>
        <source>Denied</source>
        <translation>已拒绝</translation>
    </message>
    <message>
        <source>Unsupported version</source>
        <translation>版本不支持</translation>
    </message>
    <message>
        <source>Request failed</source>
        <translation>申请失败</translation>
    </message>
    <message>
        <source>Service unavailable</source>
        <translation>服务未连接</translation>
    </message>
    <message>
        <source>What are these permissions for?</source>
        <translation>权限用途说明</translation>
    </message>
    <message>
        <source>All files access: lets the app scan, read and save worlds in shared storage.</source>
        <translation>所有文件访问：用于扫描、读取和保存共享存储中的存档。</translation>
    </message>
    <message>
        <source>Shizuku: provides access to additional world directories through the Shizuku service, depending on Android restrictions and how the service is running.</source>
        <translation>Shizuku：通过 Shizuku 服务访问更多存档目录，实际可访问范围取决于 Android 系统限制和服务的运行方式。</translation>
    </message>
    <message>
        <source>All of these permissions are optional. You can use the app normally without granting them: import worlds or files for editing, then export the results.</source>
        <translation>以上权限均为可选，不申请也能正常使用。你仍然可以通过导入存档或文件进行编辑，再通过导出保存处理结果。</translation>
    </message>
    <message>
        <source>Request access</source>
        <translation>申请权限</translation>
    </message>
</context>
<context>
    <name>RecordListView</name>
    <message>
        <source>Records</source>
        <translation>记录</translation>
    </message>
    <message>
        <source>Select multiple records</source>
        <translation>选择多条记录</translation>
    </message>
    <message>
        <source>No records</source>
        <translation>没有记录</translation>
    </message>
</context>
<context>
    <name>RecordSelectionDialog</name>
    <message>
        <source>Export selected records</source>
        <translation>导出选中的记录</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>Delete selected records</source>
        <translation>删除选中的记录</translation>
    </message>
    <message>
        <source>Delete %1 selected records?</source>
        <translation>删除选中的 %1 条记录？</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Delete failed</source>
        <translation>删除失败</translation>
    </message>
    <message>
        <source>%1 of %2 records selected</source>
        <translation>已选择 %1 / %2 条记录</translation>
    </message>
    <message>
        <source>Select all</source>
        <translation>全选</translation>
    </message>
    <message>
        <source>Invert</source>
        <translation>反选</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Export</source>
        <translation>导出</translation>
    </message>
</context>
<context>
    <name>RecordToolbar</name>
    <message>
        <source>Search</source>
        <translation>搜索</translation>
    </message>
    <message>
        <source>Export all</source>
        <translation>导出全部</translation>
    </message>
    <message>
        <source>Export current</source>
        <translation>导出当前</translation>
    </message>
    <message>
        <source>Add</source>
        <translation>添加</translation>
    </message>
    <message>
        <source>Import</source>
        <translation>导入</translation>
    </message>
    <message>
        <source>Search (regular expression)</source>
        <translation>搜索（正则表达式）</translation>
    </message>
    <message>
        <source>Use plain text search</source>
        <translation>使用普通文本搜索</translation>
    </message>
    <message>
        <source>Use regular expression search</source>
        <translation>使用正则表达式搜索</translation>
    </message>
    <message>
        <source>Show NBT details</source>
        <translation>显示 NBT 详情</translation>
    </message>
    <message>
        <source>Hide NBT details</source>
        <translation>隐藏 NBT 详情</translation>
    </message>
    <message>
        <source>Replace</source>
        <translation>替换</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清空</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Save</source>
        <translation>保存</translation>
    </message>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
</context>
<context>
    <name>RegionBaker</name>
    <message>
        <source>Failed to read an indexed terrain chunk.</source>
        <translation>无法读取已索引的地形区块。</translation>
    </message>
</context>
<context>
    <name>RegionImportController</name>
    <message>
        <source>The region data is empty or invalid.</source>
        <translation>区域数据为空或无效。</translation>
    </message>
    <message>
        <source>The region data could not be loaded: %1</source>
        <translation>无法加载区域数据：%1</translation>
    </message>
    <message>
        <source>The region data could not be loaded.</source>
        <translation>无法加载区域数据。</translation>
    </message>
    <message>
        <source>The region contains invalid chunk coordinates or multiple dimensions.</source>
        <translation>区域包含无效区块坐标或多个维度。</translation>
    </message>
    <message>
        <source>The region file could not be read: %1</source>
        <translation>无法读取区域文件：%1</translation>
    </message>
    <message>
        <source>The region contains duplicate chunks.</source>
        <translation>区域包含重复区块。</translation>
    </message>
    <message>
        <source>The region file could not be loaded: %1</source>
        <translation>无法加载区域文件：%1</translation>
    </message>
    <message>
        <source>The region file could not be loaded.</source>
        <translation>无法加载区域文件。</translation>
    </message>
</context>
<context>
    <name>SessionCloseFlow</name>
    <message>
        <source>Save NBT file</source>
        <translation>保存 NBT 文件</translation>
    </message>
    <message>
        <source>Confirm save</source>
        <translation>确认保存</translation>
    </message>
    <message>
        <source>Save the pending in-memory changes?</source>
        <translation>是否保存当前内存中的更改？</translation>
    </message>
    <message>
        <source>The current chunk has unapplied changes. Apply them and save the world?</source>
        <translation>当前区块有尚未应用的修改，是否一并应用并保存世界？</translation>
    </message>
    <message>
        <source>This world has unsaved changes. Save the world?</source>
        <translation>当前世界存在未保存的修改，是否保存？</translation>
    </message>
    <message>
        <source>Apply and save</source>
        <translation>应用并保存</translation>
    </message>
    <message>
        <source>Unsaved changes</source>
        <translation>未保存的更改</translation>
    </message>
    <message>
        <source>Discard all changes</source>
        <translation>放弃全部修改</translation>
    </message>
    <message>
        <source>Save changes before closing this session?</source>
        <translation>关闭此会话前是否保存更改？</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>There are no changes to save.</source>
        <translation>没有需要保存的更改。</translation>
    </message>
    <message>
        <source>Discard</source>
        <translation>放弃</translation>
    </message>
    <message>
        <source>Saving…</source>
        <translation>正在保存……</translation>
    </message>
    <message>
        <source>Save</source>
        <translation>保存</translation>
    </message>
</context>
<context>
    <name>SessionController</name>
    <message>
        <source>The world is still closing. Try again shortly.</source>
        <translation>世界仍在关闭中，请稍后重试。</translation>
    </message>
    <message>
        <source>Close the other tab for this world first.</source>
        <translation>请先关闭已打开该世界的其他标签页。</translation>
    </message>
    <message>
        <source>World path is not available.</source>
        <translation>世界路径不可用。</translation>
    </message>
    <message>
        <source>Data management: %1</source>
        <translation>数据管理：%1</translation>
    </message>
</context>
<context>
    <name>SessionKindRegistry</name>
    <message>
        <source>Untitled world</source>
        <translation>未命名世界</translation>
    </message>
    <message>
        <source>Untitled NBT document</source>
        <translation>未命名 NBT 文档</translation>
    </message>
    <message>
        <source>Data management</source>
        <translation>数据管理</translation>
    </message>
    <message>
        <source>Untitled structure</source>
        <translation>未命名结构</translation>
    </message>
    <message>
        <source>Untitled</source>
        <translation>未命名</translation>
    </message>
</context>
<context>
    <name>SessionListRow</name>
    <message>
        <source>Close session</source>
        <translation>关闭会话</translation>
    </message>
</context>
<context>
    <name>SettingsPage</name>
    <message>
        <source>Interface</source>
        <translation>界面</translation>
    </message>
    <message>
        <source>Map</source>
        <translation>地图</translation>
    </message>
    <message>
        <source>Cache</source>
        <translation>缓存</translation>
    </message>
    <message>
        <source>Misc</source>
        <translation>杂项</translation>
    </message>
    <message>
        <source>Rendering</source>
        <translation>渲染</translation>
    </message>
    <message>
        <source>Background image</source>
        <translation>背景图片</translation>
    </message>
    <message>
        <source>Save</source>
        <translation type="unfinished">保存</translation>
    </message>
    <message>
        <source>Appearance</source>
        <translation>外观</translation>
    </message>
    <message>
        <source>Theme</source>
        <translation>主题</translation>
    </message>
    <message>
        <source>Light</source>
        <translation>浅色</translation>
    </message>
    <message>
        <source>Dark</source>
        <translation>深色</translation>
    </message>
    <message>
        <source>System</source>
        <translation>跟随系统</translation>
    </message>
    <message>
        <source>Language</source>
        <translation>语言</translation>
    </message>
    <message>
        <source>Chinese</source>
        <translation>中文</translation>
    </message>
    <message>
        <source>English</source>
        <translation>英文</translation>
    </message>
    <message>
        <source>Font size</source>
        <translation>字体大小</translation>
    </message>
    <message>
        <source>Accent color</source>
        <translation>强调色</translation>
    </message>
    <message>
        <source>Image path</source>
        <translation>图片路径</translation>
    </message>
    <message>
        <source>Filter empty map items</source>
        <translation>过滤空地图物品</translation>
    </message>
    <message>
        <source>Secret key</source>
        <translation>密钥</translation>
    </message>
    <message>
        <source>Map view</source>
        <translation>地图视图</translation>
    </message>
    <message>
        <source>Fixed oblique view (preview, browse only)</source>
        <translation>固定斜视（预览，仅浏览）</translation>
    </message>
    <message>
        <source>Backend</source>
        <translation>后端</translation>
    </message>
    <message>
        <source>Shadows and occlusion</source>
        <translation>阴影与环境光遮蔽</translation>
    </message>
    <message>
        <source>Shadow strength</source>
        <translation>阴影强度</translation>
    </message>
    <message>
        <source>Light through gaps under overhangs</source>
        <translation>光线穿过悬空方块下方的空隙</translation>
    </message>
    <message>
        <source>Ambient occlusion</source>
        <translation>环境光遮蔽</translation>
    </message>
    <message>
        <source>Terrain appearance</source>
        <translation>地形外观</translation>
    </message>
    <message>
        <source>Bevel strength</source>
        <translation>倒角强度</translation>
    </message>
    <message>
        <source>Bevel width</source>
        <translation>倒角宽度</translation>
    </message>
    <message>
        <source>Performance</source>
        <translation>性能</translation>
    </message>
    <message>
        <source>Checking...</source>
        <translation>正在检查…</translation>
    </message>
    <message>
        <source>Developers</source>
        <translation>开发者</translation>
    </message>
    <message>
        <source>Contributor</source>
        <translation>贡献者</translation>
    </message>
    <message>
        <source>Afdian</source>
        <translation>爱发电</translation>
    </message>
    <message>
        <source>Support ongoing development</source>
        <translation>支持项目持续开发</translation>
    </message>
    <message>
        <source>Open-source credits</source>
        <translation>开源致谢</translation>
    </message>
    <message>
        <source>Don&apos;t check for updates on startup</source>
        <translation>启动时不自动检查更新</translation>
    </message>
    <message>
        <source>Support</source>
        <translation>支持</translation>
    </message>
    <message>
        <source>Star BedrockMap on GitHub</source>
        <translation>在 GitHub 上点亮 Star</translation>
    </message>
    <message>
        <source>Component</source>
        <translation>组件</translation>
    </message>
    <message>
        <source>License</source>
        <translation>开源协议</translation>
    </message>
    <message>
        <source>Zoom and appearance</source>
        <translation>缩放与外观</translation>
    </message>
    <message>
        <source>Automatic</source>
        <translation>自动</translation>
    </message>
    <message>
        <source>OpenGL ES</source>
        <translation>OpenGL ES</translation>
    </message>
    <message>
        <source>Vulkan</source>
        <translation>Vulkan</translation>
    </message>
    <message>
        <source>Direct3D 11</source>
        <translation>Direct3D 11</translation>
    </message>
    <message>
        <source>OpenGL</source>
        <translation>OpenGL</translation>
    </message>
    <message>
        <source>Collapse sidebar on startup</source>
        <translation>启动时默认折叠侧边栏</translation>
    </message>
    <message>
        <source>Minimum scale</source>
        <translation>最小缩放</translation>
    </message>
    <message>
        <source>Maximum scale</source>
        <translation>最大缩放</translation>
    </message>
    <message>
        <source>Pan inertia</source>
        <translation>平移惯性</translation>
    </message>
    <message>
        <source>Grid color</source>
        <translation>网格颜色</translation>
    </message>
    <message>
        <source>Show debug panel button</source>
        <translation>显示调试面板按钮</translation>
    </message>
    <message>
        <source>Public domain</source>
        <translation>公有领域</translation>
    </message>
    <message>
        <source>World origin</source>
        <translation>主世界坐标原点</translation>
    </message>
    <message>
        <source>World spawn</source>
        <translation>世界出生点</translation>
    </message>
    <message>
        <source>Local player</source>
        <translation>本地玩家</translation>
    </message>
    <message>
        <source>Choose background image</source>
        <translation>选择背景图片</translation>
    </message>
    <message>
        <source>Black</source>
        <translation>纯黑</translation>
    </message>
    <message>
        <source>No image</source>
        <translation>未选择图片</translation>
    </message>
    <message>
        <source>Choose</source>
        <translation>选择</translation>
    </message>
    <message>
        <source>Clear background image</source>
        <translation>清除背景图片</translation>
    </message>
    <message>
        <source>Opacity</source>
        <translation>不透明度</translation>
    </message>
    <message>
        <source>Initial view</source>
        <translation>初始视图</translation>
    </message>
    <message>
        <source>Initial map position</source>
        <translation>初始地图位置</translation>
    </message>
    <message>
        <source>Show status bar</source>
        <translation>显示状态栏</translation>
    </message>
    <message>
        <source>Show map crosshair</source>
        <translation>显示地图准心</translation>
    </message>
    <message>
        <source>Selection color</source>
        <translation>选区颜色</translation>
    </message>
    <message>
        <source>Empty tile colors</source>
        <translation>空白瓦片颜色</translation>
    </message>
    <message>
        <source>Actors</source>
        <translation>实体</translation>
    </message>
    <message>
        <source>Actor style</source>
        <translation>实体样式</translation>
    </message>
    <message>
        <source>Individual</source>
        <translation>单独</translation>
    </message>
    <message>
        <source>Consolidated</source>
        <translation>合并</translation>
    </message>
    <message>
        <source>Border width</source>
        <translation>边框宽度</translation>
    </message>
    <message>
        <source>Border color</source>
        <translation>边框颜色</translation>
    </message>
    <message>
        <source>3D view editor</source>
        <translation>3D视图编辑器</translation>
    </message>
    <message>
        <source>Editor color</source>
        <translation>编辑器颜色</translation>
    </message>
    <message>
        <source>Editor width</source>
        <translation>编辑器宽度</translation>
    </message>
    <message>
        <source>Voxel selection color</source>
        <translation>体素选择颜色</translation>
    </message>
    <message>
        <source>Caches</source>
        <translation>缓存</translation>
    </message>
    <message>
        <source>Region cache size</source>
        <translation>区域缓存大小</translation>
    </message>
    <message>
        <source>Empty region cache size</source>
        <translation>空区域缓存大小</translation>
    </message>
    <message>
        <source>Background threads</source>
        <translation>后台线程</translation>
    </message>
    <message>
        <source>World data</source>
        <translation>世界数据</translation>
    </message>
    <message>
        <source>Load global data</source>
        <translation>加载全局数据</translation>
    </message>
    <message>
        <source>Maximum global data entries</source>
        <translation>全局数据最大条目数</translation>
    </message>
    <message>
        <source>Preload chunk coordinates</source>
        <translation>预加载区块坐标</translation>
    </message>
    <message>
        <source>LevelDB XOR</source>
        <translation>LevelDB XOR</translation>
    </message>
    <message>
        <source>Mode</source>
        <translation>模式</translation>
    </message>
    <message>
        <source>Disabled</source>
        <translation>禁用</translation>
    </message>
    <message>
        <source>Enabled</source>
        <translation>启用</translation>
    </message>
    <message>
        <source>Auto detect</source>
        <translation>自动检测</translation>
    </message>
    <message>
        <source>Startup</source>
        <translation>启动</translation>
    </message>
    <message>
        <source>AO quality</source>
        <translation>AO 质量</translation>
    </message>
    <message>
        <source>Low</source>
        <translation>低</translation>
    </message>
    <message>
        <source>Medium</source>
        <translation>中</translation>
    </message>
    <message>
        <source>High</source>
        <translation>高</translation>
    </message>
    <message>
        <source>Application information</source>
        <translation>应用信息</translation>
    </message>
    <message>
        <source>Check for updates</source>
        <translation>检查更新</translation>
    </message>
    <message>
        <source>Scan LeviLauncher paths</source>
        <translation>扫描 LeviLauncher 路径</translation>
    </message>
    <message>
        <source>Graphics backend</source>
        <translation>图形后端</translation>
    </message>
    <message>
        <source>Saturation</source>
        <translation>饱和度</translation>
    </message>
    <message>
        <source>Brightness</source>
        <translation>亮度</translation>
    </message>
    <message>
        <source>Biome blend blocks</source>
        <translation>生物群系混合距离（方块）</translation>
    </message>
    <message>
        <source>Shadow precision</source>
        <translation>阴影精度</translation>
    </message>
    <message>
        <source>High-detail terrain cache</source>
        <translation>高细节地形缓存</translation>
    </message>
    <message>
        <source>Keep full-resolution terrain and shading further out when zooming. Raises terrain tile arrays from about 96 MiB to 256 MiB and builds more tiles.</source>
        <translation>缩小时更久地保持全分辨率地形与光影效果。地形瓦片纹理数组会从约 96 MiB 提升到 256 MiB，并会生成更多瓦片。</translation>
    </message>
    <message>
        <source>Tile snapshot cache (MiB)</source>
        <translation>瓦片快照缓存（MiB）</translation>
    </message>
    <message>
        <source>Grass height shading</source>
        <translation>草地高度着色</translation>
    </message>
    <message>
        <source>Base height</source>
        <translation>基础高度</translation>
    </message>
    <message>
        <source>Range</source>
        <translation>范围</translation>
    </message>
    <message>
        <source>Marker color</source>
        <translation>标记颜色</translation>
    </message>
</context>
<context>
    <name>SettingsViewModel</name>
    <message>
        <source>Could not import the background image: %1</source>
        <translation>无法导入背景图片：%1</translation>
    </message>
    <message>
        <source>Enter an absolute folder path.</source>
        <translation>请输入文件夹的绝对路径。</translation>
    </message>
    <message>
        <source>This folder is already a built-in scan source.</source>
        <translation>此目录已是内置扫描来源。</translation>
    </message>
    <message>
        <source>This path points to a file. Choose a folder.</source>
        <translation>此路径指向文件，请选择文件夹。</translation>
    </message>
    <message>
        <source>Could not validate the folder path.</source>
        <translation>无法检查目录路径。</translation>
    </message>
    <message>
        <source>This folder is no longer in the list.</source>
        <translation>此目录已从列表中移除。</translation>
    </message>
    <message>
        <source>This folder is already in the list.</source>
        <translation>此目录已在列表中。</translation>
    </message>
</context>
<context>
    <name>ShortcutsPage</name>
    <message>
        <source>Open world</source>
        <translation>打开世界</translation>
    </message>
    <message>
        <source>Open file</source>
        <translation>打开文件</translation>
    </message>
    <message>
        <source>New NBT document</source>
        <translation>新建 NBT 文档</translation>
    </message>
    <message>
        <source>Save active document</source>
        <translation>保存当前文档</translation>
    </message>
    <message>
        <source>Close active session</source>
        <translation>关闭当前会话</translation>
    </message>
    <message>
        <source>Exit BedrockMap</source>
        <translation>退出 BedrockMap</translation>
    </message>
    <message>
        <source>Open settings</source>
        <translation>打开设置</translation>
    </message>
    <message>
        <source>Toggle grid</source>
        <translation>切换网格</translation>
    </message>
    <message>
        <source>Toggle coordinates</source>
        <translation>切换坐标</translation>
    </message>
    <message>
        <source>Overworld</source>
        <translation>主世界</translation>
    </message>
    <message>
        <source>Nether</source>
        <translation>下界</translation>
    </message>
    <message>
        <source>The End</source>
        <translation>末地</translation>
    </message>
    <message>
        <source>Custom dimension</source>
        <translation>自定义维度</translation>
    </message>
    <message>
        <source>Terrain layer</source>
        <translation>地形图层</translation>
    </message>
    <message>
        <source>Biome layer</source>
        <translation>生物群系图层</translation>
    </message>
    <message>
        <source>Toggle slime chunks</source>
        <translation>切换史莱姆区块</translation>
    </message>
    <message>
        <source>Toggle entities</source>
        <translation>切换实体</translation>
    </message>
    <message>
        <source>Toggle villages</source>
        <translation>切换村庄</translation>
    </message>
    <message>
        <source>Toggle HSA</source>
        <translation>切换 HSA</translation>
    </message>
    <message>
        <source>Toggle transparent void</source>
        <translation>切换透明虚空</translation>
    </message>
    <message>
        <source>Toggle map filters</source>
        <translation>切换地图过滤器</translation>
    </message>
    <message>
        <source>Toggle debug panels</source>
        <translation>切换调试面板</translation>
    </message>
    <message>
        <source>Replace selection mode</source>
        <translation>替换选择模式</translation>
    </message>
    <message>
        <source>Add selection mode</source>
        <translation>添加选择模式</translation>
    </message>
    <message>
        <source>Subtract selection mode</source>
        <translation>减去选择模式</translation>
    </message>
    <message>
        <source>Clear selection</source>
        <translation>清除选区</translation>
    </message>
    <message>
        <source>Copy selected chunks</source>
        <translation>复制所选区块</translation>
    </message>
    <message>
        <source>Paste chunks</source>
        <translation>粘贴区块</translation>
    </message>
    <message>
        <source>Export selected chunks</source>
        <translation>导出所选区块</translation>
    </message>
    <message>
        <source>Import chunks</source>
        <translation>导入区块</translation>
    </message>
    <message>
        <source>Delete selected chunks</source>
        <translation>删除所选区块</translation>
    </message>
    <message>
        <source>Clear selected chunks</source>
        <translation>清空所选区块</translation>
    </message>
    <message>
        <source>Edit selection biome</source>
        <translation>编辑选区的生物群系</translation>
    </message>
    <message>
        <source>Open map export</source>
        <translation>打开地图导出面板</translation>
    </message>
    <message>
        <source>Open 3D view</source>
        <translation>打开 3D 视图</translation>
    </message>
    <message>
        <source>Go to coordinates</source>
        <translation>跳转到坐标</translation>
    </message>
    <message>
        <source>Reset camera</source>
        <translation>重置相机</translation>
    </message>
    <message>
        <source>Face front</source>
        <translation>正面对准</translation>
    </message>
    <message>
        <source>Toggle orthographic projection</source>
        <translation>切换正交投影</translation>
    </message>
    <message>
        <source>Toggle axes</source>
        <translation>切换坐标轴</translation>
    </message>
    <message>
        <source>Toggle rotation lock</source>
        <translation>切换旋转锁定</translation>
    </message>
    <message>
        <source>Toggle selection</source>
        <translation>切换选择</translation>
    </message>
    <message>
        <source>Toggle selection move mode</source>
        <translation>切换选区移动模式</translation>
    </message>
    <message>
        <source>Available shortcuts for the current Qt Quick interface.</source>
        <translation>当前 Qt Quick 界面可用的快捷键。</translation>
    </message>
    <message>
        <source>Global</source>
        <translation>全局</translation>
    </message>
    <message>
        <source>Map view</source>
        <translation>地图视图</translation>
    </message>
    <message>
        <source>Selection and chunks</source>
        <translation>选区与区块</translation>
    </message>
    <message>
        <source>3D view</source>
        <translation>3D 视图</translation>
    </message>
</context>
<context>
    <name>StartupNoticeDialog</name>
    <message>
        <source>Before you start</source>
        <translation>首次使用须知</translation>
    </message>
    <message>
        <source>Editing worlds carries a risk of data loss or corruption. The developer accepts no responsibility for any resulting world damage or data loss. Back up important worlds before use and keep your backups up to date.</source>
        <translation>编辑存档可能造成数据丢失或损坏。开发者不对使用本软件导致的任何存档损坏或数据丢失承担责任。使用前请备份重要存档，并及时更新备份。</translation>
    </message>
    <message>
        <source>Due to Android&apos;s storage restrictions, access to shared storage requires the All files access permission. Open Tools &gt; Permissions in this app and request it manually, then enable it in system settings.</source>
        <translation>受 Android 存储限制，访问共享存储需要“所有文件访问”权限。请前往应用内的“工具 → 权限管理”手动申请，并在系统设置中授权。</translation>
    </message>
    <message>
        <source>BedrockMap is an independent, unofficial tool. It is not affiliated with, endorsed by, or associated with Mojang or Minecraft.</source>
        <translation>BedrockMap 是独立开发的非官方工具，与 Mojang 及 Minecraft 无任何隶属、授权或关联关系，亦未获得其认可或背书。</translation>
    </message>
    <message>
        <source>I understand</source>
        <translation>我已了解</translation>
    </message>
</context>
<context>
    <name>StructureDocumentActions</name>
    <message>
        <source>Import structure</source>
        <translation>导入结构</translation>
    </message>
    <message>
        <source>Import failed</source>
        <translation>导入失败</translation>
    </message>
    <message>
        <source>Import successful</source>
        <translation>导入成功</translation>
    </message>
    <message>
        <source>Replace structure</source>
        <translation>替换结构</translation>
    </message>
    <message>
        <source>Export current structure</source>
        <translation>导出当前结构</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>Delete structure</source>
        <translation>删除结构</translation>
    </message>
    <message>
        <source>Delete the selected structure? This cannot be undone after saving.</source>
        <translation>删除所选结构吗？保存后无法撤销。</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Delete failed</source>
        <translation>删除失败</translation>
    </message>
</context>
<context>
    <name>TerrainQuickItem</name>
    <message>
        <source>
AO %1 | Shadows %2 | Bevel %3</source>
        <translation>
AO %1 | 阴影 %2 | 倒角 %3</translation>
    </message>
</context>
<context>
    <name>TileWriter</name>
    <message>
        <source>The offline map viewer is missing.</source>
        <translation>缺少离线地图查看器。</translation>
    </message>
    <message>
        <source>Could not allocate a map tile.</source>
        <translation>无法为地图瓦片分配内存。</translation>
    </message>
    <message>
        <source>Could not encode or write the map tile.</source>
        <translation>无法编码或写入地图瓦片。</translation>
    </message>
</context>
<context>
    <name>ToolsPage</name>
    <message>
        <source>Permissions</source>
        <translation>权限管理</translation>
    </message>
    <message>
        <source>Manage storage access and privileged services</source>
        <translation>管理存储访问权限和特权服务</translation>
    </message>
    <message>
        <source>Manage the folders scanned for worlds</source>
        <translation>管理用于扫描世界的目录</translation>
    </message>
    <message>
        <source>Keyboard shortcuts</source>
        <translation>键盘快捷键</translation>
    </message>
    <message>
        <source>Open the online BedrockMap guide (continuously updated)</source>
        <translation>在浏览器中打开 BedrockMap 在线指南（持续更新中）</translation>
    </message>
    <message>
        <source>Open user data directory</source>
        <translation>打开用户数据目录</translation>
    </message>
    <message>
        <source>Open the application configuration and data directory</source>
        <translation>打开应用配置和数据目录</translation>
    </message>
    <message>
        <source>Logs</source>
        <translation>日志</translation>
    </message>
    <message>
        <source>Tools</source>
        <translation>工具</translation>
    </message>
    <message>
        <source>World scan folders</source>
        <translation>世界扫描目录</translation>
    </message>
    <message>
        <source>View shortcuts for the application, map and 3D view</source>
        <translation>查看应用、地图和 3D 视图的快捷键</translation>
    </message>
    <message>
        <source>Tutorial</source>
        <translation>教程</translation>
    </message>
    <message>
        <source>Show logs</source>
        <translation>显示日志</translation>
    </message>
    <message>
        <source>Inspect application events and diagnostics</source>
        <translation>查看应用事件和诊断信息</translation>
    </message>
</context>
<context>
    <name>UpdateChecker</name>
    <message>
        <source>Unable to check for updates.</source>
        <translation>无法检查更新。</translation>
    </message>
    <message>
        <source>updateChecker.parseFailed</source>
        <translation>无法解析更新数据</translation>
    </message>
    <message>
        <source>updateChecker.invalidVersion</source>
        <translation>无法比较版本号</translation>
    </message>
</context>
<context>
    <name>UpdateDialog</name>
    <message>
        <source>Update available</source>
        <translation>发现新版本</translation>
    </message>
    <message>
        <source>New version: %1
Current version: %2</source>
        <translation>新版本：%1
当前版本：%2</translation>
    </message>
    <message>
        <source>No release notes provided.</source>
        <translation>暂无更新日志。</translation>
    </message>
    <message>
        <source>Later</source>
        <translation>稍后</translation>
    </message>
    <message>
        <source>Download</source>
        <translation>下载</translation>
    </message>
</context>
<context>
    <name>Vfs</name>
    <message>
        <source>The URI is not a content document.</source>
        <translation>该 URI 不是内容文档。</translation>
    </message>
    <message>
        <source>No file writer was provided.</source>
        <translation>未提供文件写入操作。</translation>
    </message>
    <message>
        <source>The file writer failed.</source>
        <translation>文件写入操作失败。</translation>
    </message>
    <message>
        <source>The local file path is invalid.</source>
        <translation>本地文件路径无效。</translation>
    </message>
    <message>
        <source>Recursive removal is not supported here.</source>
        <translation>此处不支持递归删除。</translation>
    </message>
    <message>
        <source>This operation is not supported for this location.</source>
        <translation>此位置不支持该操作。</translation>
    </message>
    <message>
        <source>Cannot move files between storage locations.</source>
        <translation>无法在不同存储位置之间移动文件。</translation>
    </message>
    <message>
        <source>Directory nesting is too deep.</source>
        <translation type="unfinished">目录嵌套过深。</translation>
    </message>
    <message>
        <source>Invalid file name: %1</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>The file is too large.</source>
        <translation>文件过大。</translation>
    </message>
    <message>
        <source>No file reader was provided.</source>
        <translation>未提供文件读取操作。</translation>
    </message>
    <message>
        <source>Directory copy is not supported for this URI.</source>
        <translation>此 URI 不支持复制目录。</translation>
    </message>
    <message>
        <source>Could not create the destination directory.</source>
        <translation>无法创建目标目录。</translation>
    </message>
    <message>
        <source>Directory unavailable.</source>
        <translation>目录不可用。</translation>
    </message>
    <message>
        <source>Could not create directory: %1</source>
        <translation>无法创建目录：%1</translation>
    </message>
    <message>
        <source>Could not remove directory: %1</source>
        <translation>无法删除目录：%1</translation>
    </message>
    <message>
        <source>Could not remove %1 (error %2).</source>
        <translation>无法删除 %1（错误 %2）。</translation>
    </message>
    <message>
        <source>Could not rename %1 (error %2).</source>
        <translation>无法重命名 %1（错误 %2）。</translation>
    </message>
    <message>
        <source>Could not open %1.</source>
        <translation>无法打开 %1。</translation>
    </message>
    <message>
        <source>The Android activity is unavailable.</source>
        <translation type="unfinished">Android 活动不可用。</translation>
    </message>
    <message>
        <source>Cannot access the selected Android folder.</source>
        <translation type="unfinished">无法访问所选 Android 文件夹。</translation>
    </message>
    <message>
        <source>The selected tree is a directory, not a document.</source>
        <translation>所选目录树是文件夹，不是文档。</translation>
    </message>
    <message>
        <source>The selected document is unavailable.</source>
        <translation>所选文档不可用。</translation>
    </message>
    <message>
        <source>SAF directories are read-only.</source>
        <translation>SAF 文件夹为只读。</translation>
    </message>
    <message>
        <source>Cannot copy directories between these storage locations.</source>
        <translation>无法在这些存储位置之间复制目录。</translation>
    </message>
    <message>
        <source>Invalid tree metadata.</source>
        <translation>目录树元数据无效。</translation>
    </message>
    <message>
        <source>Invalid directory listing.</source>
        <translation>目录列表无效。</translation>
    </message>
</context>
<context>
    <name>VoxelMesh</name>
    <message>
        <source>Export path is empty.</source>
        <translation>导出路径为空。</translation>
    </message>
    <message>
        <source>The selected range has no visible voxel faces.</source>
        <translation>选中范围内没有可见体素面。</translation>
    </message>
</context>
<context>
    <name>VoxelOverviewPanel</name>
    <message>
        <source>Current area · 3D</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Close 3D view</source>
        <translation type="unfinished"></translation>
    </message>
</context>
<context>
    <name>VoxelPreview</name>
    <message>
        <source>Copy failed</source>
        <translation>复制失败</translation>
    </message>
    <message>
        <source>Structure copied.</source>
        <translation>结构已复制。</translation>
    </message>
    <message>
        <source>Import failed</source>
        <translation>导入失败</translation>
    </message>
    <message>
        <source>Import structure</source>
        <translation>导入结构</translation>
    </message>
    <message>
        <source>Delete failed</source>
        <translation>删除失败</translation>
    </message>
    <message>
        <source>Could not copy the selected blocks.</source>
        <translation>无法复制选中的方块。</translation>
    </message>
    <message>
        <source>Import successful</source>
        <translation>导入成功</translation>
    </message>
    <message>
        <source>Hide controls panel</source>
        <translation>隐藏操作面板</translation>
    </message>
    <message>
        <source>Show controls panel</source>
        <translation>显示操作面板</translation>
    </message>
    <message>
        <source>Model</source>
        <translation>模型</translation>
    </message>
    <message>
        <source>Compress mesh</source>
        <translation>压缩网格</translation>
    </message>
    <message>
        <source>Importing the structure. Please wait…</source>
        <translation>正在导入结构，请稍后…</translation>
    </message>
    <message>
        <source>%1% · Do not perform other operations.</source>
        <translation>%1% · 请勿进行其他操作。</translation>
    </message>
    <message>
        <source>Export structure</source>
        <translation>导出结构</translation>
    </message>
    <message>
        <source>Exporting…</source>
        <translation>正在导出…</translation>
    </message>
    <message>
        <source>Export failed</source>
        <translation>导出失败</translation>
    </message>
    <message>
        <source>Export successful</source>
        <translation>导出成功</translation>
    </message>
    <message>
        <source>Export GLB</source>
        <translation>导出 GLB</translation>
    </message>
</context>
<context>
    <name>VoxelSelectionSection</name>
    <message>
        <source>Maximum (exclusive)</source>
        <translation>最大坐标（不含）</translation>
    </message>
    <message>
        <source>Minimum</source>
        <translation>最小坐标</translation>
    </message>
    <message>
        <source>Selection</source>
        <translation>选区</translation>
    </message>
    <message>
        <source>Enable selection</source>
        <translation>启用选区</translation>
    </message>
    <message>
        <source>Move selection</source>
        <translation>移动选区</translation>
    </message>
    <message>
        <source>Start</source>
        <translation>起始</translation>
    </message>
    <message>
        <source>End</source>
        <translation>结束</translation>
    </message>
</context>
<context>
    <name>VoxelStructureSection</name>
    <message>
        <source>Structure</source>
        <translation>结构</translation>
    </message>
    <message>
        <source>Importing…</source>
        <translation>正在导入…</translation>
    </message>
    <message>
        <source>Import</source>
        <translation type="unfinished">导入</translation>
    </message>
    <message>
        <source>Exporting…</source>
        <translation>正在导出…</translation>
    </message>
    <message>
        <source>Applies to all structure operations.</source>
        <translation>适用于所有结构操作。</translation>
    </message>
    <message>
        <source>Advanced options</source>
        <translation>高级选项</translation>
    </message>
    <message>
        <source>Include air when exporting</source>
        <translation>导出时包含空气</translation>
    </message>
    <message>
        <source>Include structure void when exporting</source>
        <translation>导出时包含结构空位</translation>
    </message>
    <message>
        <source>Use new format when exporting</source>
        <translation>使用新版格式导出</translation>
    </message>
    <message>
        <source>Export</source>
        <translation type="unfinished">导出</translation>
    </message>
    <message>
        <source>Copying…</source>
        <translation>正在复制…</translation>
    </message>
    <message>
        <source>Copy</source>
        <translation>复制</translation>
    </message>
    <message>
        <source>Replace non-air blocks when importing</source>
        <translation>导入时替换非空气方块</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation type="unfinished">删除</translation>
    </message>
    <message>
        <source>Paste</source>
        <translation>粘贴</translation>
    </message>
    <message>
        <source>Include entities</source>
        <translation>包含实体</translation>
    </message>
    <message>
        <source>Deleting…</source>
        <translation>正在删除…</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation type="unfinished">取消</translation>
    </message>
    <message>
        <source>Confirm import</source>
        <translation>确认导入</translation>
    </message>
</context>
<context>
    <name>VoxelView</name>
    <message>
        <source>Building voxel terrain… %1%</source>
        <translation>正在构建体素地形… %1%</translation>
    </message>
    <message>
        <source>Building voxel terrain…</source>
        <translation>正在构建体素地形…</translation>
    </message>
    <message>
        <source>Origin: %1, %2, %3</source>
        <translation>起点：%1, %2, %3</translation>
    </message>
    <message>
        <source>Size: %1 × %2 × %3</source>
        <translation>尺寸：%1 × %2 × %3</translation>
    </message>
    <message>
        <source>No terrain loaded.</source>
        <translation>尚未加载体素数据。</translation>
    </message>
</context>
<context>
    <name>VoxelViewportOverlay</name>
    <message>
        <source>Show direction controls</source>
        <translation>显示方向控制器</translation>
    </message>
    <message>
        <source>Reset view</source>
        <translation>重置视角</translation>
    </message>
    <message>
        <source>View settings</source>
        <translation>视角设置</translation>
    </message>
    <message>
        <source>Rotate up</source>
        <translation>向上旋转</translation>
    </message>
    <message>
        <source>Rotate left</source>
        <translation>向左旋转</translation>
    </message>
    <message>
        <source>Face front</source>
        <translation>正面对准</translation>
    </message>
    <message>
        <source>Rotate right</source>
        <translation>向右旋转</translation>
    </message>
    <message>
        <source>Rotate down</source>
        <translation>向下旋转</translation>
    </message>
    <message>
        <source>Orthographic projection</source>
        <translation>正交投影</translation>
    </message>
    <message>
        <source>Lock rotation</source>
        <translation>锁定旋转</translation>
    </message>
    <message>
        <source>Show axes</source>
        <translation>显示坐标轴</translation>
    </message>
</context>
<context>
    <name>WorkspaceSidebar</name>
    <message>
        <source>Saving…</source>
        <translation>正在保存……</translation>
    </message>
    <message>
        <source>Save world</source>
        <translation>保存世界</translation>
    </message>
    <message>
        <source>Close world</source>
        <translation>关闭世界</translation>
    </message>
</context>
<context>
    <name>WorldCard</name>
    <message>
        <source>Unknown version</source>
        <translation>未知版本</translation>
    </message>
    <message>
        <source>Unknown time</source>
        <translation>未知时间</translation>
    </message>
    <message>
        <source>Bedrock</source>
        <translation>基岩版</translation>
    </message>
    <message>
        <source>%1, %2, %3</source>
        <translation>%1，%2，%3</translation>
    </message>
    <message>
        <source>World actions</source>
        <translation>世界操作</translation>
    </message>
    <message>
        <source>Data management</source>
        <translation>数据管理</translation>
    </message>
    <message>
        <source>Open containing folder</source>
        <translation>打开所在文件夹</translation>
    </message>
    <message>
        <source>Export as mcworld</source>
        <translation>导出为 mcworld</translation>
    </message>
    <message>
        <source>Export to folder</source>
        <translation>导出到文件夹</translation>
    </message>
    <message>
        <source>Export and open</source>
        <translation>导出并打开</translation>
    </message>
    <message>
        <source>Delete world</source>
        <translation>删除世界</translation>
    </message>
</context>
<context>
    <name>WorldFoldersPage</name>
    <message>
        <source>Hide built-in folders</source>
        <translation>收起内置来源</translation>
    </message>
    <message>
        <source>Show built-in folders</source>
        <translation>展开内置来源</translation>
    </message>
    <message>
        <source>Copy</source>
        <translation>复制</translation>
    </message>
    <message>
        <source>Could not scan this folder. %1</source>
        <translation>无法扫描此目录。%1</translation>
    </message>
    <message>
        <source>Add folder</source>
        <translation>添加文件夹</translation>
    </message>
    <message>
        <source>Choose world folder</source>
        <translation>选择世界目录</translation>
    </message>
    <message>
        <source>Edit folder path</source>
        <translation>编辑目录路径</translation>
    </message>
    <message>
        <source>Absolute path to a folder containing worlds</source>
        <translation>包含世界的文件夹的绝对路径</translation>
    </message>
    <message>
        <source>Checking…</source>
        <translation>正在检查…</translation>
    </message>
    <message>
        <source>Path copied.</source>
        <translation>已复制路径。</translation>
    </message>
    <message>
        <source>Custom</source>
        <translation>自定义</translation>
    </message>
    <message>
        <source>Browse…</source>
        <translation>浏览…</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Confirm</source>
        <translation>确认</translation>
    </message>
    <message>
        <source>Edit</source>
        <translation>编辑</translation>
    </message>
    <message>
        <source>Remove</source>
        <translation>移除</translation>
    </message>
</context>
<context>
    <name>WorldListPage</name>
    <message>
        <source>Open file</source>
        <translation>打开文件</translation>
    </message>
    <message>
        <source>No worlds</source>
        <translation>没有世界</translation>
    </message>
    <message>
        <source>All</source>
        <translation>全部</translation>
    </message>
    <message>
        <source>Delete world</source>
        <translation>删除世界</translation>
    </message>
    <message>
        <source>Permanently delete &quot;%1&quot; from app storage? This cannot be undone.</source>
        <translation>要从应用存储中永久删除“%1”吗？此操作无法撤销。</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Export as mcworld</source>
        <translation>导出为 mcworld</translation>
    </message>
    <message>
        <source>Choose export folder</source>
        <translation>选择导出文件夹</translation>
    </message>
    <message>
        <source>Could not inspect the selected folder.</source>
        <translation>无法检查所选文件夹。</translation>
    </message>
    <message>
        <source>Export to a non-empty folder?</source>
        <translation>导出到非空文件夹？</translation>
    </message>
    <message>
        <source>Export &quot;%1&quot; into the selected folder? The folder is not empty. Existing files with matching names will be replaced; other files will remain.

%2

Continue?</source>
        <translation>将“%1”导出到所选文件夹吗？该文件夹不为空。同名文件将被替换，其他文件会保留。

%2

继续吗？</translation>
    </message>
    <message>
        <source>Export</source>
        <translation>导出</translation>
    </message>
    <message>
        <source>Getting Started</source>
        <translation>开始使用</translation>
    </message>
    <message>
        <source>Open world folder</source>
        <translation type="unfinished">打开世界文件夹</translation>
    </message>
    <message>
        <source>Open a Bedrock world folder</source>
        <translation>打开基岩版世界文件夹</translation>
    </message>
    <message>
        <source>Open NBT, mcstructure, or mcworld files</source>
        <translation>打开 NBT、mcstructure 或 mcworld 文件</translation>
    </message>
    <message>
        <source>New NBT document</source>
        <translation>新建 NBT 文档</translation>
    </message>
    <message>
        <source>Create an empty NBT document</source>
        <translation>创建一个空白 NBT 文档</translation>
    </message>
    <message>
        <source>Worlds</source>
        <translation>世界</translation>
    </message>
    <message>
        <source>Cards</source>
        <translation>卡片</translation>
    </message>
    <message>
        <source>List</source>
        <translation>列表</translation>
    </message>
    <message>
        <source>Refresh worlds</source>
        <translation>刷新世界</translation>
    </message>
    <message>
        <source>Size</source>
        <translation>大小</translation>
    </message>
    <message>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <source>Modified</source>
        <translation>修改时间</translation>
    </message>
    <message>
        <source>Recent worlds</source>
        <translation>最近的世界</translation>
    </message>
    <message>
        <source>All worlds</source>
        <translation>所有世界</translation>
    </message>
    <message>
        <source>No worlds yet</source>
        <translation>还没有世界</translation>
    </message>
    <message>
        <source>Open a Bedrock world folder to add one</source>
        <translation>打开基岩版世界文件夹以添加一个</translation>
    </message>
</context>
<context>
    <name>WorldSession</name>
    <message>
        <source>The world database is not open.</source>
        <translation type="unfinished">世界数据库未打开。</translation>
    </message>
    <message>
        <source>Saving…</source>
        <translation>正在保存……</translation>
    </message>
    <message>
        <source>Wait for the current map operation to finish before saving.</source>
        <translation>请等待当前地图操作完成后再保存。</translation>
    </message>
    <message>
        <source>Wait for the current 3D view operation to finish before saving.</source>
        <translation>请等待当前 3D 视图操作完成后再保存。</translation>
    </message>
    <message>
        <source>Saving the world failed.</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Could not open %1: this location requires Shizuku access.</source>
        <translation>无法打开 %1：此位置需要 Shizuku 权限。</translation>
    </message>
    <message>
        <source>Could not open %1: worlds encrypted by Minecraft Marketplace content are not supported.</source>
        <translation>无法打开 %1：暂不支持受 Minecraft 市场内容加密保护的存档。</translation>
    </message>
    <message>
        <source>Could not open %1: the world directory is not writable.</source>
        <translation>无法打开 %1：世界目录不可写。</translation>
    </message>
    <message>
        <source>Could not open %1: the world database is locked by another program or unreadable.</source>
        <translation>无法打开 %1：世界数据库被其他程序锁定或无法读取。</translation>
    </message>
    <message>
        <source>Could not open %1: the world path is not available.</source>
        <translation>无法打开 %1：世界路径不可用。</translation>
    </message>
</context>
<context>
    <name>WorldSource</name>
    <message>
        <source>Release</source>
        <translation>新版</translation>
    </message>
    <message>
        <source>NetEase</source>
        <translation>网易版</translation>
    </message>
    <message>
        <source>Levi</source>
        <translation>Levi</translation>
    </message>
    <message>
        <source>Other</source>
        <translation>其他</translation>
    </message>
    <message>
        <source>Legacy</source>
        <translation>旧版</translation>
    </message>
    <message>
        <source>App internal</source>
        <translation>软件内部</translation>
    </message>
</context>
<context>
    <name>WorldVolumeSource</name>
    <message>
        <source>The target world or import structure is invalid.</source>
        <translation>目标世界或导入结构无效。</translation>
    </message>
    <message>
        <source>The import range exceeds the current 3D preview X/Z bounds.</source>
        <translation>导入范围超出当前 3D 预览的 X/Z 边界。</translation>
    </message>
</context>
<context>
    <name>WorldWorkspace</name>
    <message>
        <source>Confirm or cancel the current import before rebuilding the 3D view.</source>
        <translation>请先确认或取消当前导入，再重新生成 3D 区域。</translation>
    </message>
    <message>
        <source>Map</source>
        <translation>地图</translation>
    </message>
    <message>
        <source>Layers</source>
        <translation>图层</translation>
    </message>
    <message>
        <source>This world has no custom dimensions.</source>
        <translation>这个世界没有自定义维度。</translation>
    </message>
    <message>
        <source>Map filters</source>
        <translation>地图过滤器</translation>
    </message>
    <message>
        <source>Zoom in</source>
        <translation>放大</translation>
    </message>
    <message>
        <source>Zoom out</source>
        <translation>缩小</translation>
    </message>
    <message>
        <source>Chunk editor</source>
        <translation type="unfinished">区块编辑器</translation>
    </message>
    <message>
        <source>3D view</source>
        <translation type="unfinished">3D 视图</translation>
    </message>
    <message>
        <source>Failed to apply changes</source>
        <translation>应用修改失败</translation>
    </message>
    <message>
        <source>Return to origin</source>
        <translation>回到原点</translation>
    </message>
    <message>
        <source>Go to coordinates</source>
        <translation>跳转到坐标</translation>
    </message>
    <message>
        <source>Immersive mode</source>
        <translation>沉浸浏览模式</translation>
    </message>
    <message>
        <source>Map export</source>
        <translation>地图导出</translation>
    </message>
    <message>
        <source>Exit selection mode (%1 chunks)</source>
        <translation>退出选区模式（已选 %1 个区块）</translation>
    </message>
    <message>
        <source>Selection mode</source>
        <translation>选区模式</translation>
    </message>
    <message>
        <source>Unsaved changes</source>
        <translation>未保存的修改</translation>
    </message>
    <message>
        <source>Apply changes to this chunk before opening another chunk?</source>
        <translation>当前区块有尚未应用的修改，是否在打开其他区块前应用？</translation>
    </message>
    <message>
        <source>Discard changes</source>
        <translation>放弃修改</translation>
    </message>
    <message>
        <source>Apply changes</source>
        <translation>应用修改</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Saving world…</source>
        <translation>正在保存世界……</translation>
    </message>
</context>
<context>
    <name>io</name>
    <message>
        <source>The document provider returned no file descriptor.</source>
        <translation type="unfinished">文档提供方未返回文件描述符。</translation>
    </message>
</context>
<context>
    <name>platform</name>
    <message>
        <source>The exported file is not local.</source>
        <translation>导出的文件不在本地。</translation>
    </message>
    <message>
        <source>The Android activity is unavailable.</source>
        <translation>Android 活动不可用。</translation>
    </message>
    <message>
        <source>Cannot open the exported world.</source>
        <translation>无法打开导出的世界。</translation>
    </message>
    <message>
        <source>This operation is only available on Android.</source>
        <translation>此操作仅适用于 Android。</translation>
    </message>
</context>
<context>
    <name>setting</name>
    <message>
        <source>Could not save settings to %1.</source>
        <translation>无法将设置保存到 %1。</translation>
    </message>
</context>
</TS>
