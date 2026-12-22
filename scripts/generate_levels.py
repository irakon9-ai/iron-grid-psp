from pathlib import Path
import random

OUT_HEADER = Path("src/embedded_levels.hpp")
OUT_HEADER.parent.mkdir(parents=True, exist_ok=True)

lines = [
    "#pragma once",
    "namespace embedded {",
    "constexpr int STAGE_COUNT = 100;",
    "inline const char* const kStages[STAGE_COUNT][13] = {",
]

for stage in range(1, 101):
    rng = random.Random(199000 + stage)
    grid = [["." for _ in range(13)] for _ in range(13)]

    brick_chance = min(0.28 + stage * 0.0025, 0.48)
    steel_chance = 0.02 if stage < 10 else min(0.03 + stage * 0.0012, 0.14)
    water_chance = 0.0 if stage < 5 else min(0.02 + stage * 0.0008, 0.09)
    bush_chance = 0.04 if stage < 3 else min(0.05 + stage * 0.0008, 0.12)

    for y in range(1, 11):
        for x in range(7):
            roll = rng.random()
            if roll < steel_chance:
                tile = "@"
            elif roll < steel_chance + brick_chance:
                tile = "#"
            elif roll < steel_chance + brick_chance + water_chance and 3 <= y <= 8:
                tile = "~"
            elif roll < steel_chance + brick_chance + water_chance + bush_chance:
                tile = "%"
            else:
                tile = "."
            grid[y][x] = tile
            grid[y][12 - x] = tile

    for sx, sy in [(0, 0), (6, 0), (12, 0), (0, 1), (6, 1), (12, 1)]:
        grid[sy][sx] = "."

    for y in range(10, 13):
        for x in range(4, 9):
            grid[y][x] = "."
    for bx, by in [(5, 10), (6, 10), (7, 10), (5, 11), (7, 11), (5, 12), (7, 12)]:
        grid[by][bx] = "#"
    grid[11][6] = "B"

    lines.append("    {")
    for row in grid:
        lines.append(f'        "{"".join(row)}",')
    lines.append("    },")

lines.extend([
    "};",
    "} // namespace embedded",
    "",
])

OUT_HEADER.write_text("\n".join(lines), encoding="utf-8")
