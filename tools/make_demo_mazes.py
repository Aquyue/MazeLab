"""一次性地生成 data/ 下的两份示例迷宫，并自检结构与机制配对。

产出：
  data/demo_perfect.maze.json   基础完美迷宫
  data/demo_mechanics.maze.json 含全部 6 种机制、结构合法且按路径顺序配对的迷宫

用法：
  python tools/make_demo_mazes.py
"""

import json
import os
import random
from collections import deque

UP, RIGHT, DOWN, LEFT = 1, 2, 4, 8
MOVES = [(-1, 0, UP, DOWN), (0, 1, RIGHT, LEFT), (1, 0, DOWN, UP), (0, -1, LEFT, RIGHT)]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def blank(rows, cols):
    return [[15] * cols for _ in range(rows)]


def carve(walls, a, b):
    (r1, c1), (r2, c2) = a, b
    for dr, dc, forward, backward in MOVES:
        if (r1 + dr, c1 + dc) == b:
            walls[r1][c1] &= ~forward
            walls[r2][c2] &= ~backward
            return
    raise ValueError("endpoints are not adjacent")


def kruskal(rows, cols, seed):
    rng = random.Random(seed)
    walls = blank(rows, cols)
    edges = []
    for r in range(rows):
        for c in range(cols):
            if c + 1 < cols:
                edges.append(((r, c), (r, c + 1)))
            if r + 1 < rows:
                edges.append(((r, c), (r + 1, c)))
    rng.shuffle(edges)
    parent = list(range(rows * cols))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    accepted = 0
    for a, b in edges:
        ra = find(a[0] * cols + a[1])
        rb = find(b[0] * cols + b[1])
        if ra == rb:
            continue
        parent[rb] = ra
        carve(walls, a, b)
        accepted += 1
        if accepted == rows * cols - 1:
            break
    return walls


def neighbours(walls, rows, cols, cell):
    r, c = cell
    out = []
    for dr, dc, forward, _ in MOVES:
        if walls[r][c] & forward:
            continue
        nr, nc = r + dr, c + dc
        if 0 <= nr < rows and 0 <= nc < cols:
            out.append((nr, nc))
    return out


def path_cells(walls, rows, cols, start, goal):
    previous = {start: None}
    queue = deque([start])
    while queue:
        current = queue.popleft()
        if current == goal:
            break
        for nxt in neighbours(walls, rows, cols, current):
            if nxt not in previous:
                previous[nxt] = current
                queue.append(nxt)
    if goal not in previous:
        raise RuntimeError("base maze has no path from start to goal")
    trail = []
    cursor = goal
    while cursor is not None:
        trail.append(cursor)
        cursor = previous[cursor]
    return list(reversed(trail))


def validate(rows, cols, walls, specials, start, goal):
    assert len(walls) == rows and all(len(row) == cols for row in walls), "walls shape"
    for r in range(rows):
        for c in range(cols):
            if not 0 <= walls[r][c] <= 15:
                raise AssertionError("wall bits out of range")
            for dr, dc, forward, backward in MOVES:
                nr, nc = r + dr, c + dc
                bit = bool(walls[r][c] & forward)
                if not (0 <= nr < rows and 0 <= nc < cols):
                    if not bit:
                        raise AssertionError(f"open exterior wall at {(r, c)}")
                    continue
                if bit != bool(walls[nr][nc] & backward):
                    raise AssertionError(f"asymmetric walls at {(r, c)}")
    seen = {start}
    queue = deque([start])
    edges = 0
    while queue:
        current = queue.popleft()
        for nxt in neighbours(walls, rows, cols, current):
            edges += 1
            if nxt not in seen:
                seen.add(nxt)
                queue.append(nxt)
    if len(seen) != rows * cols or edges // 2 != rows * cols - 1:
        raise AssertionError("base maze is not a perfect maze")
    occupied = set()
    keys, doors, switches, gates, portals = set(), set(), set(), set(), {}
    for item in specials:
        at = tuple(item["at"])
        if at in occupied:
            raise AssertionError("duplicate special cell")
        if at in (start, goal):
            raise AssertionError("special on start/goal")
        occupied.add(at)
        kind = item["kind"]
        if kind == "key":
            keys.add(item["id"])
        elif kind == "door":
            doors.add(item["id"])
        elif kind == "switch":
            switches.add(item["id"])
        elif kind == "gate":
            gates.add(item["id"])
        elif kind == "portal":
            portals.setdefault(item["id"], []).append(at)
        elif kind == "trap":
            assert 1 <= item["penalty"] <= 99, "trap penalty"
        else:
            raise AssertionError(f"unknown kind {kind}")
    if keys != doors:
        raise AssertionError("door without matching key")
    if switches != gates:
        raise AssertionError("gate without matching switch")
    for pair in portals.values():
        if len(pair) != 2:
            raise AssertionError("portal must have exactly two endpoints")


def dumps(payload):
    lines = ["{"]
    lines.append('  "schemaVersion": %d,' % payload["schemaVersion"])
    lines.append('  "id": %s,' % json.dumps(payload["id"], ensure_ascii=False))
    lines.append('  "rows": %d,' % payload["rows"])
    lines.append('  "cols": %d,' % payload["cols"])
    lines.append('  "seed": %d,' % payload["seed"])
    lines.append('  "generator": %s,' % json.dumps(payload["generator"]))
    lines.append('  "start": [%d, %d],' % tuple(payload["start"]))
    lines.append('  "goal": [%d, %d],' % tuple(payload["goal"]))
    lines.append('  "walls": [')
    rows = payload["walls"]
    for index, row in enumerate(rows):
        tail = "," if index + 1 < len(rows) else ""
        lines.append("    [" + ", ".join(str(value) for value in row) + "]" + tail)
    lines.append("  ],")
    specials = payload["specials"]
    if not specials:
        lines.append('  "specials": []')
    else:
        lines.append('  "specials": [')
        for index, item in enumerate(specials):
            body = json.dumps(item, ensure_ascii=False)
            tail = "," if index + 1 < len(specials) else ""
            lines.append("    " + body + tail)
        lines.append("  ]")
    lines.append("}")
    return "\n".join(lines) + "\n"


def dump(path, payload):
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(dumps(payload))


def build(rows, cols, seed, maze_id, mechanics, generator="Kruskal", start=(0, 0)):
    goal = (rows - 1, cols - 1)
    walls = kruskal(rows, cols, seed)
    specials = []
    if mechanics:
        trail = path_cells(walls, rows, cols, start, goal)
        index = lambda ratio: trail[max(1, min(len(trail) - 2, int(len(trail) * ratio)))]
        key_at = index(0.20)
        door_at = index(0.70)
        switch_at = index(0.10)
        gate_at = index(0.55)
        chosen = {key_at, door_at, switch_at, gate_at}
        if len(chosen) != 4:
            raise RuntimeError("path too short to place all mechanisms")
        specials.append({"kind": "key", "at": list(key_at), "id": 0})
        specials.append({"kind": "door", "at": list(door_at), "id": 0})
        specials.append({"kind": "switch", "at": list(switch_at), "id": 0})
        specials.append({"kind": "gate", "at": list(gate_at), "id": 0})
        trail_set = set(trail)
        off_path = [
            (r, c)
            for r in range(rows)
            for c in range(cols)
            if (r, c) not in trail_set and (r, c) not in (start, goal)
        ]
        if len(off_path) < 3:
            raise RuntimeError("not enough off-path cells for portal/trap")
        trap_at = off_path[len(off_path) // 2]
        portal_a = off_path[0]
        portal_b = off_path[-1]
        if len({trap_at, portal_a, portal_b}) != 3:
            raise RuntimeError("off-path cells collide")
        specials.append({"kind": "portal", "at": list(portal_a), "id": 0})
        specials.append({"kind": "portal", "at": list(portal_b), "id": 0})
        specials.append({"kind": "trap", "at": list(trap_at), "penalty": 4})
        specials.sort(key=lambda item: (item["at"][0], item["at"][1]))
    validate(rows, cols, walls, specials, start, goal)
    return {
        "schemaVersion": 1,
        "id": maze_id,
        "rows": rows,
        "cols": cols,
        "seed": seed,
        "generator": generator,
        "start": [start[0], start[1]],
        "goal": [goal[0], goal[1]],
        "walls": walls,
        "specials": specials,
    }


def main():
    data_dir = os.path.join(ROOT, "data")
    os.makedirs(data_dir, exist_ok=True)
    perfect = build(10, 10, 42, "demo_perfect_10x10", mechanics=False)
    dump(os.path.join(data_dir, "demo_perfect.maze.json"), perfect)
    mechanics = build(10, 10, 7, "demo_mechanics_10x10", mechanics=True)
    dump(os.path.join(data_dir, "demo_mechanics.maze.json"), mechanics)
    print("demo_perfect.maze.json  : 10x10, seed 42, specials 0")
    print("demo_mechanics.maze.json: 10x10, seed 7, specials",
          len(mechanics["specials"]))
    print("both files passed symmetry / exterior / perfect-maze / pairing checks")


if __name__ == "__main__":
    main()
