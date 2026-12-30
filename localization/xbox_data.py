"""Read the original localization archive from loose files or an Xbox disc."""
from pathlib import Path
import hashlib
import struct

SECTOR = 2048
MAGIC = b'MICROSOFT*XBOX*MEDIA'


def iso_wad(image):
    def read(offset, size):
        image.seek(offset)
        data = image.read(size)
        if len(data) != size:
            raise ValueError('Truncated Xbox image')
        return data

    for base in (0, 0x18300000):
        volume = read(base + 32 * SECTOR, SECTOR)
        if volume.startswith(MAGIC) and volume.endswith(MAGIC):
            break
    else:
        raise ValueError('Xbox volume not found')

    sector, size = struct.unpack_from('<II', volume, 20)
    if not 14 <= size <= 16 << 20:
        raise ValueError('Invalid Xbox root directory')
    table = read(base + sector * SECTOR, size)
    files = {}
    pending = [0]
    seen = set()
    while pending:
        pos = pending.pop()
        if pos in seen or pos + 14 > size:
            raise ValueError('Invalid Xbox directory entry')
        seen.add(pos)
        left, right, sector, length, flags, n = struct.unpack_from('<HHIIBB', table, pos)
        if left == 0xffff:
            continue
        pending.extend(i * 4 for i in (left, right) if i)
        if not flags & 16:
            name = table[pos+14:pos+14+n].lower()
            files[name] = base + sector * SECTOR, length

    offset, length = files.get(b'default.xbe', (0, 0))
    if not 0 < length <= 64 << 20 or hashlib.sha1(read(offset, length)).hexdigest() != '42f74a7eae9897f42532584db5de9a8ef3567196':
        raise ValueError('Expected The Matrix: Path of Neo (USA)')
    offset, length = files.get(b'wad1.dfu', (0, 0))
    if length != 125072192:
        raise ValueError('Missing or unexpected wad1.dfu')
    return read(offset, length)


def read_wad():
    assets = Path('assets')
    loose = assets / 'wad1.dfu'
    if loose.is_file():
        return loose.read_bytes()
    images = [p for p in assets.iterdir() if p.suffix.lower() in ('.iso', '.xiso') and p.is_file()]
    if len(images) != 1:
        raise SystemExit('Place one USA Xbox ISO in assets or provide assets/wad1.dfu')
    print('Reading', images[0])
    with images[0].open('rb') as image:
        return iso_wad(image)
