#!/usr/bin/env python3
"""Adds a firmwares/ folder to a package built without one (OPENHOUSE_FIRMWARES=none):

  add-firmwares.py PACKAGE.zip|PACKAGE.tar.gz FIRMWARES_DIR

The files go in as <package>/firmwares/..., where scripts/stage-firmwares.py would have put them. Everything
else in the archive is left as it is (a zip is appended to; a tar.gz is written again with the same members)."""
import io
import os
import sys
import tarfile
import tempfile
import zipfile
from pathlib import Path


def firmware_files(firmwares):
    for path in sorted(firmwares.rglob('*')):
        if path.is_file():
            yield path, path.relative_to(firmwares).as_posix()


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    archive, firmwares = Path(sys.argv[1]), Path(sys.argv[2])
    if not (firmwares / 'dongle').is_dir():
        sys.exit(f"add-firmwares: {firmwares} isn't a firmwares folder")
    files = list(firmware_files(firmwares))
    if archive.name.endswith('.zip'):
        with zipfile.ZipFile(archive, 'a', zipfile.ZIP_DEFLATED) as z:
            names = z.namelist()
            top = names[0].split('/')[0]
            if any(n.startswith(f'{top}/firmwares/') for n in names):
                sys.exit(f'add-firmwares: {archive} already has firmware')
            for path, name in files:
                z.write(path, f'{top}/firmwares/{name}')
    elif archive.name.endswith('.tar.gz'):
        with tarfile.open(archive, 'r:gz') as old:
            members = [(m, old.extractfile(m).read() if m.isfile() else None) for m in old.getmembers()]
        top = members[0][0].name.split('/')[0]
        if any(m.name.startswith(f'{top}/firmwares/') for m, _ in members):
            sys.exit(f'add-firmwares: {archive} already has firmware')
        fd, temp = tempfile.mkstemp(dir=archive.parent, suffix='.tar.gz')
        os.close(fd)
        with tarfile.open(temp, 'w:gz') as new:
            for member, data in members:
                new.addfile(member, None if data is None else io.BytesIO(data))
            new.add(firmwares, f'{top}/firmwares')
        os.replace(temp, archive)
    else:
        sys.exit(f'add-firmwares: {archive} is neither a .zip nor a .tar.gz')
    print(f'Added {len(files)} firmware files to {archive}')


if __name__ == '__main__':
    main()
