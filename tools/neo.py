"""Makes the ROM sets GunRun reads (mslug.zip, mslug3.zip ...) from .neo files, one file for a whole cartridge.

    tools/neo.py FROM [TO]

FROM: a .neo file, or a folder with some. TO: where the zips go, without it roms/ beside this folder's parent, which git
leaves alone. Which game a file is stands in its header. Of several versions of a game (AES, MVS, JAMMA) the one GunRun
knows is taken: every chip has to have the CRC-32 in docs/ROMS.md, or no zip is written. A zip that is there stays.
neogeo.zip is not in a .neo file: it has to be put there by hand. The work is done by tools/neo/neo.cpp, built here
first; the .neo files are only read.
"""
import os
import re
import subprocess
import sys
import tempfile
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
# The cartridge's number (NGH) in the header
SETS = {0x201: 'mslug', 0x241: 'mslug2', 0x250: 'mslugx', 0x256: 'mslug3', 0x263: 'mslug4', 0x268: 'mslug5'}


def number(file):
    """The cartridge's number, None if it isn't a .neo file"""
    with open(file, 'rb') as opened:
        header = opened.read(0x30)
    return int.from_bytes(header[0x28:0x2C], 'little') if len(header) == 0x30 and header[:4] == b'NEO\1' else None


def build(folder):
    program = Path(folder) / 'neo'
    environment = {name: value for name, value in os.environ.items() if name != 'SDKROOT' or value}
    subprocess.run(['clang++', '-std=c++20', '-O2', HERE / 'neo/neo.cpp', '-lz', '-o', program], check=True,
                   env=environment)
    return program


def names():
    """The chips' names in docs/ROMS.md by their CRC-32: the translators look for some by name"""
    listed = re.findall(r'^\| `(\S+)` \| `([0-9a-f]{8})` \|$', (HERE.parent / 'docs/ROMS.md').read_text('utf8'), re.M)
    return {int(crc, 16): name for name, crc in listed}


def pack(folder, target):
    """The chips in one zip, always the same bytes"""
    part, listed = target.with_suffix('.part'), names()
    chips = {}
    for file in Path(folder).iterdir():
        data = file.read_bytes()
        chips[listed[zlib.crc32(data)]] = data
    with zipfile.ZipFile(part, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as packed:
        for name in sorted(chips):
            entry = zipfile.ZipInfo(name, (1996, 12, 24, 23, 32, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            packed.writestr(entry, chips[name])
    os.replace(part, target)


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    source = Path(sys.argv[1])
    target = Path(sys.argv[2]) if len(sys.argv) == 3 else HERE.parent / 'roms'
    files = {}
    for file in sorted(source.glob('*.neo')) if source.is_dir() else [source]:
        if name := SETS.get(number(file)):
            files.setdefault(name, []).append(file)
    if not files:
        sys.exit(f'{source}: no .neo file of a Metal Slug game')
    target.mkdir(parents=True, exist_ok=True)
    missing = []
    with tempfile.TemporaryDirectory() as work:
        program = build(work)
        for name, versions in files.items():
            zipped = target / f'{name}.zip'
            if zipped.exists():
                print(f'{zipped.name}: there already')
                continue
            said = []
            for file in versions:
                with tempfile.TemporaryDirectory(dir=work) as chips:
                    done = subprocess.run([program, name, file, chips], capture_output=True, text=True)
                    if done.returncode == 0:
                        pack(chips, zipped)
                        print(f'{zipped.name}: {len(done.stdout.splitlines())} chips, all as in docs/ROMS.md, from {file.name}')
                        break
                    wrong = [line for line in done.stdout.splitlines() if line.endswith('WRONG')]
                    said.append(f'  {file.name}: {done.stderr.strip() or "another version of the game: " + ", ".join(wrong)}')
            else:
                missing.append(name)
                print('\n'.join([f'{zipped.name}: not made', *said]))
    if not (target / 'neogeo.zip').exists():
        print(f'neogeo.zip is not in {target} yet, and every one of these games needs it (docs/ROMS.md)')
    sys.exit(bool(missing))


if __name__ == '__main__':
    main()
