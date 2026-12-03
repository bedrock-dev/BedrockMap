# Benchmark Guide

These benchmarks call production loader code from a console executable. They do
not launch the Qt Quick application or render to a window.

## Build

Set `QT_ROOT`, make sure the MinGW compiler is available in `PATH`, then build
the benchmark target:

```powershell
cmake --build build --target BedrockMapBenchmark --config Debug
```

The executable is written to:

```text
build/benchmark/BedrockMapBenchmark.exe
```

## Run

`scripts/run_benchmark.ps1` configures the required `PATH` entries and forwards
all arguments to the executable:

```powershell
.\scripts\run_benchmark.ps1 <command> <world-path>
```

Quote world paths that contain spaces. The world should not be open in
BedrockMap or Minecraft while it is being benchmarked, because LevelDB uses a
database lock.

Every benchmark runs 1 warm-up and 3 measured passes. Wall-clock output is
reported as minimum, median, mean and maximum.

## chunkcoords-read

Measures the production `ChunkCoordsIndex::load()` path without constructing
chunk objects or rendering.

```powershell
.\scripts\run_benchmark.ps1 chunkcoords-read `
    "C:\path\to\world"
```

Useful output includes key and chunk counts, scan time, index-ready time,
determinism and wall time. These are warm-cache measurements unless the
operating-system file cache is cleared between invocations.

## mcworld-export

Measures the production `.mcworld` ZIP creation path using `NeverCompress`.
Temporary output is handled by the benchmark and is not intended as an
application export test.

```powershell
.\scripts\run_benchmark.ps1 mcworld-export `
    "C:\path\to\world"
```

Use this benchmark for ZIP packing or compression changes. It does not measure
map loading or rendering.

## region-bake

Measures the production `LoadRegionTask`, including LevelDB chunk reads,
terrain extraction, actor extraction, region cache construction and tile
generation. It automatically selects the first non-empty Overworld region,
then falls back to the first non-empty custom or other-dimension region.

Run:

```powershell
.\scripts\run_benchmark.ps1 region-bake `
    "C:\path\to\world"
```

The benchmark uses the production tile configuration with 1 block per texel,
layer 0, 1 warm-up run and 3 measured runs.

Output includes:

- Chunk count and whether the region contains chunks
- Total wall-clock distribution
- Mean load and terrain-plus-tile phases
- Mean load breakdown for raw LevelDB reads, subchunk decoding, biome decoding, actor decoding and other chunk data
- Color and surface tile dimensions
- Tile content hash used for determinism checks
- Process peak resident memory

