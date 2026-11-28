# maze-gen

A small, deterministic maze generator intended for repeatable solver benchmarks and scripted dataset creation.

## Features

- **DFS** — randomized depth-first search (recursive backtracker).
- **Prim** — randomized frontier-based Prim generator.
- **Rooms** — DFS maze with randomly carved rectangular open rooms.
- **Braiding** — optional extra passages to reduce dead ends.
- Configurable dimensions, exit side, room density and room sizes.
- Reproducible batches from a 64-bit base seed.
- ASCII maps, portable PGM previews and one JSON metadata file per maze.
- CMake build; no third-party dependencies.

## Build

### Windows (MSYS2 UCRT64)

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Linux / macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Run tests:

```bash
ctest --test-dir build --output-on-failure
```

## Quick start

Generate 100 DFS mazes, each with an exact 101×101 output map:

```bash
./build/maze-gen --algorithm dfs --width 101 --height 101 --count 100 --seed 1 --out output/dfs
```

Generate another exact 101×101 output map with braided passages:

```bash
./build/maze-gen --algorithm prim --width 101 --height 101 --count 100 --seed 1 --braid 25 --out output/prim
```

Generate exact 101×101 room-heavy maps and PGM previews:

```bash
./build/maze-gen --algorithm rooms --width 101 --height 101 --count 50 --seed 9001 --room-density 60 --room-min 3 --room-max 8 --format both --out output/rooms
```

## CLI

| Option | Default | Description |
|---|---:|---|
| `--algorithm dfs\|prim\|rooms` | `dfs` | Generation algorithm |
| `--width N` | 51 | Exact output map width in characters |
| `--height N` | 51 | Exact output map height in characters |
| `--count N` | 1 | Number of maps |
| `--seed N` | 1 | 64-bit base seed |
| `--braid 0..100` | 0 | Percentage chance to open a passage from each dead end |
| `--exit-side any\|top\|right\|bottom\|left` | `any` | Boundary side containing the exit |
| `--room-density 0..100` | 25 | Room carving intensity (rooms algorithm only) |
| `--room-min N` | 2 | Minimum room width/height in logical cells |
| `--room-max N` | 5 | Maximum room width/height in logical cells |
| `--format ascii\|pgm\|both` | `ascii` | Map output format |
| `--out DIR` | `mazes` | Output directory |
| `--help` | | Print help |

Width and height are independent and describe the exact output dimensions. A request for `--width 83 --height 43` creates a text map with exactly 83 columns and 43 rows. Odd and even dimensions are accepted. The generator's internal cell-and-wall representation is an implementation detail.

## Output format

Each generated maze has a matching set of files:

- `maze_000001.txt` — ASCII map: `#` wall, space passage, `S` start, `E` exit.
- `maze_000001.json` — generation parameters, seed, start/exit map coordinates, internal cell-grid dimensions (`cell_width`, `cell_height`), passage count, exact map dimensions (`width`, `height`, also repeated as `map_width`, `map_height`), and the relative `map_file` name.
- `maze_000001.pgm` — optional grayscale preview (`--format pgm` or `both`).

The ASCII map uses a conventional wall-and-passage grid. `width` and `height` always refer to the emitted text map, not the internal generator graph. Internal cell coordinates are available separately in the JSON metadata. The exit cell is marked with a single `E`; the wall immediately outside that cell is opened. The start is marked with `S` and is the cell farthest from the exit in passage distance.

For solver benchmarks, the map is intentionally plain text and does not encode solver-specific rules. A consumer can treat `#` as blocked and every other character as traversable, or use the JSON coordinates when it needs explicit start/exit metadata.

## Reproducibility

The same build, options and base seed produce the same batch. The metadata JSON records exact output width/height, internal cell_width/cell_height, the map_file name, and the per-map seed. Each map gets a derived seed:

`base_seed + index × 0x9E3779B97F4A7C15` (64-bit unsigned arithmetic).

Metadata format version 2 records the generator version, per-map seed, `map_file`, and exact exported dimensions. A solver can accept this JSON description and locate the matching ASCII map without reconstructing the filename. Reproducibility across different generator versions is not guaranteed.

## Current scope

This is the first usable baseline. It deliberately keeps the file format and dependencies simple. Additional generators and statistics can be added without changing the existing ASCII map contract.
