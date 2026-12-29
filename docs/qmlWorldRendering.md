# Qt Quick 世界地图渲染

## 图形后端

[启动入口](../src/quick/main.cpp) 在创建首个窗口前读取 `Rendering/qsg_rhi_backend`。手动选择优先，保存后需要完全退出并重启应用。「自动」先采用外部 `QSG_RHI_BACKEND`，未指定时 Android 使用 OpenGL ES，桌面端交给 Qt 选择。Android 不会按 GPU 型号切换到 Vulkan。

在「工具 → 显示日志」搜索 `Qt Quick render backend`。启动时的 `setting` 是保存值，首帧的 `actual` 和 `device` 来自主窗口实际创建的 QRhi。截图和地图导出由 [OffscreenRenderer](../src/gpu/offscreenrenderer.cpp) 独立创建图形设备，不跟随主窗口设置。

## 从输入到可见区域

[MapCanvas](../src/qml/MapCanvas.qml) 处理手势、菜单和临时交互。[MapViewState](../src/model/mapviewstate.cpp) 保存相机与选区，[MapController](../src/controller/mapcontroller.cpp) 负责初始定位、坐标查询和业务操作。

界面线程上，[TerrainQuickItem](../src/quick/render/terrainquickitem.cpp) 负责接收相机变化并延迟切换到更精细的 LOD。[TerrainViewport](../src/quick/render/terrainviewport.cpp) 计算可见区域和目标 LOD，生成包含维度、视角、图层和概览模式的 `TerrainViewportRequest`。瓦片请求、快照和缓存键分别记录视角 `projection` 和图层 `layer`。区域坐标以 8 × 8 个区块为单位。平移时保留重叠区域的有效工作，切换到不兼容的请求时重建可见任务。

## 方块和实体过滤

[过滤面板](../src/qml/MapFilterPanel.qml) 允许混用完整名称和 Glob，例如 `stone, *_ore mymod:*`。空格、换行、中英文逗号和分号均可分隔规则。匹配区分大小写，覆盖整个标识符。`*` 匹配零个或多个字符，`?` 匹配一个字符，`[a-z]` 匹配范围内的一个字符。生物群系仍按整数 ID 过滤。

省略命名空间时默认使用 `minecraft:`。`*_ore` 只匹配原版命名空间，`*:*_ore` 覆盖所有命名空间。实体也遵循此规则，例如 `*:zombie` 同时匹配 `minecraft:zombie` 和 `mymod:zombie`。

[MapNameRules](../src/loader/mapfilter.cpp) 在添加规则时编译 Glob。只有精确名称时直接查哈希集合。包含 Glob 时，每次区域烘焙按名称缓存命中和未命中结果，俯视采样、斜视绘制和阴影采样复用该任务的方块缓存。

## 从请求到绘制

| 阶段 | 执行位置 | 数据与生命周期 |
| --- | --- | --- |
| 请求与缓存 | 界面线程 | [TerrainDataProvider](../src/render/terraindataprovider.cpp) 检查快照和区域版本。概览由 `buildOverview()` 根据区块坐标索引生成。 |
| 区域加载 | 界面线程派发，工作线程读取 | [RegionRenderScheduler](../src/render/regionrenderscheduler.cpp) 在读取前分配版本。LoadRegionTask 生成 [ChunkRegion](../src/loader/chunkregion.cpp) 和所请求的首张快照。调度器校验版本后由 [InteractiveTerrain](../src/render/interactiveterrain.cpp) 写入缓存，由加载器通过 `regionBaked` 一起交付。 |
| 地形数据准备 | 工作线程 | 缺少对应 LOD 的快照时，提供者通过 `regionLease()` 持有只读区域，在线程池中生成[颜色和表面数据](../src/render/terraintiles.cpp)。缓存正常淘汰不撤销采样任务。 |
| 结果接收 | 界面线程 | 提供者先核对采样任务编号，再移除在途记录并向当前视口交付。概览按世界、维度、范围和索引版本复用。 |
| 绘制 | Qt Quick 场景图同步与渲染阶段 | 同步期间界面线程暂停，`updatePaintNode()` 直接引用当前相机、请求和设置构造 `TerrainFrameState`，仅在本次同步中使用。场景图不读取 LevelDB。 |

[TopDownRenderer](../src/quick/render/topdownrenderer.cpp) 管理俯视纹理数组、上传预算和页表。[ObliqueRenderer](../src/quick/render/obliquerenderer.cpp) 按远近顺序绘制投影图片，使用固定精度和独立的缩放下限。两者通过[帧快照和瓦片队列](../src/quick/render/terrainframe.h) 接收数据。下文的纹理数组和多级 LOD 仅适用于俯视。

提供者的 `windowRefilled` 表示当前视口的 CPU 请求已处理完毕。待上传的瓦片由 TerrainQuickItem 管理，纹理层的驻留和已知空状态由 `ArrayTilePool::tileLayers` 记录。场景图或纹理数组重建后，渲染端通知界面线程调用 `redeliver()`，优先复用快照。

交付队列只保留当前请求内每个区域的最新结果。索引使用原始区域坐标，同一粗层中不同子块可以独立更新。平移时移除窗口外的结果，切换维度、图层、视角、概览或 LOD 时清除不兼容的待上传项。界面线程和场景图仅在 Qt Quick 同步点交接队列，渲染器不在同步结束后持有队列引用。

俯视队列直接共享快照的 RGBA8888 图像，空区域不保留像素。上传时先处理屏幕内的区域，再处理光照所需的边缘区域。等候空闲纹理层时只将区域坐标移到队尾。斜视保持原有交付顺序。

选择 LOD 时按实际分配的纹理层数核对包含光照边缘的视口。最粗层级仍放不下时优先使用概览。洞穴层或关闭概览时，MapViewState 根据窗口和纹理容量限制最远缩放。

## 地形瓦片与光照

[TerrainTiles](../src/render/terraintiles.cpp) 的每个纹素仍占颜色和表面各 4 字节。着色器按实际命中的 LOD 解码，目标层和临时回退层走同一条[绘制路径](../src/gpu/shaders/terrainarray.frag)。

| 纹素范围 | 颜色 | 表面低 10 位 / 次 10 位 | 接下来的 8 位 / 3 位 |
| --- | --- | --- | --- |
| 1 个方块 | 原始材质，着色器染色 | 水底高度、实心高度或单个空隙 / 顶面高度 | 生物群系 / 材质标记 |
| 每边 2 到 32 个方块 | 染色后在线性空间按有效面积平均，Alpha 记录有效覆盖率 | 最高点 / 平均顶面高度 | 有效面积中最高点的占比 / 水深衰减后的光照权重 |

各层都用最高位表示区块缺失，顶面编码为零表示虚空，整份表面编码为零表示尚未上传。生物群系图直接选择覆盖最多的类别，保留分类色。粗层按完整采样范围累加，无需缓存中间层。

[地形光照](../src/gpu/shaders/terrain_lighting.glsl) 按每区块的逻辑像素数调节。全分辨率瓦片在 32 像素以上使用精细倒角、AO 和投影，16 到 32 像素间平滑切换到中景算法。中景通过四邻域估计坡度和 AO。光照在 4 到 1 像素间渐隐。全局区块索引概览独立绘制，跳过地形采样和光照。

安卓和 PC 共用俯视基础着色，包括倒角、坡度、群系四点插值和水深着色。安卓默认关闭 AO 和投影。启用其中任一效果时，`TERRAIN_MOBILE_LIGHTING` 只调整相应的采样预算。近景投影沿太阳方向逐格检测，安卓最多追踪 16 格，PC 最多 48 格。中景投影在安卓和 PC 上分别连续检查至多 12 和 24 个纹素。预算截短投影时，末段逐渐淡出。

用 `./scripts/run_benchmark.ps1 region-bake <世界目录> [每纹素方块数] [图层]` 比较 CPU 烘焙耗时和输出哈希。每纹素方块数取 1、2、4、8、16 或 32，图层 0、1、2 依次为地形、生物群系和洞穴。省略参数时仍测量全分辨率地形。

普通地形将天空环境光和太阳直射光分开计算，AO 衰减环境光，投影衰减直射光。近景和中景使用同一套光色。开启倒角时沿太阳方向额外取两处高度，仅在两边坡度方向一致时增强起伏，不模糊材质。生物群系和洞穴保持原来的中性光照。

近景 AO 固定采样相邻方块，根据像素到相邻方块面的距离衰减。低、中档分别取 4、8 个邻格。高档采样范围为两格，PC 取 20 个邻格，安卓保留内圈 8 个邻格和外圈 4 个轴向邻格。中景 AO 复用四邻域高度。近景 AO、投影、倒角和生物群系混合在同一纹理层内直接偏移采样，跨层才查询页表。生物群系混合距离为零时只取当前方块的群系颜色。

地形材质按启动时的 AO 和阴影设置选择着色器。构建时从同一份源码生成四种组合，分别用于两者关闭、仅阴影、仅 AO 和两者开启。关闭的效果不编译对应的近景和中景采样循环。每种组合有独立的 Qt Quick 材质类型，共用瓦片、纹理绑定和绘制流程。全局区块索引概览仍独立绘制。

倒角独立于 AO，关闭 AO 后仍可能看到倒角产生的明暗边。开启 AO 时，倒角复用左、上、左上三处高度，低档 AO 缺少的对角高度只在边缘补采。关闭 AO 时，平坦的单边只读一次高度，有落差时仍检查相邻方块是否缺失。透明水和水底共用一次群系采样，再分别查调色板。

### 单空隙阴影

「设置 → 渲染 → 阴影与环境光遮蔽」中的「光线穿过悬空方块下方的空隙」控制近景投影。PC 默认开，Android 默认关。阴影强度需大于零，保存后重启生效。关闭增强时继续使用高度场。

只有普通地形请求全分辨率、启用阴影且使用默认方块过滤时，[区域烘焙](../src/loader/chunkregion.cpp) 才从非水顶面向下查找第一段空气。低 10 位中，低 4 位是顶部连续方块的厚度，高 6 位是下方净空。只编码厚度 1–15 格、净空 1–63 格且能找到下层方块的列。编码为 0 时整列按高度场投影。更多空隙统一视为实心。透明水保留水底编码。粗层、生物群系和洞穴瓦片格式不变。

区域缓存首次从粗层切到全分辨率地形时，若缺少空隙数据，复用原调度器重新烘焙一次。期间保留已有的区域供实体和信息提示读取。快照和区域沿用原有的编辑失效规则。投影在绘制时读取相邻区域，邻区更新后随下一帧重算，无需缓存阴影或扩大编辑失效范围。

近景投影沿太阳方向遍历方块列。每前进一格，检查对角列和先跨入的侧列。像素覆盖方块拐角时，额外检查另一侧，按像素覆盖率混合两种跨边顺序的遮挡结果。阴影精度控制覆盖率的量化档位，末端过渡宽度由屏幕像素大小决定。射线从空气进入时还要判断它在离开本列前是否撞到上层底面。16–32 像素每区块间与中景高度场平滑过渡。此算法依赖太阳步进两个分量都是 ±1，调整方向或精度档位时需复核边界采样。

透明水根据水面与水底的高度差调整浅滩亮度、深水颜色和透明度。全分辨率由 [surfaceMaterial](../src/gpu/shaders/terrain_material.glsl) 计算，粗层由 [Footprint::addMaterial](../src/render/terraintiles.cpp) 逐方块处理后再求面积平均。修改水色曲线时需要同步更新这两处。

## 资源预算与调试

视口变化时只登记新增的区域范围。提供者在 `poll()` 的 6 ms 时间预算内，每批展开至多 16 × 16 个区域，按距离排序。坐标索引就绪后只查询相交的索引页。删除操作也会扫描已从索引消失的区域。等待区过长时暂停展开，避免把整幅地图一次性提交给工作线程。

每个烘焙任务逐个读取和释放区块。地形快照携带结构范围。实体随区块一起读取，筛选后的类型和位置保存在区域缓存中。实体覆盖层按维度和区域坐标读取标记，切换地形 LOD 时仍可复用同一区域。

| 资源 | 前台 | 后台 |
| --- | --- | --- |
| 区域 LRU | 同时遵守原 `region_cache_size` 条目上限与 `[Cache]` 下的 `region_cache_size_mb` 估算字节预算。后者默认 PC 512 MiB、Android 96 MiB | 每个会话最多为前台预算的四分之一，且不超过 16 MiB |
| 瓦片快照 | 使用现有快照预算，计入颜色、表面、键与结构数据 | 每个会话最多为前台预算的四分之一，且不超过 8 MiB |
| 采样任务 | 可见请求和预取合计最多 32 个在途记录，持有的只读区域可能与 LRU 重叠 | 撤销排队任务，允许已运行任务结束 |

区域预算不包含整个进程的图形资源、数据库或编辑数据。全局索引概览保持原有切换条件和数据来源。详细地图只保留 1 × 1 的概览纹理占位，显示概览时才按设备上限分配大图。

地形上传按颜色和表面合计计费。每帧 PC 预算为 8 MiB、384 条上传命令，Android 为 2 MiB、128 条。两端的上传准备时间软上限均为 2 ms。新分配的粗层先清零，再把当帧收到的子块合并成一对上传。编辑失效清除优先执行，可能超出软预算。页表和概览单独上传。

俯视页表为每个 LOD 保留一张 256 × 256 的 CPU 图像。纹理重建或驻留状态重置时上传整表。平移时先清除移出窗口的映射，再写入移入窗口的映射。瓦片到达、失效或被淘汰时直接修改对应表项。桌面端每层按四个象限分别合并变化范围，避免跨坐标零点时上传大片未修改的区域。Android 默认整层上传有变化的页表，切换详细 LOD 或退出概览时，从当前窗口内的驻留映射重建并重新上传六层。颜色和表面纹理继续按原预算更新。

纹理层优先从空闲列表分配。空闲层耗尽时，先计入正在等待复用的层。仍有缺口时，每帧最多构建一次按最近使用帧排序的候选堆，排除当前请求需要的瓦片。同一组的多个子块只占一个待分配名额。淘汰的层延迟两帧回到空闲列表。

在设置中启用「显示调试面板按钮」，保存并重启后打开地图调试面板。调试版和正式版共用计时代码。面板显示当前生效的 AO、阴影和倒角强度、拖动帧间隔 P95（最近至多 240 个样本）、视口刷新后首次地形上传及队列排空的提交时间、每帧地形上传字节与命令数。提交时间截至 Qt Quick 帧结束，不含显示器扫描输出。

启用调试按钮后，启动时请求 Qt Quick 提供 GPU 时间戳，保留外部设置的 `QSG_RHI_PROFILE`。GPU 耗时取后端已完成的整帧，后端不支持时显示为不可用。关闭面板后停止采集帧计时和地形上传统计。

## 编辑和关闭

[InteractiveTerrain::redrawArea](../src/render/interactiveterrain.cpp) 按维度计算重绘范围。启用斜视阴影时，将编辑区域与向负 Z 平移一个区域的副本取并集。InteractiveTerrain 撤销这些区域的旧任务并移除缓存，加载器通过 `terrainInvalidated` 通知地图。[WorldSession](../src/controller/worldsession.cpp) 将 `MapController::mapDataChanged` 转给 `TerrainDataProvider::invalidateRegions()`，使对应维度的采样任务、CPU 快照和待上传瓦片失效。渲染端同步清除所有驻留 LOD 中对应的颜色和表面数据，保留同层相邻区域。新增编辑入口应复用[编辑结果通知](BedrockMap.md)。

视图停用时暂停可见区域请求。关闭世界时先停止地形工作，再释放加载器。排查旧画面时，依次检查编辑结果的维度与区域、区域版本、任务所属的视图或世界，以及帧数据是否已发布。


## 渲染风格与应用设置

[RenderStyle](../src/include/render/renderstyle.h) 定义地形外观和平台默认值。GUI 通过 `setting::Settings::renderStyle` 持有它，仍使用现有 config.ini 键名。读取旧配置时先完成 Android 默认值迁移，再调用 `RenderStyle::normalize()`。CPU 烘焙直接读取风格，实时地图和离屏渲染共用 `gpuRenderOptionsFromStyle()` 转换着色器参数。

导出请求按值保存 `style`，通过 `execution` 单独传入线程数和瓦片缓存预算。独立调用方可以直接使用默认风格，不需要加载 GUI 配置。维度、投影、图层和过滤器由本次请求指定，不随风格保存。

## 离屏地图导出

GUI 通过 [MapController](../src/controller/mapcontroller.cpp) 固定维度、图层、过滤器、投影、范围和分辨率，只提供单张 PNG 入口。调用方通过 [MapExportJob](../src/include/render/mapexportrequest.h) 组织一个或多个地图条目。每个条目的 [MapContent](../src/include/render/mapcontent.h) 指定维度、图层、投影和过滤器，可单独覆盖任务的渲染风格。

`MapExportArea` 默认取整个维度的已索引区块包围盒。`rectangle` 接受世界方块坐标，仅 GUI 使用 `selection` 和 `viewport`。前者接受区块坐标的 QRegion，后者接受以区块为单位的中心点、视口像素尺寸、相机分辨率和投影。`imageSize()` 与 `prepare()` 共享投影和尺寸计算。导出前会校验全部条目。

`MapOutputConfig` 统一指定输出位置、分辨率和格式。单图 PNG 直接指定文件。多图 PNG 或 XYZ 指定父目录，成功后发布一个带时间戳的目录。多图使用唯一的地图 ID 作为 PNG 文件名或 XYZ 子目录名。XYZ 支持 256、512、1024（默认）、2048 像素瓦片，可分别启用多级缩放和每张地图的离线 Leaflet 页面。

在 `QGuiApplication` 所在线程创建 [MapExporter](../src/include/export/mapexporter.h) 并检查 `isValid()`。在工作线程调用 `exporter(loader, job, progress)`，任务完成前保持加载器和进度对象有效。每次任务使用独立的 `MapExportProgress`。调用方可将 `canceled` 设为 true 来取消。结束时先检查取消标记，再读取返回的错误字符串。整个过程无需创建 WorldSession 或 MapController。

[OffscreenRenderer](../src/gpu/offscreenrenderer.cpp) 在工作线程持有独立的 QRhi，复用地形烘焙和着色器，不绘制界面和叠加层。单张 PNG 按水平条带编码。[TileWriter](../src/export/maptilewriter.cpp) 直接渲染最高精度瓦片，按深度优先顺序将四个子瓦片缩小合成父瓦片。合成父瓦片时直接读取子瓦片内存，不需要等待子瓦片写入磁盘。

瓦片 PNG 编码、写入和地形烘焙共用工作线程池，受 `--threads` 限制。渲染线程继续持有 QRhi。队列中的瓦片和正在编码的瓦片合计最多为线程数的两倍，并按未压缩像素数据限制在 32 MiB 内。这个上限不含合成用的父瓦片、地形缓存或 PNG 编码器的内部缓冲。队列满时，渲染线程等待空位。文件提交成功后才计入写入数。写完所有瓦片后再生成元数据和网页，中途取消或出错时等待工作线程结束并丢弃临时目录。

瓦片导出需要可写的本地文件夹。每次导出生成独立的 `BedrockMap-日期-时间-毫秒` 子目录。启用网页时，可直接打开 `index.html` 或将整个子目录部署至静态服务器。模板位于 [res/mapviewer](../res/mapviewer)，使用随应用打包的 Leaflet 1.9.4 和 `CRS.Simple`。`map.js` 内嵌与 `map.json` 相同的配置，离线浏览不依赖网络请求读取 JSON。

### 地图导出命令与风格文件

参见 [export-map 使用手册](export-map.md)，包含命令行选项、风格 JSON 字段、批量示例与性能计时说明。

### 瓦片坐标与元数据

- `tiles/{z}/{x}/{y}.png` 以导出区域左上角为原点，列向右、行向下，从零编号。缺失瓦片视为透明，右侧和下侧的边缘瓦片补透明像素。
- `map.json` 中的 `width`、`height` 是最高精度下补边前的像素尺寸。`tileSize` 是瓦片边长。`maxZoom` 为最小的非负整数，使 `tileSize × 2^maxZoom` 可以容纳长边。多级导出从 `minZoom = 0` 开始，单级导出只保存 `minZoom = maxZoom`。
- 在层级 `z`，一像素对应 `2^(maxZoom - z) / pixelsPerBlock` 个投影单位。俯视图从 `originX`、`originZ` 起算。斜视图从投影平面上的 `originX`、`originY` 起算，网页用 `projectionScale` 反推 `referenceY` 平面上的 X、Z。仅靠二维图片无法确定建筑表面的实际高度。
