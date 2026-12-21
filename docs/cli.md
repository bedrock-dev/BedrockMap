# BedrockMapCLI 命令设计

**当前可用的业务命令只有 `export-map`。** 第 1 节记录现有行为。第 2 节起是提案，供实现和评审使用。示例采用 PowerShell。

## 1. 当前命令

完整参数、风格 JSON 和示例见 [export-map 使用手册](export-map.md)。

```powershell
$bm = '.\build\BedrockMapCLI.exe'
$world = 'D:\Saves\4G_backup'
& $bm export-map --help
```

## 2. 新命令的调用约定（提案）

每次调用处理一个世界。参数、输入文件和输出结果构成完整上下文。进程退出后不保留选区、当前世界或未提交的修改。无需 `open`、`use`、`save` 或 `close` 命令。

```text
BedrockMapCLI <资源> <动作> --world-path PATH [范围] [动作参数] [--json]
```

顶层 `export-map` 用于地图导出。新增命令直接读取参数，风格文件只影响地图导出。所有示例沿用第 1 节的 `$bm` 和 `$world`。

### 命令清单

| 优先级 | 命令 | 必需参数和行为 |
| --- | --- | --- |
| P0 | `info` | 返回世界名、出生点和可用的本地玩家位置。缺失值为 null，不扫描全库 |
| P0 | `info --stats` | 列出标准维度和自定义维度 ID、名称。加 `--stats` 扫描并返回各维度区块数和边界 |
| P0 | `chunk info` | `--dimension DIM --chunk CX CZ`，返回存在性、格式和子区块数量 |
| P0 | `chunk list` | 维度和范围，返回已有区块坐标。支持 `--limit N --after CX CZ` |
| P0 | `chunk count` | 维度和范围，只返回已有区块总数 |
| P1 | `chunk delete` | 删除范围内存在的区块。缺失项跳过 |
| P1 | `chunk biome` | `--biome ID`，批量修改已有区块的生物群系。ID 为十进制数，执行前校验 |
| P1 | `chunk clear` | 清空已有区块的地形，保留其他记录。加 `--create-missing` 才补建缺失区块 |
| P2 | `chunk export` | `--output FILE`，按现有 ExportedRegion 格式保存区块数据 |
| P2 | `chunk import` | `--input FILE --dimension DIM --offset DX DZ`，按区块偏移迁移。目标冲突默认拒绝，`--replace` 允许覆盖 |
| P2 | `global list` | `--kind players\|maps\|villages\|structures\|portals\|other`，列出原始记录键 |
| P2 | `global get` | `--key KEY --output FILE`，读取指定全局记录的原始字节。仅接受全局记录键 |

`chunk export` 输出可重新导入的区块数据，顶层 `export-map` 输出地图图像。写入普通文件时默认拒绝覆盖，显式 `--overwrite` 才替换文件。它不授权修改世界。

### 坐标和范围

新增区块命令必须指定 `--dimension`，可用标准维度名称或整数 ID。自定义 ID 先用 `info --stats` 查询。每次只处理一个维度。除 import 按源文件计算目标范围外，只能选择以下一种范围。

| 范围 | 解释 |
| --- | --- |
| `--chunk CX CZ` | 单个区块，使用区块坐标 |
| `--chunk-area CX CZ WIDTH HEIGHT` | 区块矩形，宽高为区块数 |
| `--area X1 Z1 X2 Z2` | 方块矩形，包含与其相交的所有区块，操作覆盖整块 |
| `--full-dimension` | 仅允许 list、count 和区块数据导出。首版写操作禁止全维度范围 |

方块矩形含两个端点，允许反向。区块矩形的宽高必须为正数。用宽整数检查终点和面积溢出。方块坐标向负无穷取整，例如 `--area -1 -1 0 0` 覆盖 X、Z 分别为 −1 和 0 的四个区块。预览须同时显示用户输入和实际区块范围。

```powershell
& $bm info --world-path $world --json
& $bm info --world-path $world --stats
& $bm chunk info --world-path $world --dimension overworld --chunk -1 0
& $bm chunk count --world-path $world --dimension nether --full-dimension
& $bm chunk list --world-path $world --dimension 0 --chunk-area -8 -8 16 16 --limit 50 --json
```

list 按 Z 再按 X 升序。默认每页 100 条，上限 10,000。下一页传入上一页最后一个坐标 `--after CX CZ`，不重复该项。不同调用间世界可能发生变化，分页不保证同一快照。单区块缺失返回成功和 `exists=false`，批量查询无匹配返回空列表。索引未完成或读取失败不能当作空结果。

## 3. 修改世界（提案）

默认预览，仅计算目标、已有数、缺失数和冲突，不调用暂存或提交接口。执行时追加 `--apply`。可加 `--expect-count N`，在本次打开世界后重新计算计划，预计修改数不等于 N 则拒绝执行。数量相同不保证内容相同。

```powershell
$selection = @('--world-path', $world, '--dimension', 'overworld', '--chunk-area', '-8', '-8', '16', '16')
& $bm chunk delete @selection --json
# 假设预览返回 planned=243，核对范围并备份后执行
& $bm chunk delete @selection --expect-count 243 --apply --json
& $bm chunk count @selection
```

1. 独立打开世界。数据库被占用时退出，不绕过锁。CLI 无法读取 GUI 会话中的未保存草稿。
2. 校验坐标、维度、目标数和冲突。预览到此结束。执行模式重新校验，禁止从上次运行恢复隐含状态。
3. 调用 Core 暂存。任一区块失败时，首版放弃本次全部暂存并返回失败坐标和原因。不要把已暂存数量当作落盘数量。
4. 全部成功后提交一次。无变更时成功退出。保存失败时分别报告 LevelDB 和 level.dat 状态，已落盘部分不能通过关闭世界撤销。退出后没有可供下次调用继续提交的内存缓存。

首版不支持分批提交或部分成功落盘。超大写入应在暂存前按明确的资源上限拒绝，并提示缩小选区。后续若支持分批提交，需要另行定义中断与恢复语义。

## 4. 脚本输出和退出码（提案）

默认输出英文摘要。`--json` 时 stdout 只输出一个 UTF-8 JSON 对象，日志、进度和耗时写 stderr。参数错误也遵循该约定，帮助和版本除外。机器调用按稳定字段判断，避免解析提示文字。

```json
{
  "schemaVersion": 1,
  "command": "chunk delete",
  "ok": true,
  "mode": "preview",
  "data": {
    "dimension": 0,
    "chunkArea": {"x": -8, "z": -8, "width": 16, "height": 16},
    "matched": 243,
    "missing": 13,
    "planned": 243,
    "committed": 0
  },
  "error": null
}
```

模式为 `read`、`preview` 或 `apply`。错误对象包含稳定的 `code`、英文 `message` 和可选 `details`。批量失败明细包含维度、区块坐标及原因。提交结果沿用 Core 的 `notRequested`、`pending`、`written`、`failed` 四种状态。无法确认落盘数时 `committed` 为 null。

| 退出码 | 含义 |
| --- | --- |
| 0 | 查询、预览或执行成功，包含无变更 |
| 1 | 未分类运行错误 |
| 2 | 参数、范围或配置错误 |
| 3 | 世界打开失败，包括占用和权限问题 |
| 4 | 数据读取、索引或解析失败 |
| 5 | 预期数量不符、覆盖冲突或资源上限拒绝 |
| 6 | 编辑失败，未提交 |
| 7 | 文件写入或提交失败，检查各存储状态 |
| 130 | 已响应用户中断。提交已开始时先等待实际结果，再按提交结果退出 |

现有 `export-map` 暂时保留 CLI11 参数错误码和现有输出。统一其退出码或引入 JSON 输出时需要单独说明兼容性。

## 5. 实现顺序与边界

1. **P0 只读命令**。用 CLI11 解析资源和动作，统一范围转换及输出。普通查询创建 QCoreApplication，并向 AsyncLevelLoader 显式传入配置。单点直接读取，全维度查询按需启动索引，处理完成、失败和取消。地图导出沿用 QGuiApplication。
2. **P1 编辑命令**。预览和执行复用同一份目标计算逻辑。调用加载器公开编辑入口和提交接口，遵循[编辑与提交规则](BedrockMap.md#编辑与提交规则)。准确区分缺失与读取错误后再开放补建。若 Core 无法区分两者，拒绝对不确定记录执行写入。
3. **P2 数据交换**。复用 ChunkOperator 的迁移规则和全局记录键解析。全局列表须明确报告截断，不能把 GUI 的加载上限或隐藏空地图选项当作完整查询结果。

命令层负责参数、输出、退出码和操作生命周期。业务规则留在 Core。暂不引入交互式终端、后台服务、MCP 协议或持久会话。未来需要操作已打开的 GUI 世界时，应由持有该世界的进程协调读写。
