"""Reads the levels out of easter.c, solves each one, then plays the solutions
through the real game binary and checks what it reports.

The small levels are solved here (breadth first). The large ones are beyond
that: their solutions are in test/solutions.txt (found with Festival 3.1 by
Yaron Shoham, MIT), and are proved here by playing them through the game.
"""
import re, subprocess, sys
from collections import deque
SRC, BIN = sys.argv[1], sys.argv[2]
import os
SOLUTIONS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'solutions.txt')
BFS_LIMIT = 200000  # states; past it the stored solution is used
text = open(SRC).read()
block = text[text.index('static const Level levels[] = {'):text.index('#define LEVEL_COUNT')]
levels = [re.findall(r'"([^"]*)"', part) for part in block.split('{{')[1:]]
DIRS = {'L': (-1, 0), 'R': (1, 0), 'U': (0, -1), 'D': (0, 1)}

def parse(rows):
    walls, goals, boxes, player = set(), set(), set(), None
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch == '#': walls.add((x, y))
            if ch in '.*+': goals.add((x, y))
            if ch in '$*': boxes.add((x, y))
            if ch in '@+': player = (x, y)
    return walls, goals, frozenset(boxes), player

def solve(rows):
    walls, goals, boxes, player = parse(rows)
    assert player and len(boxes) == len(goals) > 0
    start = (player, boxes); seen = {start: None}; queue = deque([start])
    while queue:
        if len(seen) > BFS_LIMIT:
            return None
        state = queue.popleft(); p, bx = state
        if bx == goals:
            out = []
            while seen[state]:
                state, k = seen[state]; out.append(k)
            return ''.join(reversed(out))
        for k, d in DIRS.items():
            n = (p[0] + d[0], p[1] + d[1])
            if n in walls: continue
            nb = bx
            if n in bx:
                m = (n[0] + d[0], n[1] + d[1])
                if m in walls or m in bx: continue
                nb = frozenset(bx - {n} | {m})
            ns = (n, nb)
            if ns not in seen:
                seen[ns] = (state, k); queue.append(ns)

def run(keys, *more):
    out = subprocess.run([BIN, '--mute', '--input', keys, '--frames', str(len(keys) + 1), *more],
                         capture_output=True, text=True).stdout.strip()
    return dict(kv.split('=') for kv in out.split())

ok = True
def check(name, cond):
    global ok
    ok &= bool(cond)
    print(('  ok   ' if cond else '  FAIL ') + name)

def until_solved(rows, moves):
    """A stored solution up to the first move that has every crate home: the
    game ends the level there, and some of Festival's go on (a crate pushed
    off and back)."""
    walls, goals, boxes, p = parse(rows)
    boxes = set(boxes)
    for n, k in enumerate(moves, 1):
        d = DIRS[k.upper()]
        q = (p[0] + d[0], p[1] + d[1])
        if q in walls:
            continue
        if q in boxes:
            m = (q[0] + d[0], q[1] + d[1])
            if m in walls or m in boxes:
                continue
            boxes.remove(q); boxes.add(m)
        p = q
        if boxes == goals:
            return moves[:n]
    return moves

# "Level N" then its moves (Festival's LURD, pushes in capitals), as written
# by Festival in its solutions.sok (only the levels solved there)
stored = {}
if os.path.exists(SOLUTIONS):
    current = None
    for line in open(SOLUTIONS):
        line = line.strip()
        if line.startswith('Level '):
            current = int(line.split()[1])
        elif line and current is not None:
            stored[current] = stored.get(current, '') + line.upper()

sols = []
N = len(levels)
for i, rows in enumerate(levels, 1):
    s = solve(rows)
    how = f"shortest solution {len(s)} moves" if s else None
    if s is None and i in stored:
        s = until_solved(rows, stored[i])
        how = f"stored solution {len(s)} moves (played below)"
    w, h = max(map(len, rows)), len(rows)
    print(f"level {i}: {w}x{h}, {sum(r.count('$') + r.count('*') for r in rows)} crates, "
          + (how or "NO SOLUTION"))
    ok &= s is not None and w <= 30 and h <= 17
    sols.append(s or '')


print("played through the game itself:")
# Every level in a row, in a few runs: one run's keys would pass Linux's
# 128 KB limit for a single argument. Each run but the last ends on the
# next level, playing; the last ends on the final screen.
runs, start = [], 0
while start < N:
    end, size = start, 0
    while end < N and (end == start or size + len(sols[end]) + 1 < 100000):
        size += len(sols[end]) + 1
        end += 1
    runs.append((start, end))
    start = end
for a, b in runs:
    keys = 'A' + 'A'.join(sols[a:b])
    r = run(keys + 'A', '--level', str(a + 1))
    if b < N:
        check(f"levels {a + 1} to {b} solved in one run lead on to level {b + 1}",
              r['state'] == '1' and r['level'] == str(b + 1))
    else:
        check(f"levels {a + 1} to {N} solved in one run end on the final screen, then A returns to the title",
              r['state'] == '0')
        r = run(keys, '--level', str(a + 1))
        check(f"final screen after level {N}", r['state'] == '3' and r['level'] == str(N))
    check(f"total moves add up (levels {a + 1} to {b})", int(r['total_moves']) == sum(map(len, sols[a:b])))
for i, s in enumerate(sols, 1):
    r = run('A' + s, '--level', str(i))
    want = '3' if i == N else '2'
    check(f"level {i} alone: solved in {len(s)} moves", r['state'] == want and r['moves'] == str(len(s)) and r['home'].split('/')[0] == r['home'].split('/')[1])
s = sols[2]
r = run('A' + s[:-1], '--level', '3')
check("one move short of the end: still playing", r['state'] == '1')
r = run('A' + s + 'B' * 5, '--level', '3')
check("moves after a level is solved are ignored", r['state'] == '2' and r['moves'] == str(len(s)))
half = s[:len(s) // 2]
r = run('A' + half + 'B' * len(half), '--level', '3')
check("undoing every move gives the starting position", r['moves'] == '0' and r['pushes'] == '0' and r['home'] == '0/2')
r = run('A' + half + 'B' * len(half) + 'B' * 3 + s, '--level', '3')
check("undo past the start does nothing, the level still solves", r['state'] == '2' and r['moves'] == str(len(s)))
r = run('A' + 'UUUU', '--level', '1')
check("two free cells then a wall: four presses make two moves", r['moves'] == '2' and r['pushes'] == '0')
r = run('A' + half + 'X', '--level', '3')
check("X once only asks", r['moves'] == str(len(half)))
r = run('A' + half + 'XX' + s, '--level', '3')
check("X twice restarts, and the level solves from the start", r['state'] == '2' and r['moves'] == str(len(s)))
r = run('A' + half + 'X' + '.' * 160 + 'X', '--level', '3')
check("X, a long pause, X: not restarted", r['moves'] == str(len(half)))
r = run('A' + 'LLLLLLLL', '--level', '4')
check("a crate against a wall cannot be pushed, nor two crates at once", r['pushes'] in ('0', '1'))
print("drawing only when something changes:")
r = run('A' + '.' * 600, '--level', '1')
check("a level left alone is drawn about twice a second, not 60 times",
      int(r['draws']) < 200)
idle = int(r['draws'])
r = run('A' + '.' * 300 + 'D' + '.' * 299, '--level', '1')
check("a move is drawn", int(r['draws']) > idle)
print("the title screen:")
r = run('')
check("starts at level 1", r['start'] == '1')
r = run('L')
check("LEFT from level 1 goes round to the last", r['start'] == str(N))
r = run(']]')
check("R1 twice: level 21", r['start'] == '21')
r = run(']' * (N // 10 + 2))
check("R1 stops at the last level", r['start'] == str(N))
r = run(']][')
check("R1, R1, L1: level 11", r['start'] == '11')
r = run('[')
check("L1 stops at the first level", r['start'] == '1')
r = run(']]RA')
check("A starts the level chosen", r['state'] == '1' and r['level'] == '22')
print("the level reached, kept between runs:")
import tempfile
saved = os.path.join(tempfile.mkdtemp(), 'easterLevel')
r = run('', '--reached', saved)
check("no file: the title starts at level 1", r['start'] == '1')
r = run('A' + sols[0] + 'A', '--reached', saved)
r = run('', '--reached', saved)
check("level 1 solved, level 2 started: the next run starts at 2", r['start'] == '2')
check("the file has the level, written whole", open(saved).read() == '2\n'
      and not os.path.exists(saved + '.tmp'))
r = run('A', '--reached', saved, '--level', str(N))
r = run('LA', '--reached', saved)
r = run('', '--reached', saved)
check("a level picked on the title and started is not reached", r['start'] == '2')
open(saved, 'w').write('40\n')
r = run('A' + sols[0] + 'A', '--reached', saved, '--level', '1')
r = run('', '--reached', saved)
check("an earlier level solved does not lower it", r['start'] == '40')
for junk in ('', 'abc', '0', str(N + 1)):
    open(saved, 'w').write(junk)
    r = run('', '--reached', saved)
    check(f"a file reading {junk!r} is level 1", r['start'] == '1')
open(saved, 'w').write('20\n')
r = run('A' + sols[-1] + 'A', '--reached', saved, '--level', str(N))
check("after the last level, the title is on the level reached", r['state'] == '0' and r['start'] == '20')
r = run('A')
check("a script without --reached keeps nothing", r['start'] == '1'
      and r['level'] == '1')
print("SELECT, the music:")
flag = os.path.join(tempfile.mkdtemp(), 'easterMusicOff')
r = run('', '--music-off', flag)
check("on by default", r['music'] == '1')
r = run('S', '--music-off', flag)
check("SELECT turns it off, kept as a flag file", r['music'] == '0' and os.path.exists(flag))
r = run('', '--music-off', flag)
check("still off at the next run", r['music'] == '0')
r = run('AUS', '--music-off', flag, '--level', '1')
check("SELECT in play turns it on again, the flag gone", r['music'] == '1' and not os.path.exists(flag)
      and r['state'] == '1')
r = run('S')
check("a script without --music-off keeps nothing", r['music'] == '0')
print("START, the menu, and the looks:")
r = run('AP', '--level', '1')
check("START in play opens the menu", r['state'] == '4')
r = run('APU', '--level', '1')
check("in the menu the D-PAD moves no one", r['moves'] == '0')
r = run('APB', '--level', '1')
check("B goes back to the level", r['state'] == '1')
r = run('APP', '--level', '1')
check("START again goes back too", r['state'] == '1')
r = run('APAU', '--level', '1')
check("A on Resume goes back, and the level plays on", r['state'] == '1' and r['moves'] == '1')
r = run('APDDA', '--level', '7')
check("Title screen: the title, on that level", r['state'] == '0' and r['start'] == '7')
r = run('A', '--level', '1')
check("Auto by default: level 1 has the first look", r['choice'] == '-1' and r['look'] == '0')
if N > 100:
    r = run('A', '--level', '101')
    check("Auto: level 101 has the second", r['look'] == '1')
    r = run('A', '--level', '100')
    check("Auto: level 100 still the first", r['look'] == '0')
r = run('APDR', '--level', '1')
check("RIGHT on Look: from Auto to the first look, kept for every level", r['choice'] == '0')
r = run('APDL', '--level', '1')
looks = int(r['choice']) + 1
check("LEFT from Auto: the last look", looks >= 2)
r = run('APDRR', '--level', '1')
check("RIGHT twice: the second look, on level 1 too", r['choice'] == '1' and r['look'] == '1')
r = run('APD' + 'R' * (looks + 1), '--level', '1')
check("round again to Auto", r['choice'] == '-1')
chosen = os.path.join(tempfile.mkdtemp(), 'easterLook')
r = run('', '--look-file', chosen)
check("no file: Auto", r['choice'] == '-1')
r = run('APDRR', '--look-file', chosen, '--level', '1')
r = run('', '--look-file', chosen)
check("the look chosen is kept for the next run", r['choice'] == '1' and r['look'] == '1')
check("its file is written whole", open(chosen).read().strip().isalpha()
      and not os.path.exists(chosen + '.tmp'))
r = run('APDL' + 'R' * looks, '--look-file', chosen, '--level', '1')
r = run('', '--look-file', chosen)
check("Auto chosen again is kept too", r['choice'] == '-1' and open(chosen).read() == 'auto\n')
for junk in ('', 'nolook', '7'):
    open(chosen, 'w').write(junk)
    r = run('', '--look-file', chosen)
    check(f"a file reading {junk!r} is Auto", r['choice'] == '-1')
r = run('APDR')
r = run('')
check("a script without --look-file keeps nothing", r['choice'] == '-1')

# Every look, in large and small cells: wall, floor, marker, crate, crate
# home and porter each in a colour of their own. Read from the game's own
# frame (level 155: cells of 20 pixels; level 2: 40).
import struct
def frame(path):
    data = open(path, 'rb').read()
    w, h = struct.unpack('<ii', data[18:26])
    row = (w * 3 + 3) & ~3
    def px(x, y):
        o = 54 + (h - 1 - y) * row + x * 3
        return data[o + 2], data[o + 1], data[o]
    return px
def mean(px, x0, y0, t):
    m = t // 5  # the middle of the cell, away from joints and shading
    pts = [px(x, y) for y in range(y0 + m, y0 + t - m) for x in range(x0 + m, x0 + t - m)]
    return tuple(sum(p[k] for p in pts) / len(pts) for k in range(3))
def far(a, b):
    return sum(abs(a[k] - b[k]) for k in range(3)) >= 24
def cells(rows):
    kind = {}
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            k = {'#': 'wall', '.': 'marker', '$': 'crate', '*': 'crate home', '@': 'porter',
                 '+': 'porter'}.get(ch)
            if ch == ' ' and 0 < y and rows[y - 1][x:x + 1] != '#' and any(
                    c in '#' for c in row[:x]) and any(c == '#' for c in row[x:]):
                k = 'floor'
            if k and k not in kind:
                kind[k] = (x, y)
    return kind
shots = tempfile.mkdtemp()
for lv in (155, 2):
    rows = levels[lv - 1]
    w, h = max(map(len, rows)), len(rows)
    t = min(40, (640 - 16) // w, (480 - 40 - 32 - 8) // h) & ~1
    ox, oy = (640 - w * t) // 2, 40 + (480 - 40 - 32 - h * t) // 2
    kinds = cells(rows)
    for n in range(looks):
        path = os.path.join(shots, f'{lv}-{n}.bmp')
        # each look picked through the menu, then back to the level
        r = run('AB' + 'PD' + 'R' * (n + 1) + 'B', '--level', str(lv), '--snapshot', path)
        px = frame(path)
        got = {k: mean(px, ox + x * t, oy + y * t, t) for k, (x, y) in kinds.items()}
        pairs = [(a, b) for a in got for b in got if a < b]
        bad = [f"{a}/{b}" for a, b in pairs if not far(got[a], got[b])]
        check(f"look {n}, {t}-pixel cells: {', '.join(sorted(got))} told apart"
              + (f" (not: {', '.join(bad)})" if bad else ""), not bad and r['choice'] == str(n))
print("ALL OK" if ok else "SOMETHING FAILED")
sys.exit(0 if ok else 1)
