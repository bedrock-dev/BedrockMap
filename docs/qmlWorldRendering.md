# Qt Quick 世界地图渲染

## 从输入到可见区域

[MapCanvas](../src/qml/MapCanvas.qml) 处理手势、菜单和临时交互。[MapViewState](../src/model/mapviewstate.cpp) 保存相机与选区，[MapController](../src/controller/mapcontroller.cpp) 负责初始定位、坐标查询和业务操作。

界面线程上，[TerrainQuickItem](../src/qml/terrainquickitem.cpp) 的 `syncViewState()` 将可见区域、维度、图层、每个纹素覆盖的方块数和概览模式合成一个 `TerrainViewportRequest`。区域坐标以 8 × 8 个区块为单位。平移时保留重叠区域的有效工作，切换到不兼容的请求时重建可见任务。

## 从请求到绘制

| 阶段 | 执行位置 | 数据与生命周期 |
| --- | --- | --- |
| 请求与缓存 | 界面线程 | [TerrainDataProvider](../src/render/terraindataprovider.cpp) 检查快照和区域版本。概览由 `buildOverview()` 根据区块坐标索引生成。 |
| 区域加载 | 工作线程 | [RegionRenderScheduler](../src/render/regionrenderscheduler.cpp) 调度区域任务。LoadRegionTask 读取区块，生成 [ChunkRegion](../src/loader/chunkregion.cpp)。 |
| 地形数据准备 | 工作线程 | TerrainTileTask 通过 `regionLease()` 持有只读区域，生成[颜色和表面数据](../src/render/terraintiles.cpp)。缓存移除条目后，正在使用的区域仍然有效。 |
| 结果接收 | 界面线程 | 提供者用 `view_generation_` 区分视图请求，用 `world_generation_` 区分世界级任务，并检查区域版本。TerrainQuickItem 通过 `publishFrameState()` 发布帧数据。 |
| 绘制 | Qt Quick 场景图同步与渲染阶段 | `updatePaintNode()` 使用已准备好的数据更新节点和纹理。场景图不读取 LevelDB。 |

## 编辑和关闭

[WorldSession](../src/controller/worldsession.cpp) 将 `MapController::mapDataChanged` 转给 `TerrainDataProvider::invalidateRegions()`。新增编辑入口应复用[编辑结果通知](BedrockMap.md)，避免在 QML 里再次清空地图缓存。

视图停用时暂停可见区域请求。关闭世界时先停止地形工作，再释放加载器。排查旧画面时，依次检查编辑结果的维度与区域、区域版本、任务所属的视图或世界，以及帧数据是否已发布。
