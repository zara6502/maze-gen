import json
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()

def run_case(algorithm, extra=()):
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(tmp) / "out"
        subprocess.run([
            str(exe), "--algorithm", algorithm, "--width", "35", "--height", "27",
            "--count", "3", "--seed", "12345", "--braid", "20",
            "--exit-side", "right", "--out", str(out), *extra
        ], check=True, capture_output=True, text=True)
        for i in range(1, 4):
            stem = f"maze_{i:06d}"
            grid = (out / f"{stem}.txt").read_text().splitlines()
            meta = json.loads((out / f"{stem}.json").read_text())
            assert len(grid) == 27 and all(len(row) == 35 for row in grid)
            assert sum(row.count("E") for row in grid) == 1
            assert sum(row.count("S") for row in grid) == 1
            assert meta["format_version"] == 2
            assert meta["width"] == 35 and meta["height"] == 27
            assert meta["map_file"] == f"{stem}.txt"
            assert meta["exit"]["side"] == "right"
            assert meta["passages"] >= 17 * 13 - 1

def run_even_dimensions():
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(tmp) / "out"
        subprocess.run([
            str(exe), "--algorithm", "dfs", "--width", "36", "--height", "28",
            "--count", "1", "--seed", "12345", "--exit-side", "bottom", "--out", str(out)
        ], check=True, capture_output=True, text=True)
        grid = (out / "maze_000001.txt").read_text().splitlines()
        meta = json.loads((out / "maze_000001.json").read_text())
        assert len(grid) == 28 and all(len(row) == 36 for row in grid)
        assert meta["width"] == 36 and meta["height"] == 28
        assert meta["exit"]["side"] == "bottom"
        assert grid[-1][meta["exit"]["x"]] == " "

def run_minimum_dimensions():
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(tmp) / "out"
        subprocess.run([
            str(exe), "--algorithm", "dfs", "--width", "3", "--height", "3",
            "--count", "1", "--seed", "7", "--exit-side", "right", "--out", str(out)
        ], check=True, capture_output=True, text=True)
        grid = (out / "maze_000001.txt").read_text().splitlines()
        meta = json.loads((out / "maze_000001.json").read_text())
        assert len(grid) == 3 and all(len(row) == 3 for row in grid)
        assert sum(row.count("E") for row in grid) == 1
        assert meta["width"] == 3 and meta["height"] == 3

for algorithm in ("dfs", "prim", "rooms"):
    run_case(algorithm, ("--room-density", "40", "--room-min", "2", "--room-max", "4"))
run_even_dimensions()
run_minimum_dimensions()
print("smoke tests passed")
