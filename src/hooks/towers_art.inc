// SPDX-License-Identifier: GPL-3.0-or-later
// ---- fighters' pictures, read from the game's own screens.viv --------------------------------------------------------
// The choose-character picture of fighter <id> is screens/portrait/p_CT/p_CT_<id+1>.big in screens.viv: a RefPack-packed
// archive holding one SHPX image (DXT5). The game's file opener already serves the merged screens.viv of the content
// packs, so a stock fighter and any fighter added through content files are read the same way: no extra files, nothing
// to generate. The lookup follows sweeax-exe's scripts/online-art.py (FFNY Online, github.com/sweeax-exe/ffny-online,
// GPL-3.0-or-later). Every read is checked against the sizes the files themselves give; anything odd is a "no picture".
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <vector>

extern "C" FILE *netplay_open_fight_file(const char *name, int *overridden);

struct ArtEntry { long n; uint32_t off, size; };
struct ArtPack { FILE *f = nullptr; std::vector<ArtEntry> e; };

static uint32_t art_be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static uint32_t art_le32(const uint8_t *p) { return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0]; }
static unsigned art_le16(const uint8_t *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }

static void art_close(ArtPack &p)
{
    if (p.f) fclose(p.f);
    p.f = nullptr;
    p.e.clear();
}

// Opens screens.viv (the content packs' one when there is one) and lists its p_CT pictures.
static bool art_open(ArtPack &p)
{
    int over = 0;
    art_close(p);
    p.f = netplay_open_fight_file("screens/screens.viv", &over);
    if (!p.f) return false;
    uint8_t head[16];
    if (fread(head, 1, 16, p.f) != 16 || (memcmp(head, "BIGF", 4) && memcmp(head, "BIG4", 4))) { art_close(p); return false; }
    uint32_t count = art_be32(head + 8), hsz = art_be32(head + 12);
    if (count == 0 || count > 100000 || hsz < 16 || hsz > 16u * 1024 * 1024) { art_close(p); return false; }
    std::vector<uint8_t> dir(hsz);
    memcpy(dir.data(), head, 16);
    if (hsz > 16 && fread(dir.data() + 16, 1, hsz - 16, p.f) != hsz - 16) { art_close(p); return false; }
    static const char pre[] = "screens/portrait/p_ct/p_ct_";
    size_t pos = 16;
    for (uint32_t i = 0; i < count; i++) {
        if (pos + 9 > hsz) break;
        uint32_t off = art_be32(&dir[pos]), size = art_be32(&dir[pos + 4]);
        size_t s = pos + 8, e = s;
        while (e < hsz && e < s + 4096 && dir[e]) e++;
        if (e >= hsz || dir[e]) break;
        pos = e + 1;
        size_t len = e - s;
        if (len <= sizeof pre - 1 + 4) continue;
        bool ok = true;
        for (size_t k = 0; k < sizeof pre - 1 && ok; k++) {
            int c = (unsigned char)dir[s + k];
            if (c == '\\') c = '/';
            if (c >= 'A' && c <= 'Z') c += 32;
            ok = c == pre[k];
        }
        if (!ok) continue;
        size_t d = s + sizeof pre - 1;
        long n = 0;
        int digits = 0;
        while (d < e && dir[d] >= '0' && dir[d] <= '9' && digits < 9) { n = n * 10 + (dir[d] - '0'); d++; digits++; }
        if (!digits || e - d != 4 || strncasecmp((const char *)&dir[d], ".big", 4)) continue;
        ArtEntry a = { n, off, size };
        p.e.push_back(a);
    }
    if (p.e.empty()) { art_close(p); return false; }
    return true;
}

// EA RefPack, bounded by the size its header gives (as hd_assets.unpack_refpack).
static bool art_unpack(const uint8_t *in, size_t n, std::vector<uint8_t> &out)
{
    if (n < 6) return false;
    unsigned sig = ((unsigned)in[0] << 8) | in[1];
    size_t step = (sig & 0x8000) ? 4 : 3, pos = 2 + ((sig & 0x0100) ? step : 0);
    if (n < pos + step) return false;
    size_t expected = 0;
    for (size_t i = 0; i < step; i++) expected = (expected << 8) | in[pos + i];
    if (expected == 0 || expected > 8u * 1024 * 1024) return false;
    pos += step;
    out.clear();
    out.reserve(expected);
    while (pos < n) {
        unsigned b0 = in[pos++], b1, b2, b3;
        size_t run, length, dist;
        if (b0 < 0x80) {
            if (pos + 1 > n) return false;
            b1 = in[pos++];
            run = b0 & 3; length = ((b0 & 0x1c) >> 2) + 3; dist = ((size_t)(b0 & 0x60) << 3) + b1 + 1;
        } else if (b0 < 0xc0) {
            if (pos + 2 > n) return false;
            b1 = in[pos++]; b2 = in[pos++];
            run = (b1 >> 6) & 3; length = (b0 & 0x3f) + 4; dist = ((size_t)(b1 & 0x3f) << 8) + b2 + 1;
        } else if (b0 < 0xe0) {
            if (pos + 3 > n) return false;
            b1 = in[pos++]; b2 = in[pos++]; b3 = in[pos++];
            run = b0 & 3; length = ((size_t)(b0 & 0xc) << 6) + b3 + 5; dist = ((size_t)(b0 & 0x10) << 12) + ((size_t)b1 << 8) + b2 + 1;
        } else {
            run = b0 < 0xfc ? (size_t)(((b0 & 0x1f) << 2) + 4) : (size_t)(b0 & 3); length = 0; dist = 0;
        }
        if (pos + run > n || out.size() + run + length > expected) return false;
        out.insert(out.end(), in + pos, in + pos + run);
        pos += run;
        if (length) {
            if (!dist || dist > out.size()) return false;
            for (size_t i = 0; i < length; i++) out.push_back(out[out.size() - dist]);
        }
        if (b0 >= 0xfc) break;
    }
    return out.size() == expected;
}

static void art_565(unsigned c, int rgb[3])
{
    rgb[0] = (int)(((c >> 11) & 31) * 255 + 15) / 31;
    rgb[1] = (int)(((c >> 5) & 63) * 255 + 31) / 63;
    rgb[2] = (int)((c & 31) * 255 + 15) / 31;
}

// DXT5 to RGBA (colours always in the four-colour mode, as the block compressors write them).
static void art_dxt5(const uint8_t *src, int w, int h, uint8_t *rgba)
{
    for (int by = 0; by < (h + 3) / 4; by++)
        for (int bx = 0; bx < (w + 3) / 4; bx++) {
            const uint8_t *b = src + ((size_t)by * ((w + 3) / 4) + bx) * 16;
            int a[8], pal[4][3];
            a[0] = b[0]; a[1] = b[1];
            if (a[0] > a[1]) for (int k = 1; k < 7; k++) a[k + 1] = ((7 - k) * a[0] + k * a[1]) / 7;
            else { for (int k = 1; k < 5; k++) a[k + 1] = ((5 - k) * a[0] + k * a[1]) / 5; a[6] = 0; a[7] = 255; }
            uint64_t abits = 0;
            for (int k = 0; k < 6; k++) abits |= (uint64_t)b[2 + k] << (8 * k);
            art_565(art_le16(b + 8), pal[0]);
            art_565(art_le16(b + 10), pal[1]);
            for (int c = 0; c < 3; c++) {
                pal[2][c] = (2 * pal[0][c] + pal[1][c]) / 3;
                pal[3][c] = (pal[0][c] + 2 * pal[1][c]) / 3;
            }
            uint32_t cbits = art_le32(b + 12);
            for (int py = 0; py < 4; py++)
                for (int px = 0; px < 4; px++) {
                    int x = bx * 4 + px, y = by * 4 + py;
                    if (x >= w || y >= h) continue;
                    int k = py * 4 + px, ci = (int)((cbits >> (2 * k)) & 3), ai = (int)((abits >> (3 * k)) & 7);
                    uint8_t *o = rgba + ((size_t)y * w + x) * 4;
                    o[0] = (uint8_t)pal[ci][0]; o[1] = (uint8_t)pal[ci][1]; o[2] = (uint8_t)pal[ci][2]; o[3] = (uint8_t)a[ai];
                }
        }
}

// The picture is padded to the texture's size with a repeated edge: cut that off (as make_portraits.py's trim_padding).
static void art_trim(const uint8_t *px, int w, int h, int *tw, int *th)
{
    auto colmean = [&](int x) {            // mean difference between column x and x-1, summed over R, G, B
        long sum = 0;
        for (int y = 0; y < h; y++)
            for (int c = 0; c < 3; c++) sum += abs((int)px[((size_t)y * w + x) * 4 + c] - (int)px[((size_t)y * w + x - 1) * 4 + c]);
        return (double)sum / (double)h;
    };
    auto rowmean = [&](int y) {
        long sum = 0;
        for (int x = 0; x < w; x++)
            for (int c = 0; c < 3; c++) sum += abs((int)px[((size_t)y * w + x) * 4 + c] - (int)px[((size_t)(y - 1) * w + x) * 4 + c]);
        return (double)sum / (double)w;
    };
    int right = w, bottom = h;
    while (right > w / 2 && right >= 2 && colmean(right - 1) < 3.0) right--;
    while (bottom > h / 2 && bottom >= 2 && rowmean(bottom - 1) < 3.0) bottom--;
    *tw = right; *th = bottom;
}

// Fighter <id>'s picture as RGBA (trimmed), or false. The pack must have been opened with art_open.
static bool art_picture(ArtPack &p, long id, std::vector<uint8_t> &rgba, int *ow, int *oh)
{
    if (!p.f) return false;
    const ArtEntry *ent = nullptr;
    for (const ArtEntry &e : p.e) if (e.n == id + 1) { ent = &e; break; }
    if (!ent || ent->size < 16 || ent->size > 4u * 1024 * 1024) return false;
    std::vector<uint8_t> blob(ent->size);
    if (fseek(p.f, (long)ent->off, SEEK_SET) != 0 || fread(blob.data(), 1, blob.size(), p.f) != blob.size()) return false;
    std::vector<uint8_t> arc;
    if (!art_unpack(blob.data(), blob.size(), arc) || arc.size() < 16 || memcmp(arc.data(), "BIGF", 4)) return false;
    uint32_t count = art_be32(&arc[8]);
    if (count > 4096) return false;
    size_t pos = 16;
    for (uint32_t i = 0; i < count; i++) {
        if (pos + 9 > arc.size()) return false;
        uint32_t off = art_be32(&arc[pos]), size = art_be32(&arc[pos + 4]);
        size_t s = pos + 8, e = s;
        while (e < arc.size() && e < s + 4096 && arc[e]) e++;
        if (e >= arc.size() || arc[e] || (uint64_t)off + size > arc.size()) return false;
        pos = e + 1;
        if (e - s < 4 || strncasecmp((const char *)&arc[e - 4], ".xsh", 4)) continue;
        const uint8_t *x = &arc[off];
        if (size < 16 || memcmp(x, "SHPX", 4) || art_le32(x + 4) != size) return false;
        uint32_t n = art_le32(x + 8);
        if (n > 65536 || 16 + (uint64_t)n * 8 > size) return false;
        for (uint32_t r = 0; r < n; r++) {
            uint32_t io = art_le32(x + 16 + r * 8 + 4);
            if ((uint64_t)io + 20 > size) continue;
            unsigned kind = x[io];
            if (kind != 0x62) continue;                          // the portraits are DXT5
            unsigned w = art_le16(x + io + 4), h = art_le16(x + io + 6);
            uint32_t flags = art_le32(x + io + 12);
            if (!w || !h || w > 1024 || h > 1024 || (flags >> 28) || (flags & 0x2000)) continue;
            uint64_t d = io + 16;
            if (flags & 0x1000) d = (uint64_t)io + art_le32(x + io + 16);
            if (d < (uint64_t)io + 16) continue;
            uint64_t bytes = (uint64_t)((w + 3) / 4) * ((h + 3) / 4) * 16;
            if (d + bytes > size) continue;
            std::vector<uint8_t> full((size_t)w * h * 4);
            art_dxt5(x + d, (int)w, (int)h, full.data());
            int tw = (int)w, th = (int)h;
            art_trim(full.data(), (int)w, (int)h, &tw, &th);
            rgba.assign((size_t)tw * th * 4, 0);
            for (int y = 0; y < th; y++) memcpy(&rgba[(size_t)y * tw * 4], &full[(size_t)y * w * 4], (size_t)tw * 4);
            *ow = tw; *oh = th;
            return true;
        }
        return false;
    }
    return false;
}

