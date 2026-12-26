// sign_pic.hpp - the camera's screen as a full-colour picture (hud264, user 2026-12-24: red ring, white disc, black number)
//
// Polygons only take a colour number the cluster looks up, and none of them is red on this car (parked sweep 2026-12-11). A picture
// (MOST 82/00 ImageAddBitmap, C05) carries its own colours. The junction view's surface 0x13 (250 x 116 on this car, in frame 0x10 with
// the texts 0x11 distance and 0x12 unit) takes one in the format NBT_RLE16.
// Format and call as documented and seen on 6WA + HUD cars by ronpyvn/nbtevo-hud-sport (MIT, src/bitmap.c) and st1ng/clusterhud-service
// (MIT); this encoder is written from that description and checked with our own decoder only (sim-1223/pic_check.py), not against theirs. Font: sign_font.hpp (OFL).
// NOT yet seen on this car: off until a parked test has shown which way is right.
// Settings (panel.env beside the cameras):
//   HUD264_SIGN_PIC=N    0 off: the one-colour sign of polygons (default)
//                        1 frame 0x10: kind and sign in the picture, distance and unit in the cluster's own texts 0x11/0x12
//                        2 frame 1 as before, only the sign laid over it
//                        3 frame 0x10: all in the picture, sent again when the distance changes
//                        4 (test) colour card with rulers
//   HUD264_PIC_X / _Y    the sign's middle in the picture (modes 1 and 3: 186, 70; mode 2: 184, 74)
//   HUD264_PIC_D         the sign's size (modes 1 and 3: 88; mode 2: 60)
//   HUD264_PIC_TX=N      transmission type of the call (0; 1 = asynchronous channel)
#ifndef HUD264_SIGN_PIC_HPP
#define HUD264_SIGN_PIC_HPP

#include <stdint.h>
#include <string>
#include <vector>
#include "limit_sign.hpp"
#include "sign_font.hpp"

namespace nbt {
namespace kombinav {

enum { kPicFrame = 0x10, kPicDistance = 0x11, kPicUnit = 0x12, kPicSurface = 0x13, kPicOther = 0x14 };
enum { kPicOff = 0, kPicPanel = 1, kPicOver = 2, kPicWhole = 3, kPicCard = 4 };

inline int picMode() {
    const int m = limitEnvInt("HUD264_SIGN_PIC", 0);
    return m >= kPicOff && m <= kPicCard ? m : kPicOff;
}

// Our own drawing: 0xRRGGBB, black = no light on the windscreen.
struct Pix {
    int w, h;
    std::vector<uint32_t> p;
    Pix(int w_, int h_) : w(w_), h(h_), p((size_t)w_ * h_, 0) {}
    void mix(int x, int y, uint32_t c, int a) {              // a = 0..255, in five steps: fewer different pixels, a shorter call
        a = (a + 32) / 64 * 64;
        a = a > 255 ? 255 : a;
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0) return;
        uint32_t& d = p[(size_t)y * w + x];
        uint32_t o = 0;
        for (int s = 0; s < 24; s += 8) {
            const int v = (int)(d >> s & 255), n = (int)(c >> s & 255);
            o |= (uint32_t)(v + (n - v) * a / 255) << s;
        }
        d = o;
    }
    void rect(int x0, int y0, int x1, int y1, uint32_t c) {  // x1, y1 not in it
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) mix(x, y, c, 255);
    }
};

inline int picRoot(int v) {                                  // integer square root (the car's libm is left alone)
    int r = 0;
    for (int b = 1 << 15; b; b >>= 1) if ((int64_t)(r + b) * (r + b) <= v) r += b;
    return r;
}

// A smooth-edged disc; all in sixteenths of a pixel.
inline void picDisc(Pix& o, int cx, int cy, int r, uint32_t c) {
    for (int y = (cy - r) / 16 - 1; y <= (cy + r) / 16 + 1; ++y)
        for (int x = (cx - r) / 16 - 1; x <= (cx + r) / 16 + 1; ++x) {
            const int dx = x * 16 + 8 - cx, dy = y * 16 + 8 - cy, in = r + 8 - picRoot(dx * dx + dy * dy);
            o.mix(x, y, c, in >= 16 ? 255 : in * 255 / 16);
        }
}

inline int picDigitPx(int d, int x, int y) {                 // 0..15
    const int w = kDigW[d], i = y * w + x;
    const uint8_t b = kDigBits[kDigOff[d] + i / 2];
    return i & 1 ? b & 15 : b >> 4;
}

// A number, each digit w x h, the row's middle at cx, cy.
inline void picNumber(Pix& o, const char* s, int cx, int cy, int w, int h, uint32_t c) {
    int n = 0;
    while (s[n]) ++n;
    int x0 = cx - n * w / 2;
    for (; *s; ++s, x0 += w) {
        const int d = *s - '0';
        if (d < 0 || d > 9) {                                // the point of "5.7"
            o.rect(x0 + w / 2 - h / 14, cy + h / 2 - h / 7, x0 + w / 2 + h / 14, cy + h / 2, c);
            continue;
        }
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {                    // the mean of the part of the glyph under the pixel
                const int xa = x * kDigW[d] / w, xb = (x + 1) * kDigW[d] / w, ya = y * kDigH / h, yb = (y + 1) * kDigH / h;
                int sum = 0, k = 0;
                for (int v = ya; v < (yb > ya ? yb : ya + 1); ++v)
                    for (int u = xa; u < (xb > xa ? xb : xa + 1); ++u, ++k) sum += picDigitPx(d, u, v);
                o.mix(x0 + x, cy - h / 2 + y, c, sum * 17 / k);
            }
    }
}

inline void picSign(Pix& o, int kmh, int cx, int cy, int d) {
    const int r = d * 8, ring = r / 5;
    picDisc(o, cx * 16, cy * 16, r, 0xE00000);
    picDisc(o, cx * 16, cy * 16, r - ring, 0xFFFFFF);
    char b[8];
    snprintf(b, sizeof(b), "%d", kmh);
    const int in = 2 * (r - ring) / 16;                      // the white disc's width
    if (kmh >= 100) picNumber(o, b, cx, cy, in * 27 / 100, in * 45 / 100, 0);
    else picNumber(o, b, cx, cy, in * 39 / 100, in * 54 / 100, 0);
}

// One glyph of the text font; its advance. A letter it lacks is a space.
inline int picGlyph(Pix& o, uint32_t cp, int x, int y, uint32_t c) {
    int g = 0;
    if (cp >= 0x20 && cp < 0x7F) g = (int)cp - 0x20;
    else {
        int a = 0, b = kKorCount - 1;
        while (a < b) { const int m = (a + b) / 2; if (kKorCode[m] < cp) a = m + 1; else b = m; }
        if (kKorCode[a] == cp) g = 95 + a;
    }
    const uint8_t* t = kTxtBits + (size_t)g * (kTxtW * kTxtH / 4);
    for (int i = 0; i < kTxtW * kTxtH; ++i) o.mix(x + i % kTxtW, y + i / kTxtW, c, (t[i / 4] >> (6 - 2 * (i & 3)) & 3) * 85);
    return kTxtAdv[g];
}

inline int picText(Pix& o, const std::string& s, int x, int y, uint32_t c) {   // UTF-8; where it ends
    for (size_t i = 0; i < s.size();) {
        const unsigned char u = (unsigned char)s[i];
        const size_t k = u < 0x80 ? 1 : u < 0xE0 ? 2 : u < 0xF0 ? 3 : 4;
        if (i + k > s.size()) break;
        uint32_t cp = k == 1 ? u : u & (0xFF >> (k + 1));
        for (size_t j = 1; j < k; ++j) cp = cp << 6 | ((unsigned char)s[i + j] & 0x3F);
        x += picGlyph(o, cp, x, y, c);
        i += k;
    }
    return x;
}

inline Pix picCard() {
    static const uint32_t bars[8] = { 0xFF0000, 0xFF8000, 0xFFFF00, 0x00FF00, 0x00FFFF, 0x0000FF, 0xFF00FF, 0xFFFFFF };
    Pix o(248, 116);
    for (int i = 0; i < 8; ++i) {
        o.rect(4 + i * 30, 22, 4 + (i + 1) * 30, 50, bars[i]);
        const uint32_t g = (uint32_t)(i + 1) * 255 / 8;
        o.rect(4 + i * 30, 52, 4 + (i + 1) * 30, 64, g << 16 | g << 8 | g);
    }
    o.rect(0, 0, 248, 1, 0xFFFFFF); o.rect(0, 115, 248, 116, 0xFFFFFF);
    o.rect(0, 0, 1, 116, 0xFFFFFF); o.rect(247, 0, 248, 116, 0xFFFFFF);
    for (int x = 0; x < 248; x += 10) o.rect(x, 0, x + 1, x % 50 ? 4 : 9, 0xFFFFFF);
    for (int y = 0; y < 116; y += 10) o.rect(0, y, y % 50 ? 4 : 9, y + 1, 0xFFFFFF);
    char b[8];
    for (int x = 50; x < 248; x += 50) { snprintf(b, sizeof(b), "%d", x); picNumber(o, b, x + 1, 15, 7, 11, 0xFFFFFF); }
    picNumber(o, "50", 16, 71, 7, 11, 0xFFFFFF);
    picNumber(o, "100", 20, 101, 7, 11, 0xFFFFFF);
    return o;
}

// The picture for a mode, and where it goes on the surface.
inline Pix colourPicture(int mode, int kmh, const std::string& street, const std::string& dist, const std::string& unit, int* x, int* y) {
    *x = *y = 0;
    if (mode == kPicCard) return picCard();
    int d = limitEnvInt("HUD264_PIC_D", mode == kPicOver ? 60 : 88);
    d = d < 24 ? 24 : d > 114 ? 114 : d;
    if (mode == kPicOver) {
        const int side = (d + 5) / 4 * 4;                    // a multiple of 4, as the place across
        int ox = limitEnvInt("HUD264_PIC_X", 184) - side / 2, oy = limitEnvInt("HUD264_PIC_Y", 74) - side / 2;
        ox = ox < 0 ? 0 : ox > 248 - side ? 248 - side : ox;
        oy = oy < 0 ? 0 : oy > 116 - side ? 116 - side : oy;
        *x = ox / 4 * 4;
        *y = oy;
        Pix o(side, side);
        picSign(o, kmh, side / 2, side / 2, d);
        return o;
    }
    Pix o(248, 116);
    picText(o, street, 2, 0, 0xFFFFFF);
    picSign(o, kmh, limitEnvInt("HUD264_PIC_X", 186), limitEnvInt("HUD264_PIC_Y", 70), d);
    if (mode == kPicWhole) {
        const int n = (int)dist.size() * 21;
        picNumber(o, dist.c_str(), 4 + n / 2, 72, 21, 32, 0xFFFFFF);
        picText(o, unit, 8 + n, 66, 0xFFFFFF);
    }
    return o;
}

// NBT_RLE16: ARGB1555 halfwords (all opaque), swapped in pairs, run-length over them, then the bytes turned round in fours.
inline void picEncode(const Pix& o, std::vector<uint8_t>& out) {
    std::vector<uint16_t> v;
    v.reserve(o.p.size() + 4);
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < (o.w + 3) / 4 * 4; ++x) {
            const uint32_t c = o.p[(size_t)y * o.w + (x < o.w ? x : o.w - 1)];
            const uint16_t t = (uint16_t)(0x8000u | (c >> 19 & 31) << 10 | (c >> 11 & 31) << 5 | (c >> 3 & 31));
            v.push_back((uint16_t)(t >> 8 | t << 8));
        }
    for (size_t i = 0; i + 1 < v.size(); i += 2) { const uint16_t t = v[i]; v[i] = v[i + 1]; v[i + 1] = t; }
    const size_t n = v.size(), at = out.size();
    for (size_t i = 0; i < n;) {
        size_t k = 1;
        while (k < 128 && i + k < n && v[i + k] == v[i]) ++k;
        if (k > 1) {
            out.push_back((uint8_t)(0x80 | (k - 1)));
            out.push_back((uint8_t)v[i]); out.push_back((uint8_t)(v[i] >> 8));
        } else {
            while (k < 128 && i + k < n && !(i + k + 1 < n && v[i + k] == v[i + k + 1])) ++k;
            out.push_back((uint8_t)(k - 1));
            for (size_t j = 0; j < k; ++j) { out.push_back((uint8_t)v[i + j]); out.push_back((uint8_t)(v[i + j] >> 8)); }
        }
        i += k;
    }
    while ((out.size() - at) % 4) out.push_back(0);
    for (size_t i = at; i < out.size(); i += 4) {
        uint8_t t = out[i]; out[i] = out[i + 3]; out[i + 3] = t;
        t = out[i + 1]; out[i + 1] = out[i + 2]; out[i + 2] = t;
    }
}

// ImageAddBitmap: handle, x, y, format 0x83, part 1 of 1, 0, width, height, the data.
inline std::vector<uint8_t> picCall(uint16_t handle, int x, int y, const Pix& o) {
    std::vector<uint8_t> p;
    hudterm::putBe16(p, handle); hudterm::putBe16(p, (uint16_t)x); hudterm::putBe16(p, (uint16_t)y);
    p.push_back(0x83); p.push_back(1); p.push_back(1); p.push_back(0);
    hudterm::putBe16(p, (uint16_t)o.w); hudterm::putBe16(p, (uint16_t)o.h);
    picEncode(o, p);
    return p;
}

}  // namespace kombinav
}  // namespace nbt

#endif
