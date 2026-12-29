# BedrockMapCLI export-map 使用手册

从基岩版存档导出 PNG 或 XYZ 瓦片。瓦片默认附带 Leaflet 网页。只需存档路径和输出路径，渲染风格文件可选。

```text
BedrockMapCLI export-map --world-path PATH --output PATH [OPTIONS]
```

## 快速开始

以下 PowerShell 示例从仓库根目录运行。修改 `$world` 指向包含 `level.dat` 和 `db` 的存档目录，先关闭占用数据库的程序。导出使用离屏渲染，需要可用的图形后端。

```powershell
$bm = '.\build_rls\BedrockMapCLI.exe'
$world = 'D:\Saves\My World'
& $bm export-map --help

# 主世界原点附近 256 × 256 方块，默认生成 4096 × 4096 的 PNG
& $bm export-map --world-path $world --output .\surface.png --area -128 -128 127 127

# 整个主世界，每方块 1 像素。大型、分散的存档建议改用瓦片
& $bm export-map --world-path $world --output .\overview.png --pixels-per-chunk 16

# 所有已有维度分别生成网页地图
& $bm export-map --world-path $world --output .\atlas --format tile --dimension -1 --benchmark

# 主世界和下界，同一选区，仅输出最高精度的瓦片和元数据
& $bm export-map --world-path $world --output .\tiles --format tile --dimension 0 1 --area -128 -128 127 127 --no-leaflet --no-pyramid

# 反向选区、斜视投影、指定高度，排除两种方块
& $bm export-map --world-path $world --output .\slice.png --area 63 63 -64 -64 --projection oblique --height 64 --exclude-block minecraft:water minecraft:lava
```

## 参数与默认值

路径相对于当前工作目录。每次调用独立运行，不读取 GUI 偏好，不保留上次参数。`-h` 或 `--help` 打印帮助并退出。

| 参数 | 默认值 | 说明 |
| --- | --- | --- |
| `--world-path PATH` | 必填 | 本地存档目录，不接受压缩包 |
| `--output PATH` | 必填 | 单图 PNG 指向文件，多维度或瓦片指向父目录。已有同名 PNG 会被替换 |
| `--format FORMAT` | `png` | `png` 或 `tile`。tile 使用 XYZ 目录结构 |
| `--style FILE` | 内置风格 | 本地 JSON，仅含下表中的视觉参数 |
| `--dimension ID ...` | `0` | 空格分隔的整数，0 主世界、1 下界、2 末地。`-1` 单独使用表示全部 |
| `--area X1 Z1 X2 Z2` | 各维度完整范围 | 方块坐标，含两个端点，允许反向 |
| `--layer NAME` | `terrain` | terrain 地形、biome 生物群系、cave 洞穴 |
| `--projection NAME` | `topdown` | topdown 俯视、oblique 斜视 |
| `--pixels-per-chunk N` | 256 | 2、4、8、16、32、64、128、256、512。除以 16 得每方块像素数 |
| `--tile-size N` | 1024 | 256、512、1024、2048，仅 tile |
| `--no-pyramid` | 未指定，生成连续层级 | 指定后只生成最高精度层，仅 tile |
| `--no-leaflet` | 未指定，生成网页 | 指定后省略网页资源，仅 tile |
| `--no-transparent` | 未指定，透明背景 | 指定后背景不透明 |
| `--transparent-void` | 关闭 | 使虚空透明，与背景透明度分开设置 |
| `--outline` | 关闭 | 启用轮廓线 |
| `--threads N` | 8 | 工作线程上限，正整数 |
| `--tile-cache-mb N` | 32 | 瓦片缓存预算，正整数，单位 MB，不限制进程总内存 |
| `--benchmark` | 关闭 | 显示速度和阶段计时 |

### 维度和范围

- `--dimension 0 1 2` 选择三个维度。重复 ID 按首次出现顺序去重。支持索引范围内的自定义 ID（−1024 到 1024），−1 保留。不要用逗号或维度名称。
- `--dimension -1` 先扫描存档，选择索引中有区块的所有维度。即使仅发现一个维度，也按批量目录输出。显式列出一个没有区块的维度并要求全维度导出时会报错。
- 省略 `--area` 时使用每个维度已生成区块的包围盒。指定范围时所有维度共用相同坐标，不按下界比例换算。宽度为 `abs(X2-X1)+1`，深度同理。`--area 0 0 15 15` 覆盖一个区块，`--area 0 0 0 0` 覆盖一个方块。
- 瓦片导出、整维度范围和自动发现维度都需要索引。明确维度和矩形的 PNG 可跳过索引。

### 过滤器

| 参数 | 默认值 | 说明 |
| --- | --- | --- |
| `--height Y` | 不限制高度 | 只查看单层，整数 −64 至 319。洞穴模式忽略此参数 |
| `--include-block NAME ...` | 无白名单 | 只保留指定方块，如 `stone minecraft:dirt mod:ore` |
| `--exclude-block NAME ...` | 排除 `air` 和 `unknown` | 在默认黑名单上追加。两种方块参数均可省略 `minecraft:`，其他命名空间须保留 |
| `--include-biome ID ...` | 无白名单 | 只保留指定群系，使用整数 ID |
| `--exclude-biome ID ...` | 不排除群系 | 排除指定群系，使用整数 ID |

同一类别的 include 和 exclude 互斥。方块和群系过滤可以组合。所有列表用空格分隔。

方块名称支持区分大小写的 [Glob 通配符](qmlWorldRendering.md#方块和实体过滤)。在命令行中用引号包住通配符，避免 shell 提前展开。例如 `--include-block stone "*_ore"` 保留原版石头和名称以 `_ore` 结尾的原版方块。使用 `"*:*_ore"` 可同时匹配其他命名空间。

## 渲染风格 JSON

把示例保存为 `style.json`。根对象直接填写风格字段，不包裹 `style`。所有字段均可省略，`{}` 使用内置默认值。文件上限 16 MiB。字段名和枚举区分大小写，拒绝未知字段及不匹配的类型。颜色使用 `"#RRGGBB"`。

```json
{
  "ao": { "strength": 0.25, "steps": 4 },
  "shadow": { "strength": 0.5, "gaps": true },
  "color": { "saturation": 1.1, "brightness": 1.0, "contrast": 1.12 },
  "transparentWater": true
}
```

```powershell
& $bm export-map --world-path $world --output .\styled.png --style .\style.json --area -64 -64 63 63 --no-transparent
```

表中点号表示嵌套字段。

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `ao.strength` | 0.15 | 环境光遮蔽强度，0–1 |
| `ao.steps` | 8 | 采样步数，2、4、8 |
| `shadow.strength` | 0.7 | 阴影强度，0–1 |
| `shadow.gaps` | true | 启用空隙阴影 |
| `shadow.level` | 128 | 阴影级别，整数 0–255 |
| `shadow.step` | 8 | 阴影采样参数，4、8、16、32 |
| `bevel.strength` | 1 | 倒角强度，0–1 |
| `bevel.width` | 1 | 倒角宽度，0.25–2 |
| `color.saturation` | 1.05 | 饱和度，0–2 |
| `color.brightness` | 1.1 | 亮度，0–2 |
| `color.contrast` | 1.12 | 俯视和斜视的对比度，0.5–1.5，1 为中性 |
| `color.biomeBlendBlocks` | 8 | 群系颜色混合范围，0–16 方块 |
| `grass.enabled` | true | 启用草地高度着色 |
| `grass.base` | 80 | 基准高度，−128 至 512 |
| `grass.color` | `"#dd2222"` | 高度着色目标颜色 |
| `grass.range` | 320 | 高度变化范围，1–4096 |
| `transparentWater` | true | 水体透明 |
| `voidColor` | `"#dddddd"` | 虚空颜色 |
| `tileColorScheme` | `"dark"` | `"dark"` 或 `"light"` |

## 从旧命令迁移

- 删除 `--config` 和 `--map`，把旧 JSON 的 `style` 对象内容单独保存为风格文件。输出路径改用 `--output`，多套参数分别执行。
- `--format xyz` 改为 `--format tile`。删除 `--pyramid`、`--leaflet`、`--transparent`，仅在关闭功能时使用对应的 `--no-*`。
- 删除 `--full-dimension`，省略选区即可。**旧选区的后两个数字是宽和深，新语法为终点坐标**。旧写法 `--area -128 -128 256 256` 应改成 `--area -128 -128 127 127`。

## 输出文件和限制

启用 Leaflet 时，直接打开导出根目录的 `index.html` 即可离线浏览。多维度导出默认打开第一个维度，可在左上角切换维度，地图会按目标维度的范围重新居中。单维度页面只显示维度名称。复制或部署时请保留各维度子目录的相对位置。

- 单图 PNG 使用流式写入。宽度上限 8,388,608 像素，实际可导出尺寸还受投影、坐标和设备限制。分散探索的世界建议先指定小范围。
- 多图 PNG 和 XYZ 在输出父目录下生成 `BedrockMap-yyyyMMdd-HHmmss-zzz` 子目录。多图 PNG 以维度 ID 命名，多图 XYZ 每张地图独占一个维度 ID 子目录。多图任务共享精度和输出格式。
- XYZ 包含 `map.json` 和 `tiles/{z}/{x}/{y}.png`。启用 Leaflet 时还会生成 `map.js` 和网页资源，从每张地图的 `index.html` 进入。无区块或完全透明的瓦片可能缺失。坐标以导出区域为原点，详见[瓦片坐标与元数据](qmlWorldRendering.md#瓦片坐标与元数据)。
- 同一精度下增大瓦片可减少文件数量，但会增加单张图像的内存需求。比较不同尺寸的性能时看总耗时，瓦片每秒数不能直接横向比较。

## 日志、性能统计与退出码


启用 `--benchmark` 时，索引阶段显示每秒扫描的键数。XYZ 按每秒实际写入的瓦片计数，包含各级缩放瓦片，跳过的空白位置不计入。单图和批量 PNG 以每秒百万像素（MPix/s）统计渲染进度。最终平均速度以所有地图的累计产出除以任务总耗时，包含打开世界、索引、渲染和文件写入。短于两秒的任务仍会输出最终平均速度。

任务成功结束时，`--benchmark` 还会以毫秒打印各阶段的计时。计时覆盖本次任务中的所有地图。并行阶段会重叠，不能把各项相加当成总耗时。

| 日志 | 计时范围 |
| --- | --- |
| `Wall time` | 打开世界、等待区块索引完成、初始化离屏渲染器。索引可能在打开世界期间已经开始，`index wait` 只计算打开后额外等待的时间。 |
| `Bake workers` | 工作线程累计耗时。分别统计已加载区块的 LevelDB 原始数据读取和解码、其他加载开销、扣除加载后的地形烘焙。`chunks` 包含斜视阴影边界的额外读取和重复加载。 |
| `Render thread` | 等待烘焙结果、录制绘制命令、提交并回读。后两项是 CPU 侧 QRhi 调用耗时，无法单独反映 GPU 芯片执行时间。 |
| `Tiles` | `combine` 为父瓦片分配及缩小合成耗时，不含子瓦片递归耗时。`queue wait` 为渲染线程等候队列空位以及最后等待工作线程结束的耗时。 |
| `Encoder` | 流式 PNG 编码器等待下一条图像数据的时间。 |
| `PNG` | PNG 编码与文件 I/O 分开计时，瓦片模式下为所有写入线程的累计值，可能超过任务总耗时。文件 I/O 包含打开、写入和提交，不含等待图像数据、瓦片目录创建及网页资源写入。操作系统可能缓存写入。 |

打开世界前会先校验配置。整维度或 XYZ 任务会建立区块索引，不生成区块概览。多图或 XYZ 的输出父目录不存在时会自动创建。执行进度和错误写入标准错误，成功时在性能统计之后打印完成提示（stderr），下一行单独输出最终文件或时间戳目录的绝对路径（stdout），方便脚本直接读取。成功退出码为 0，失败为非零值。离屏渲染仍需要可用的 Qt 图形后端。
