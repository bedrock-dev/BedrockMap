<h1 align="center"><img src="./BedrockMap.svg" width="36" alt=""> BedrockMap</h1>

<p align="center">
  <a href="https://github.com/bedrock-dev/BedrockMap/releases"><img src="https://img.shields.io/github/v/release/bedrock-dev/BedrockMap" alt="最新发布版本"></a>
  <a href="./LICENSE"><img src="https://img.shields.io/github/license/bedrock-dev/BedrockMap" alt="开源许可证"></a>
</p>

<p align="center">
  <a href="https://github.com/bedrock-dev/BedrockMap/releases/latest"><strong>下载最新版</strong></a> ·
  <a href="https://bedrock-dev.github.io/bm/guide/">使用教程</a> ·
  <a href="#截图展示">截图</a> ·
  <a href="./CHANGELOG.md">更新日志</a> ·
  <a href="https://qm.qq.com/q/3KJZZCkDbW">加入 QQ 群</a> ·
  <a href="./README.md">English</a>
</p>

<p align="center">
  <a href="./imgs/banner.png"><img src="./imgs/banner.png" width="100%" alt="BedrockMap 俯视地图中的河道、森林和实体标记"></a>
</p>

BedrockMap 是一款基于 Qt 6 和 C++20 开发的开源 Minecraft 基岩版地图编辑器，支持基岩版 1.2 及以上版本的国际版和网易版存档。

BedrockMap 直接读写 LevelDB 格式的世界存档，可浏览主世界、下界、末地及自定义维度的地图，查看和编辑区块、实体及 NBT 数据。通过多会话工作区，可以在多个世界之间复制区块，并在 3D 视图中预览和导出建筑结构。

## 第一次使用

1. 从 [GitHub Releases](https://github.com/bedrock-dev/BedrockMap/releases/latest) 下载对应平台的版本。系统要求为 Windows 10 及以上版本或 Android 9 及以上版本（arm64-v8a）。另提供[网页版](https://bedrock-dev.github.io/bm/web/)（实验性）。
2. 关闭 Minecraft 并备份存档。在欢迎页选择包含 `level.dat` 和 `db/` 的世界目录，或打开 `.mcworld` 文件。Windows 端也支持将目录或文件拖入窗口。
3. 在俯视图中框选区块。Windows 端按住鼠标中键拖动，Android 端点击左下角的选区按钮后单指拖动。
4. 右键单击或长按选区，打开菜单，选择复制区块、保存截图或进入 3D 视图。

## 主要功能

- 支持多会话，可同时打开多个世界、NBT 文件和 `.mcstructure` 结构文件。切换会话时，各自的视图和编辑进度独立保留。
- 支持读取和编辑国际版及网易版存档。Windows 和 Android 端可自动扫描常用存档目录，也可手动添加扫描路径。
- 在俯视与斜视之间切换，浏览各维度的地形、生物群系和洞穴。支持固定 Y 层和沉浸模式。
- 显示村庄、史莱姆区块、玩家和传送门。点击玩家或传送门标记可打开对应的 NBT 记录。
- 按方块、实体或生物群系筛选地图。方块和实体名称支持通配符，过滤预设可跨存档使用。
- 跨存档复制区块，粘贴前可预览并调整位置。区块编辑器支持查看实体、方块实体和计划刻。
- 在 3D 视图中以方块为单位调整选区，导入或导出 `.mcstructure` 结构文件，导出 GLB 模型。
- 使用 NBT 编辑器修改 `level.dat`、玩家物品栏、村庄和地图物品数据。世界数据管理器支持按键名搜索 LevelDB 记录、查看十六进制数据及导出原始值。
- 将选区保存为 PNG 图片，或通过命令行批量导出各维度的地图、XYZ 瓦片及离线浏览页面。

## 截图展示

### 桌面端

<table>
  <tr>
    <td width="50%" align="center">
      <a href="./imgs/world-map.png"><img src="./imgs/world-map.png" width="100%" alt="俯视地图"></a><br>
      俯视地图
    </td>
    <td width="50%" align="center">
      <a href="./imgs/world-map-obique.png"><img src="./imgs/world-map-obique.png" width="100%" alt="斜视地图"></a><br>
      斜视地图
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <a href="./imgs/voxel-view.png"><img src="./imgs/voxel-view.png" width="100%" alt="3D 体素预览"></a><br>
      3D 体素预览
    </td>
    <td width="50%" align="center">
      <a href="./imgs/chunk-editor.png"><img src="./imgs/chunk-editor.png" width="100%" alt="区块编辑器"></a><br>
      区块编辑器
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <a href="./imgs/world-map-caves.png"><img src="./imgs/world-map-caves.png" width="100%" alt="洞穴地图"></a><br>
      洞穴地图
    </td>
    <td width="50%" align="center">
      <a href="./imgs/global-data-editor.png"><img src="./imgs/global-data-editor.png" width="100%" alt="全局数据编辑器"></a><br>
      全局数据编辑器
    </td>
  </tr>
</table>

### Android

<table>
  <tr>
    <td width="25%" align="center">
      <a href="./imgs/android-world-map.png"><img src="./imgs/android-world-map.png" width="100%" alt="世界地图"></a><br>
      世界地图
    </td>
    <td width="25%" align="center">
      <a href="./imgs/android-biome.png"><img src="./imgs/android-biome.png" width="100%" alt="生物群系"></a><br>
      生物群系
    </td>
    <td width="25%" align="center">
      <a href="./imgs/android-nbt-editor.png"><img src="./imgs/android-nbt-editor.png" width="100%" alt="NBT 编辑器"></a><br>
      NBT 编辑器
    </td>
    <td width="25%" align="center">
      <a href="./imgs/android-multi-sessions.png"><img src="./imgs/android-multi-sessions.png" width="100%" alt="多会话"></a><br>
      多会话
    </td>
  </tr>
</table>

## 构建

构建需要 Qt 6 和支持 C++20 的编译器。以下命令用于构建和运行 Windows 桌面端。

```powershell
git clone --recursive https://github.com/bedrock-dev/BedrockMap.git
cd BedrockMap
.\scripts\build.ps1
.\scripts\run.ps1
```

## 参与贡献

欢迎通过 [Issues](https://github.com/bedrock-dev/BedrockMap/issues) 提交 Bug 报告和功能建议。

## 许可证

BedrockMap 采用 [GNU Affero General Public License v3.0](./LICENSE) 许可协议。

## 致谢

- [bedrock level](https://github.com/bedrock-dev/bedrock-level) 负责读写基岩版存档
- [Minecraft Wiki](https://minecraft.wiki/) 提供生物、NBT 和方块实体图标
