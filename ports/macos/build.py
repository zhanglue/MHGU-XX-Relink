#!/usr/bin/env python3
"""Build Relink in an isolated source workspace with the macOS overlay."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

PORT = Path(__file__).resolve().parent
ROOT = PORT.parent.parent
WORK = PORT / '.work'
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('target', choices=['prepare', 'deps', 'gen', 'build', 'app'], default='app', nargs='?')
p.add_argument('--game', type=Path, default=ROOT.parent / 'Resource')
p.add_argument('-j', type=int, default=min(os.cpu_count() or 4, 10))
a = p.parse_args()
WORK.mkdir(exist_ok=True)
# Copy tracked sources only: never ingest game data or build products.
files = subprocess.check_output(['git', 'ls-files', '-z'], cwd=ROOT).decode().split('\0')
for name in files:
    if not name or name.startswith('ports/'):
        continue
    src, dst = ROOT / name, WORK / name
    if not src.is_file():
        continue
    dst.parent.mkdir(parents=True, exist_ok=True)
    if not dst.exists() or src.read_bytes() != dst.read_bytes():
        shutil.copy2(src, dst)
for src in (PORT / 'overlay').rglob('*'):
    if src.is_file():
        dst = WORK / src.relative_to(PORT / 'overlay')
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
if a.target == 'prepare':
    print(WORK)
    raise SystemExit
if a.target in ('gen', 'build') and (not (a.game / 'exefs/main').is_file() or not (a.game / 'romfs').is_dir()):
    p.error('--game must contain exefs/main and romfs/')
target = {'deps': 'macos-deps', 'build': 'all'}.get(a.target, a.target)
subprocess.run(['make', f'-j{a.j}', target, f'GAME={os.path.relpath(a.game.resolve(), WORK)}'], cwd=WORK, check=True)
