"""Extract the installed PC edition's Unicode subtitles and UI by numeric Louie ID."""
import json, struct
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from xbox_data import read_wad

root = Path(sys.argv[1]) / 'common/Louie/Text/English'
def u(data, pos):
    return struct.unpack_from('<I', data, pos)[0]

def records(data):
    assert data.startswith(b'SHINYBINGlyph')
    n = 104 + u(data, 100)
    pos = n + 4
    for _ in range(u(data, n)):
        end = pos + 12 + 2*u(data, pos+8)
        assert end <= len(data) and data[end-2:end] == b'\0\0'
        yield u(data,pos), data[pos+12:end-2].decode('utf-16le')
        pos = end

strings = {}
for file in sorted(root.glob('*/OverlayText.btx_28')):
    # PC-only B6_2 has an older English copy of several common system messages.
    if file.parent.name.lower() == 'b6_2':
        continue
    for key, text in records(file.read_bytes()):
        if strings.setdefault(key,text) != text:
            raise ValueError((file,key))
assert 'автосохранения' in strings[9295]
dfu = read_wad()
result = {}
for i in range(24,24+16*u(dfu,0),16):
    start = u(dfu,i+8)+32768
    if dfu[start:start+13]!=b'SHINYBINGlyph' or dfu[start+92:start+99]!=b'English' or b'OverlayText.gf' not in dfu[start:start+170]:
        continue
    for key, original in records(dfu[start:start+u(dfu,i+4)]):
        text = strings[key]
        if 8317 <= key <= 8324:
            text = original  # Xbox numeric placeholders, PC-specific icons otherwise
        elif key in (7774,7775):
            text = text.replace('полный оборот.', 'полный оборот \x08.')
        elif key == 8366:
            text = text.replace('\x0c','\x16')
        elif key == 9301:
            text = text.replace('\\Убийственный','Убийственный').replace('\x0b + \x0f','\x0f + \x0b')
        result[key] = text
assert len(result)==4361
Path(__file__).with_name('akella.json').write_text(json.dumps(result,ensure_ascii=False,indent=1,sort_keys=True)+'\n','utf8')
print(len(result),'Xbox IDs covered')
