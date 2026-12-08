import gzip,sys
def load(path):
    d=gzip.open(path).read()
    if d[:2]==b'\x36\x04':
        mode,h=d[2],d[3]; n=512 if mode&1 else 256; hasuni=mode&2
        glyphs=[d[4+i*h:4+(i+1)*h] for i in range(n)]; tab=d[4+n*h:]
        # psf1 unicode table: per glyph uint16 list ending 0xFFFF
        uni={}; i=0; g=0; import struct
        while g<n and i+1<len(tab):
            v=struct.unpack('<H',tab[i:i+2])[0]; i+=2
            if v==0xFFFF: g+=1; continue
            if v==0xFFFE: continue
            uni.setdefault(v,g)
        return h,glyphs,uni
    raise SystemExit('psf2 not handled')
out=open(sys.argv[1],'w')
out.write('/* Generated from console-setup Lat15-VGA fonts (public domain bitmap fonts). */\n#include "font.h"\n')
for name,path in (('font_8x16','/usr/share/consolefonts/Lat15-VGA16.psf.gz'),('font_8x8','/usr/share/consolefonts/Lat15-VGA8.psf.gz')):
    h,gl,uni=load(path)
    out.write('const unsigned char %s[128][%d] = {\n'%(name,h))
    for c in range(128):
        g=gl[uni[c]] if c in uni else bytes(h)
        out.write(' {'+','.join('0x%02x'%b for b in g)+'},\n')
    out.write('};\n')
