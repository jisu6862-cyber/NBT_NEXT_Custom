# make_sign_font.py - glyph tables for the colour picture on the HUD (main/sign_pic.hpp), from Noto Sans KR (SIL OFL 1.1).
#   digits: 0-9 bold, 64 px tall, 4 bits a pixel (scaled down when drawn)
#   text:   ASCII and the 2350 Hangul syllables of KS X 1001, 22 px, 2 bits a pixel
import sys
from PIL import Image, ImageDraw, ImageFont

FONT = r'C:\Windows\Fonts\NotoSansKR-VF.ttf'
OUT = r'C:\Users\ADMIN\nbt_aa\hud264\main\sign_font.hpp'


def font(size, weight):
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_axes([weight])
    return f


def pack(vals, bits):
    out, acc, n = bytearray(), 0, 0
    for v in vals:
        acc = acc << bits | v
        n += bits
        if n == 8:
            out.append(acc)
            acc = n = 0
    if n:
        out.append(acc << (8 - n))
    return bytes(out)


def arr(name, data, typ='uint8_t'):
    s = 'static const %s %s[%d] = {\n' % (typ, name, len(data))
    for i in range(0, len(data), 32):
        s += ','.join(str(b) for b in data[i:i + 32]) + ',\n'
    return s + '};\n'


# digits, cut to a common height of 64
DH = 64
f = font(88, 700)
top = min(f.getbbox(c)[1] for c in '0123456789')
bot = max(f.getbbox(c)[3] for c in '0123456789')
scale = DH / (bot - top)
f = font(round(88 * scale), 700)
top = min(f.getbbox(c)[1] for c in '0123456789')
bot = max(f.getbbox(c)[3] for c in '0123456789')
dw, doff, dbits = [], [], bytearray()
for c in '0123456789':
    b = f.getbbox(c)
    w = b[2] - b[0]
    im = Image.new('L', (w, bot - top), 0)
    ImageDraw.Draw(im).text((-b[0], -top), c, font=f, fill=255)
    dw.append(w)
    doff.append(len(dbits))
    dbits += pack([(v + 8) // 17 for v in im.getdata()], 4)
DH = bot - top

# text
TW, TH = 24, 26
f = font(22, 600)
asc = [chr(c) for c in range(0x20, 0x7f)]
kor = []
for hi in range(0xB0, 0xC9):
    for lo in range(0xA1, 0xFF):
        kor.append(bytes([hi, lo]).decode('euc-kr'))
assert len(kor) == 2350 and kor == sorted(kor)
base_top = min(f.getbbox(c)[1] for c in kor[::7])
adv, tbits, clipped = [], bytearray(), 0
for c in asc + kor:
    a = round(f.getlength(c))
    im = Image.new('L', (TW, TH), 0)
    ImageDraw.Draw(im).text((0, -base_top + 1), c, font=f, fill=255)
    b = f.getbbox(c)
    if b[2] > TW or b[3] - base_top + 1 > TH:
        clipped += 1
    adv.append(a)
    tbits += pack([(v + 42) // 85 for v in im.getdata()], 2)
assert len(tbits) == (95 + 2350) * TW * TH // 4

s = '// sign_font.hpp - made by tools/make_sign_font.py from Noto Sans KR (Copyright 2014-2021 Adobe, SIL Open Font License 1.1)\n'
s += '#ifndef HUD264_SIGN_FONT_HPP\n#define HUD264_SIGN_FONT_HPP\n#include <stdint.h>\n'
s += 'static const int kDigH = %d, kTxtW = %d, kTxtH = %d, kKorCount = 2350;\n' % (DH, TW, TH)
s += arr('kDigW', dw) + arr('kDigOff', doff, 'uint16_t') + arr('kDigBits', dbits)
s += arr('kTxtAdv', adv) + arr('kKorCode', [ord(c) for c in kor], 'uint16_t') + arr('kTxtBits', tbits)
s += '#endif\n'
open(OUT, 'w', encoding='utf-8', newline='\n').write(s)
print('digits', DH, dw, len(dbits), 'text', len(tbits), 'clipped', clipped, 'adv', max(adv))
