"""Build the optional Russian DFU alongside the original Xbox data. Run from project root."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from xbox_data import read_wad
import argparse
from struct import pack,unpack_from,pack_into
from functools import lru_cache
import re,json
import numpy as np
from PIL import Image,ImageFont,ImageDraw

base=Path('localization')
data=bytearray(read_wad())
def u(i):return unpack_from('<I',data,i)[0]
entries={u(i+8)+32768:i for i in range(24,24+16*u(0),16)}
def replace(p,block):
    i=entries[p]
    block+=bytes(-len(block)%64)
    pack_into('<III',data,i+4,len(block),len(data)-32768,len(block))
    data.extend(block)

def compress(mask):
    result=bytearray()
    for _ in range(7):
        a=np.array(mask,dtype=np.uint64)
        n=a.shape[0]//4
        alpha=((a*7+127)//255).reshape(n,4,n,4).transpose(0,2,1,3).reshape(n,n,16)
        ix=np.where(alpha==7,0,np.where(alpha==0,1,8-alpha))
        bits=255+(ix<<(np.arange(16,dtype=np.uint64)*3+16)).sum(axis=2)
        result+=np.stack([bits,np.full_like(bits,65535)],axis=2).astype('<u8').tobytes()
        mask=mask.resize((2*n,2*n),Image.Resampling.LANCZOS)
    return result

alphabet=''.join(map(chr,range(33,127)))+'Ё'+''.join(map(chr,range(1040,1104)))+'ё«»№…—–’“”®©™'
@lru_cache(None)
def atlas(count):
    f=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',34)
    masks=[Image.new('L',(256,256)) for _ in range(count)]
    records={}
    page=x=y=0
    for ch in sorted(alphabet,key=ord):
        w=max(6,round(f.getlength(ch)*(.93 if count==3 else .61)))+2
        if x+w>256:
            x=0;y+=42
        if y>=252:
            page+=1;y=0
        im=Image.new('L',(int(f.getlength(ch))+2,40))
        ImageDraw.Draw(im).text((1,32),ch,font=f,anchor='ls',fill=255)
        masks[page].paste(im.resize((w,40),Image.Resampling.LANCZOS),(x,y))
        records[ord(ch)]=pack('<9i',ord(ch),w,40,1,1,w-2,25+page,x,y)
        x+=w+1
    return records,list(map(compress,masks))

def fonts(p,t):
    h=p+88+u(p+84)
    count=u(h+12)-25
    q=h+24
    for _ in range(u(h+20)):q+=20+u(q)
    q+=8
    assert u(q)==1 and u(q+25*36)==32 and 0<=t-q-u(h+4)*36<64
    records,pages=atlas(count)
    block=data[p:q+26*36]
    pack_into('<I',block,h-p+4,26+len(records))
    for row in records.values():block+=row
    replace(p,block)
    end=t+u(entries[t]+4)
    ptr=t+u(t+108)
    tail=t+u(ptr+4)
    offsets=[i for i in range(tail,end-64,4) if data[i:i+16]==pack('<4I',256,256,15,0x15580)]
    assert len(offsets)==count,(t,count,len(offsets))
    for i,buf in zip(offsets,pages):
        at=t+u(i+56)
        assert t<at<tail-len(buf)+1,(hex(t),hex(tail-t),hex(at-t),hex(i-t),hex(len(buf)))
        data[at:at+len(buf)]=buf

def translate(src):
    n=u(src+100)+src+104
    q=n+4
    block=data[src:q]
    for _ in range(u(n)):
        id=str(u(q))
        end=q+12+2*u(q+8)
        text=data[q+12:end-2].decode('utf-16le')
        ru=akella[id]
        ru=ru.replace('’',"'").replace('‘',"'").replace('\xa0',' ')
        codes=r'\\force_subtitle_on|\\p\d+|\\[ns]|%\w+%|%\w##|[\x01-\x1f]'
        # PC bonus objective and legal notice use different line breaks.
        def commands(s):
            return [c for c in re.findall(codes,s) if c!=r'\n' or id not in ('7547','7585')]
        if commands(text)!=commands(ru):raise ValueError((id,text,ru))
        # Use the device-aware Start glyph even in the original text-only tips.
        if id in ('7640','7641','9290'):ru=ru.replace('START','\x05')
        payload=(ru+'\0').encode('utf-16le')
        block+=data[q:q+8]+pack('<I',len(payload)//2)+payload
        q=end
    assert 0<=src+u(entries[src]+4)-q<64
    replace(src,block)

akella=json.loads((base/'akella.json').read_text('utf8'))
num=0
for p in sorted(entries):
    if data[p:p+13]!=b'SHINYBINGlyph' or data[p+92:p+99]!=b'English':continue
    if b'OverlayText.gf' not in data[p:p+170]:continue
    font=p+u(entries[p]+4)
    t=font+u(entries[font]+4)
    assert data[font:font+23]==b'SHINYBINLouieFontSource'
    translate(p)
    fonts(font,t)
    num+=1
assert num==54,num
parser=argparse.ArgumentParser()
parser.add_argument('--output',type=Path,default=Path('assets/wad1.ru.dfu'))
dest=parser.parse_args().output
tmp=dest.with_suffix('.dfu.tmp')
tmp.write_bytes(data)
tmp.replace(dest)
print(num,'overlays',len(data),'bytes')
