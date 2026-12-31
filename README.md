<h1 align="center"><img src="./BedrockMap.svg" width="36" alt=""> BedrockMap</h1>

<p align="center">
  <a href="https://github.com/bedrock-dev/BedrockMap/releases"><img src="https://img.shields.io/github/v/release/bedrock-dev/BedrockMap" alt="Latest release"></a>
  <a href="./LICENSE"><img src="https://img.shields.io/github/license/bedrock-dev/BedrockMap" alt="License"></a>
</p>

<p align="center">
  <a href="https://github.com/bedrock-dev/BedrockMap/releases/latest"><strong>Download the latest release</strong></a> ·
  <a href="https://bedrock-dev.github.io/en/bm/guide/">User guide</a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="./CHANGELOG.md">Changelog</a> ·
  <a href="https://qm.qq.com/q/3KJZZCkDbW">Join the QQ group</a> ·
  <a href="./README.zh-CN.md">简体中文</a>
</p>

<p align="center">
  <a href="./imgs/banner.png"><img src="./imgs/banner.png" width="100%" alt="Top-down view of rivers, forests, and entity markers in BedrockMap"></a>
</p>

BedrockMap is an open-source map editor for Minecraft Bedrock Edition built with Qt 6 and C++20. It supports worlds from both the international and NetEase editions of Bedrock 1.2 and later.

BedrockMap reads and writes LevelDB world data directly. You can explore the Overworld, the Nether, the End, and custom dimensions, inspect and edit chunks, entities, and NBT data, and copy chunks between worlds in the same workspace. The 3D view lets you preview and export structures.

## Getting started

1. Download the package for your platform from [GitHub Releases](https://github.com/bedrock-dev/BedrockMap/releases/latest). BedrockMap requires Windows 10 or later or Android 9 or later (`arm64-v8a`). A [web version](https://bedrock-dev.github.io/bm/web/) (experimental) is also available.
2. Close Minecraft and back up your world. On the welcome screen, select the world folder containing `level.dat` and `db/`, or open a `.mcworld` file. On Windows, you can also drag a folder or file into the window.
3. Select chunks in the top-down view. On Windows, hold down the middle mouse button and drag. On Android, tap the selection button in the lower-left corner, then drag with one finger.
4. Right-click or long-press the selection to open a menu where you can copy chunks, save a screenshot, or open the 3D view.

## Features

- Open multiple worlds, NBT files, and `.mcstructure` files at once. Each session retains its own view and edits when you switch between sessions.
- Read and edit worlds from the international and NetEase editions. On Windows and Android, BedrockMap automatically scans common world folders. You can add custom search paths.
- Switch between top-down and oblique views to explore terrain, biomes, and caves across dimensions. View a fixed Y level or enter immersive mode.
- Display villages, slime chunks, players, and portals. Select a player or portal marker to open its NBT record.
- Filter the map by block, entity, or biome. Use wildcards in block and entity names and reuse filter presets across worlds.
- Copy chunks between worlds and preview and adjust their placement before pasting. Inspect entities, block entities, and scheduled ticks in the chunk editor.
- Adjust selections one block at a time in the 3D view, import and export `.mcstructure` files, and export GLB models.
- Edit `level.dat`, player inventories, villages, and map item data in the NBT editor. Use the world data manager to search LevelDB records by key, inspect data in hexadecimal, and export raw values.
- Save a selection as a PNG image or use the command line to batch export dimension maps, XYZ tiles, and offline map viewers.

## Screenshots

### Desktop

<table>
  <tr>
    <td width="50%" align="center">
      <a href="./imgs/world-map.png"><img src="./imgs/world-map.png" width="100%" alt="Top-down map"></a><br>
      Top-down map
    </td>
    <td width="50%" align="center">
      <a href="./imgs/world-map-obique.png"><img src="./imgs/world-map-obique.png" width="100%" alt="Oblique map"></a><br>
      Oblique map
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <a href="./imgs/voxel-view.png"><img src="./imgs/voxel-view.png" width="100%" alt="3D voxel preview"></a><br>
      3D voxel preview
    </td>
    <td width="50%" align="center">
      <a href="./imgs/chunk-editor.png"><img src="./imgs/chunk-editor.png" width="100%" alt="Chunk editor"></a><br>
      Chunk editor
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <a href="./imgs/world-map-caves.png"><img src="./imgs/world-map-caves.png" width="100%" alt="Cave map"></a><br>
      Cave map
    </td>
    <td width="50%" align="center">
      <a href="./imgs/global-data-editor.png"><img src="./imgs/global-data-editor.png" width="100%" alt="Global data editor"></a><br>
      Global data editor
    </td>
  </tr>
</table>

### Android

<table>
  <tr>
    <td width="25%" align="center">
      <a href="./imgs/android-world-map.png"><img src="./imgs/android-world-map.png" width="100%" alt="World map"></a><br>
      World map
    </td>
    <td width="25%" align="center">
      <a href="./imgs/android-biome.png"><img src="./imgs/android-biome.png" width="100%" alt="Biomes"></a><br>
      Biomes
    </td>
    <td width="25%" align="center">
      <a href="./imgs/android-nbt-editor.png"><img src="./imgs/android-nbt-editor.png" width="100%" alt="NBT editor"></a><br>
      NBT editor
    </td>
    <td width="25%" align="center">
      <a href="./imgs/android-multi-sessions.png"><img src="./imgs/android-multi-sessions.png" width="100%" alt="Multiple sessions"></a><br>
      Multiple sessions
    </td>
  </tr>
</table>

## Building

Building BedrockMap requires Qt 6 and a C++20 compiler. To build and run the Windows desktop app, run the following commands.

```powershell
git clone --recursive https://github.com/bedrock-dev/BedrockMap.git
cd BedrockMap
.\scripts\build.ps1
.\scripts\run.ps1
```

## Contributing

Report bugs and request features through [GitHub Issues](https://github.com/bedrock-dev/BedrockMap/issues).

## License

BedrockMap is licensed under the [GNU Affero General Public License v3.0](./LICENSE).

## Acknowledgments

- [bedrock level](https://github.com/bedrock-dev/bedrock-level) provides read and write access to Bedrock worlds.
- [Minecraft Wiki](https://minecraft.wiki/) provides mob, NBT, and block entity icons.
