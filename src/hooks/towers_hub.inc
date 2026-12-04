// [ps5 port] The Towers page: the big screen the main menu's ONLINE tile opens (GPL-3.0-or-later; the look follows
// sweeax-exe's Towers screens in FFNY Online, github.com/sweeax-exe/ffny-online). Drawing and pad reading only: a
// climb is started and kept by towers.c through the same calls the plain rows used (towers_start*, towers_resume).
//
// Included by pc_ui.cpp after the border picture and the portrait atlas (it needs stbi_load and RegisterUserTexture).
//
//   Towers   Left / Right pick the tower, Cross starts it (Continue when a run is saved), Triangle a new climb over a
//            saved one, Square the modifiers, Circle leaves.
//   Set-up   L1 / R1 change the tab: FIGHTER, PARTNER (Tag Team), MODIFIERS, VENUE (when ONE VENUE is on), START.
//            The fighter tabs are a grid of pictures (L2 / R2: all, stock, custom); Cross picks and moves on.
//            Triangle starts the climb from any tab. Circle goes back.
//   Results  after a run: Cross or Circle returns to the towers.
//
// The background is your own picture (mods/custom/towers-bg.png, any size up to 4096): it fills the screen, drifts
// slowly, with rain over it. Without the file the page is a dark night. Pictures of fighters: mods/portraits/<id>.png
// (stock fighters 0..127 and the custom ones); a fighter without one shows its initial.

static ImTextureData g_tb_tex;
static bool g_tb_reg = false, g_tb_tried = false;
static int g_tb_w = 0, g_tb_h = 0;

static bool tb_picture()
{
    static const char *const paths[] = { "/app0/mods/custom/towers-bg.png", "/data/homebrew/PPSA92046/mods/custom/towers-bg.png",
                                         "/app0/mods/custom/towers-bg.jpg", "/data/homebrew/PPSA92046/mods/custom/towers-bg.jpg", nullptr };
    if (g_tb_reg) return true;
    if (g_tb_tried) return false;
    g_tb_tried = true;
    for (int i = 0; paths[i]; i++) {
        int w = 0, h = 0, comp = 0;
        unsigned char *img = stbi_load(paths[i], &w, &h, &comp, 4);
        if (!img) continue;
        if (w < 64 || h < 64 || w > 4096 || h > 4096) { stbi_image_free(img); continue; }
        g_tb_tex.Create(ImTextureFormat_RGBA32, w, h);
        memcpy(g_tb_tex.GetPixels(), img, (size_t)w * (size_t)h * 4);
        g_tb_tex.UseColors = true;
        ImGui::RegisterUserTexture(&g_tb_tex);
        stbi_image_free(img);
        g_tb_w = w;
        g_tb_h = h;
        g_tb_reg = true;
        fprintf(stderr, "[TOWERS] the page's picture %s (%dx%d)\n", paths[i], w, h);
        return true;
    }
    fprintf(stderr, "[TOWERS] the page's picture (mods/custom/towers-bg.png) is not there: a dark night instead\n");
    return false;
}

static float tb_hash(unsigned i, unsigned k)
{
    unsigned x = i * 747796405u + k * 2891336453u + 12345u;
    x = ((x >> ((x >> 28) + 4)) ^ x) * 277803737u;
    x = (x >> 22) ^ x;
    return (float)(x & 0xFFFFFFu) / 16777216.0f;
}

static ImU32 tb_rgba(int r, int g, int b, float a)
{
    if (a < 0.0f) a = 0.0f;
    if (a > 1.0f) a = 1.0f;
    return IM_COL32(r, g, b, (int)(a * 255.0f));
}

// The picture, filling the screen: a slow drift and breath, dimmed a little, then the rain and the vignette.
static void tb_backdrop(ImDrawList *dl, ImVec2 d)
{
    float t = (float)ImGui::GetTime(), W = d.x, H = d.y;
    dl->AddRectFilled(ImVec2(0, 0), d, IM_COL32(6, 6, 9, 255));
    if (tb_picture() && g_tb_w > 0 && g_tb_h > 0) {
        float zoom = 1.04f + 0.025f * (0.5f - 0.5f * cosf(t * 6.2832f / 40.0f));
        float cover = fmaxf(W / (float)g_tb_w, H / (float)g_tb_h) * zoom;
        float pw = (float)g_tb_w * cover, ph = (float)g_tb_h * cover;
        float fx = 0.5f + 0.02f * sinf(t * 6.2832f / 53.0f), fy = 0.5f + 0.015f * cosf(t * 6.2832f / 71.0f);
        float x0 = fminf(0.0f, fmaxf(W - pw, W * 0.5f - fx * pw)), y0 = fminf(0.0f, fmaxf(H - ph, H * 0.5f - fy * ph));
        ImVec2 uv0(-x0 / pw, -y0 / ph), uv1((W - x0) / pw, (H - y0) / ph);
        dl->AddImage(g_tb_tex.GetTexRef(), ImVec2(0, 0), d, uv0, uv1, IM_COL32_WHITE);
        dl->AddRectFilled(ImVec2(0, 0), d, IM_COL32(0, 0, 0, 82));     // a light dimming: the picture stays plain to see
    } else {
        dl->AddRectFilledMultiColor(ImVec2(0, 0), d, IM_COL32(34, 24, 30, 255), IM_COL32(24, 20, 34, 255),
                                    IM_COL32(8, 8, 12, 255), IM_COL32(8, 8, 12, 255));
    }
    // rain: two layers of streaks, falling and slanting, wrapped around the screen
    {
        const float slant = 0.16f;
        for (int layer = 0; layer < 2; layer++) {
            int n = layer ? 150 : 210;
            for (int i = 0; i < n; i++) {
                unsigned id = (unsigned)i + (layer ? 1000u : 0u);
                float xr = tb_hash(id, 1), ph = tb_hash(id, 2);
                float sp = (layer ? 1.35f : 0.8f) * (0.8f + tb_hash(id, 3) * 0.5f);         // screen heights a second
                float len = (layer ? 30.0f : 15.0f) * (0.7f + tb_hash(id, 4) * 0.6f) * (H / 720.0f);
                float al = (layer ? 0.36f : 0.2f) * (0.6f + tb_hash(id, 5) * 0.6f);
                float y = fmodf(t * sp + ph, 1.2f) * H - len;
                float x = fmodf(xr * (W + H * slant) + y * slant, W + H * slant) - H * slant * 0.5f;
                dl->AddLine(ImVec2(x, y), ImVec2(x + len * slant, y + len), tb_rgba(190, 205, 235, al), layer ? 1.4f * H / 720.0f : 1.0f);
            }
        }
    }
    // vignette: the edges darker
    {
        float e = H * 0.22f;
        ImU32 dark = IM_COL32(0, 0, 0, 150), none = IM_COL32(0, 0, 0, 0);
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, e), dark, dark, none, none);
        dl->AddRectFilledMultiColor(ImVec2(0, H - e), ImVec2(W, H), none, none, dark, dark);
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(e * 1.2f, H), dark, none, none, dark);
        dl->AddRectFilledMultiColor(ImVec2(W - e * 1.2f, 0), ImVec2(W, H), none, dark, dark, none);
    }
}

static void tb_glass(ImDrawList *dl, ImVec2 a, ImVec2 b, float r, float alpha, ImU32 edge)
{
    dl->AddRectFilled(a, b, tb_rgba(10, 10, 13, alpha), r);
    dl->AddRect(a, b, edge, r, 0, 1.4f);
    dl->AddLine(ImVec2(a.x + r, a.y + 1.5f), ImVec2(b.x - r, a.y + 1.5f), IM_COL32(255, 255, 255, 60), 1.0f);
}

static void tb_upper(const char *in, char *out, size_t n)
{
    size_t i = 0;
    for (; in && in[i] && i + 1 < n; i++) out[i] = (char)((in[i] >= 'a' && in[i] <= 'z') ? in[i] - 32 : in[i]);
    out[i] = 0;
}

// ---- fighters' pictures ---------------------------------------------------------------------------------------------
// The custom fighters' own pictures are in the portrait atlas (fighter_portraits_ui.inc, mods/portraits/<id>.png). The
// stock fighters' (ids 0..127) are read here, once, from the same folder into an atlas of their own: a tile each.

#include "towers_art.inc"

static ImTextureData g_ts_atlas;
static bool g_ts_reg = false, g_ts_tried = false;
static constexpr int TS_COLS = 16, TS_ROWS = 20, TS_W = 96, TS_H = 128;       // 320 tiles: ids 0..127, then the custom fighters
static unsigned char g_ts_ready[TS_COLS * TS_ROWS];

// A fighter's tile in the atlas, or -1: the stock fighters' (ids 0..127) are their own, the custom ones follow in the bank's order.
static int ts_tile(long id)
{
    if (id >= 0 && id < 128) return (int)id;
    if (id < 1000) return -1;
    for (int i = 0, n = fighter_banks_count(); i < n; i++) {
        const FighterBanksEntry *fb = fighter_banks_at(i);
        if (fb && fb->id == id) return 128 + i < TS_COLS * TS_ROWS ? 128 + i : -1;
    }
    return -1;
}

static void ts_blit(unsigned char *atlas, const unsigned char *src, int w, int h, int idx)
{
    int aw = TS_COLS * TS_W, col = idx % TS_COLS, row = idx / TS_COLS;
    float sc = fmaxf((float)TS_W / (float)w, (float)TS_H / (float)h);        // cover, from the top of the picture
    float ox = ((float)w - (float)TS_W / sc) * 0.5f;
    for (int y = 0; y < TS_H; y++)
        for (int x = 0; x < TS_W; x++) {
            float sx = ox + ((float)x + 0.5f) / sc - 0.5f, sy = ((float)y + 0.5f) / sc - 0.5f;
            int x0 = (int)floorf(sx), y0 = (int)floorf(sy);
            float fx = sx - (float)x0, fy = sy - (float)y0;
            unsigned char *o = atlas + ((size_t)(row * TS_H + y) * (size_t)aw + (size_t)(col * TS_W + x)) * 4;
            for (int c = 0; c < 4; c++) {
                float v = 0.0f;
                for (int k = 0; k < 4; k++) {
                    int xx = x0 + (k & 1), yy = y0 + (k >> 1);
                    float wt = ((k & 1) ? fx : 1.0f - fx) * ((k >> 1) ? fy : 1.0f - fy);
                    xx = xx < 0 ? 0 : xx >= w ? w - 1 : xx;
                    yy = yy < 0 ? 0 : yy >= h ? h - 1 : yy;
                    v += wt * (float)src[((size_t)yy * (size_t)w + (size_t)xx) * 4 + (size_t)c];
                }
                o[c] = (unsigned char)(v + 0.5f);
            }
        }
}

static void ts_load()
{
    static const char *const dirs[] = { "/app0/mods/portraits", "/data/homebrew/PPSA92046/mods/portraits", nullptr };
    if (g_ts_tried) return;
    g_ts_tried = true;
    int aw = TS_COLS * TS_W, ah = TS_ROWS * TS_H, from_png = 0, from_game = 0, tiles = 0;
    unsigned char *buf = (unsigned char *)calloc((size_t)aw * (size_t)ah, 4);
    if (!buf) return;
    ArtPack pack;
    bool have_pack = art_open(pack);         // the game's own screens.viv (the content packs' one when there is one)
    int banks = fighter_banks_count();
    for (int tile = 0; tile < TS_COLS * TS_ROWS; tile++) {
        long id = tile;
        if (tile >= 128) {
            const FighterBanksEntry *fb = tile - 128 < banks ? fighter_banks_at(tile - 128) : nullptr;
            if (!fb) break;
            id = fb->id;
        }
        tiles++;
        bool done = false;
        for (int d = 0; dirs[d] && !done; d++) {           // a picture the player put in mods/portraits wins
            char path[256];
            int w = 0, h = 0, comp = 0;
            snprintf(path, sizeof path, "%s/%ld.png", dirs[d], id);
            unsigned char *img = stbi_load(path, &w, &h, &comp, 4);
            if (!img) continue;
            if (w >= 8 && h >= 8 && w <= 2048 && h <= 2048) { ts_blit(buf, img, w, h, tile); g_ts_ready[tile] = 1; from_png++; done = true; }
            stbi_image_free(img);
        }
        if (!done && have_pack) {
            std::vector<uint8_t> px;
            int w = 0, h = 0;
            if (art_picture(pack, id, px, &w, &h) && w >= 8 && h >= 8) { ts_blit(buf, px.data(), w, h, tile); g_ts_ready[tile] = 1; from_game++; }
        }
    }
    art_close(pack);
    if (from_png + from_game > 0) {
        g_ts_atlas.Create(ImTextureFormat_RGBA32, aw, ah);
        memcpy(g_ts_atlas.GetPixels(), buf, (size_t)aw * (size_t)ah * 4);
        g_ts_atlas.UseColors = true;
        ImGui::RegisterUserTexture(&g_ts_atlas);
        g_ts_reg = true;
    }
    free(buf);
    fprintf(stderr, "[TOWERS] fighters' pictures: %d read from the game's screens.viv%s, %d from mods/portraits (%d fighters looked for)\n",
            from_game, have_pack ? "" : " (not readable)", from_png, tiles);
}

// A fighter's picture filling the box (the top of it, at its own proportions), or false when it has none.
static bool tb_face(ImDrawList *dl, int id, float x, float y, float w, float h, ImU32 tint)
{   // (recursive: a custom fighter without a picture shows its template's)
    float ar = w / h, ta, u0, v0, u1, v1;
    ImVec2 a(x, y), b(x + w, y + h);
    int tile = ts_tile(id);
    if (tile >= 0 && g_ts_reg && g_ts_ready[tile]) {
        int col = tile % TS_COLS, row = tile / TS_COLS;
        ta = (float)TS_W / (float)TS_H;
        u0 = (float)col / TS_COLS; v0 = (float)row / TS_ROWS;
        float tu = 1.0f / TS_COLS, tv = 1.0f / TS_ROWS;
        if (ar > ta) { u1 = u0 + tu; v1 = v0 + tv * (ta / ar); }
        else { float k = ar / ta; u1 = u0 + tu * (0.5f + k * 0.5f); u0 += tu * (0.5f - k * 0.5f); v1 = v0 + tv; }
        dl->AddImage(g_ts_atlas.GetTexRef(), a, b, ImVec2(u0, v0), ImVec2(u1, v1), tint);
        return true;
    }
    int n = fighter_banks_count();
    for (int i = 0; i < n; i++) {
        const FighterBanksEntry *fb = fighter_banks_at(i);
        ImVec2 uv0, uv1;
        if (fb && fb->id == id && g_fp_atlas_reg && fp_tile_uv(i, uv0, uv1)) {
            float tu = uv1.x - uv0.x, tv = uv1.y - uv0.y;
            if (ar > 1.0f) { uv1.y = uv0.y + tv / ar; }
            else { float k = ar; uv1.x = uv0.x + tu * (0.5f + k * 0.5f); uv0.x += tu * (0.5f - k * 0.5f); }
            dl->AddImage(g_fp_atlas.GetTexRef(), a, b, uv0, uv1, tint);
            return true;
        }
    }
    return false;
}

// The picture, or the fighter's initial on a dark card.
static void tb_face_or_initial(ImDrawList *dl, int id, const char *name, float x, float y, float w, float h, ImU32 edge, ImU32 tint)
{
    ImFont *df = ps5ui::display_font();
    if (tb_face(dl, id, x, y, w, h, tint)) return;
    dl->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(40, 40, 52, 235), IM_COL32(26, 26, 34, 235),
                                IM_COL32(12, 12, 18, 235), IM_COL32(22, 22, 30, 235));
    char ini[2] = { name && name[0] ? name[0] : '?', 0 };
    float fs = fminf(w, h) * 0.62f;
    ImVec2 ts = ps5ui::text_size(df, fs, ini);
    ps5ui::text_mid(dl, df, fs, x + (w - ts.x) * 0.5f, y + h * 0.5f, (edge & 0x00FFFFFF) | 0xA0000000, ini);
}

// ---- the page's state ---------------------------------------------------------------------------------------

enum { TB_VIEW_TOWERS, TB_VIEW_SETUP };
enum { TBT_FIGHTER, TBT_PARTNER, TBT_MODS, TBT_VENUE, TBT_START };
static int g_tb_view, g_tb_tab, g_tb_filter, g_tb_mod;
static int g_tb_cur[2];                 // the grids' cursors (a position in the filtered list): fighter, partner
static float g_tb_scroll[3];            // the grids' scroll (rows): fighter, partner, venue
static int g_tb_venue_cur, g_tb_venue = -1;
static double g_tb_open_at = -1.0;
static bool g_tb_was_open = false;

static bool tb_pressed(ImGuiKey pad, ImGuiKey key, bool repeat)
{
    return ImGui::IsKeyPressed(pad, repeat) || ImGui::IsKeyPressed(key, repeat);
}

// The saved run of a mode, with the plain screen's rules (a plain Uptown run is not Free For All).
static bool tb_saved(int mode, TowerRun *out)
{
    using namespace ps5ui;
    int tower = tw_tower(mode);
    bool have = towers_saved(tower, out) != 0;
    if (have && mode == TW_FFA && out->twist != 99) have = false;
    if (have && mode != TW_FFA && tower == 1) have = false;
    return have;
}

// The fighters a mode draws from (Free For All's include the custom ones).
static int tb_pool(int mode, int *ids, int max)
{
    if (mode == ps5ui::TW_FFA) return towers_pool_ffa(ids, max);
    return ps5ui::tw_pool(mode, ids, max);
}

static void tb_start(int mode, bool resume)
{
    using namespace ps5ui;
    static int pool[512];
    int n = tb_pool(mode, pool, 512), tower = tw_tower(mode), ok = 0;
    towers_set_partner_cpu(g_tw_partner_cpu);
    towers_set_mods(g_tw_mods);
    towers_set_venue((g_tw_mods & TOWER_MOD_ONEVENUE) ? g_tb_venue : -1);
    if (resume) {
        if (towers_resume(tower)) g_leave_menu = true;
        return;
    }
    if (n <= 0 || (mode == TW_FFA && n < 4)) return;
    int f1 = g_tw_pick[0] > 0 && g_tw_pick[0] <= n ? pool[g_tw_pick[0] - 1] : -1;
    int f2 = g_tw_pick[1] > 0 && g_tw_pick[1] <= n ? pool[g_tw_pick[1] - 1] : -1;
    if (mode == TW_SINGLE) ok = towers_start(2, f1, 0);
    else if (mode == TW_TAG) ok = towers_start_team(5, f1, 0, f2, 0);
    else ok = towers_start_ffa(f1, 0);
    if (ok) g_leave_menu = true;
    else fprintf(stderr, "[TOWERS] the climb did not start: %s\n", towers_start_error());
}

static ImVec2 tb_pt(float ox, float oy, float x, float y, float s) { return ImVec2(ox + x * s, oy + y * s); }

// Every grid: the pool's indices a filter lets through (the first entry is RANDOM, -1).
static int tb_filtered(const int *pool, int n, int filter, int *out, int max)
{
    int m = 0;
    out[m++] = -1;
    for (int i = 0; i < n && m < max; i++) {
        bool custom = pool[i] >= 100;
        if (filter == 1 && custom) continue;
        if (filter == 2 && !custom) continue;
        out[m++] = i;
    }
    return m;
}

// One fighter grid: the tiles, the cursor, the scroll. `pick` is the current pick (0 RANDOM, else pool index + 1).
// Returns the position a Cross picked, or -2.
static int tb_grid(ImDrawList *dl, float s, float ox, float oy, float x, float y, float w, float h, const int *pool, const int *list,
                   int count, int pick, int *cur, float *scroll, bool live, ImU32 accent)
{
    using namespace ps5ui;
    ImFont *df = display_font();
    const int cols = 8;
    float gap = 10.0f, tw = (w - gap * (cols - 1)) / cols, th = 150.0f;
    int picked = -2;
    if (*cur >= count) *cur = count - 1;
    if (*cur < 0) *cur = 0;
    if (live) {
        if (tb_pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, true) && *cur > 0) (*cur)--;
        if (tb_pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow, true) && *cur < count - 1) (*cur)++;
        if (tb_pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow, true) && *cur >= cols) *cur -= cols;
        if (tb_pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow, true) && *cur + cols < count) *cur += cols;
        else if (tb_pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow, false) && *cur / cols < (count - 1) / cols) *cur = count - 1;
        if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false)) picked = *cur;
    }
    float rows_vis = h / (th + gap), want = (float)(*cur / cols) - (rows_vis - 1.0f) * 0.5f;
    float maxs = fmaxf(0.0f, (float)((count - 1) / cols + 1) - rows_vis);
    want = want < 0.0f ? 0.0f : want > maxs ? maxs : want;
    *scroll += (want - *scroll) * 0.25f;
    dl->PushClipRect(tb_pt(ox, oy, x, y, s), tb_pt(ox, oy, x + w, y + h, s), true);
    for (int k = 0; k < count; k++) {
        int r = k / cols, c = k % cols;
        float tx = x + c * (tw + gap), ty = y + ((float)r - *scroll) * (th + gap);
        if (ty + th < y - 2 || ty > y + h + 2) continue;
        int idx = list[k], id = idx >= 0 ? pool[idx] : -1;
        bool cur_here = k == *cur, chosen = (idx + 1) == pick;
        ImVec2 p0 = tb_pt(ox, oy, tx, ty, s), p1 = tb_pt(ox, oy, tx + tw, ty + th, s);
        if (cur_here) {
            for (int g = 4; g >= 1; g--)
                dl->AddRect(ImVec2(p0.x - g * 2 * s, p0.y - g * 2 * s), ImVec2(p1.x + g * 2 * s, p1.y + g * 2 * s),
                            tb_rgba((int)(accent & 255), (int)((accent >> 8) & 255), (int)((accent >> 16) & 255), 0.10f * (5 - g)), 8 * s, 0, 2.0f * s);
        }
        tb_glass(dl, p0, p1, 8 * s, cur_here ? 0.85f : 0.6f, cur_here ? accent : chosen ? IM_COL32(120, 230, 150, 255) : IM_COL32(255, 255, 255, 40));
        float m = 5 * s, ph = (th - 34.0f) * s;
        char nm[64], up[64];
        if (idx < 0) {
            dl->AddRectFilledMultiColor(ImVec2(p0.x + m, p0.y + m), ImVec2(p1.x - m, p0.y + m + ph), IM_COL32(60, 40, 20, 235), IM_COL32(40, 28, 20, 235),
                                        IM_COL32(18, 14, 12, 235), IM_COL32(30, 22, 16, 235));
            const char *q = "?";
            float fs = ph * 0.6f;
            ImVec2 qs = text_size(df, fs, q);
            text_mid(dl, df, fs, (p0.x + p1.x - qs.x) * 0.5f, p0.y + m + ph * 0.5f, IM_COL32(255, 190, 90, 220), q);
            snprintf(nm, sizeof nm, "RANDOM");
        } else {
            tw_fighter(id, nm, sizeof nm);
            tb_face_or_initial(dl, id, nm, p0.x + m, p0.y + m, (tw - 10.0f) * s, ph, accent, IM_COL32_WHITE);
        }
        tb_upper(nm, up, sizeof up);
        float fs = 17.0f * s;
        ImVec2 ts = text_size(df, fs, up);
        if (ts.x > (tw - 8.0f) * s) { fs *= (tw - 8.0f) * s / ts.x; ts = text_size(df, fs, up); }
        text_mid(dl, df, fs, (p0.x + p1.x - ts.x) * 0.5f, p1.y - 14 * s, cur_here ? IM_COL32(255, 255, 255, 255) : IM_COL32(214, 206, 192, 255), up);
        if (chosen) {
            dl->AddRectFilled(ImVec2(p1.x - 26 * s, p0.y + 4 * s), ImVec2(p1.x - 4 * s, p0.y + 24 * s), IM_COL32(40, 160, 90, 255), 5 * s);
            text_mid(dl, df, 16.0f * s, p1.x - 21 * s, p0.y + 14 * s, IM_COL32_WHITE, "OK");
        }
    }
    dl->PopClipRect();
    return picked;
}

// The Towers page; true when the player left it (or a climb began and the page should close).
// ---- a neon tower for a card: stacked glowing floors, two ribbons of light spiralling round it, a lit stepped base; a crown on
// the Single Man tower, TT / FFA lettering on the others. Floors light up to the climb; the gold ones are the boss floors.
// Plain shapes only (nothing to load). (cx, y0): the card's centre and top, in the page's 1280x720 units.
static void tb_neon(ImDrawList *dl, ImFont *df, float s, float ox, float oy, float cx, float y0, bool sel, int mode,
                    float frac, double now)
{
    using namespace ps5ui;
    static const int tc[3][3] = { { 255, 190, 40 }, { 40, 160, 255 }, { 214, 60, 255 } };
    const int *c = tc[mode < 0 || mode > 2 ? 0 : mode];
    const int N = 10;
    const float top = y0 + 130.0f, pitch = 14.4f, sh = 12.0f;
    const float fade = sel ? 1.0f : 0.82f, bloom = sel ? 1.0f : 0.6f;
    float t = (float)now;
    auto Q = [&](float x, float y) { return ImVec2(ox + (cx + x) * s, oy + y * s); };
    auto col = [&](float k, float a) { return tb_rgba((int)fminf(255.0f, c[0] * k), (int)fminf(255.0f, c[1] * k), (int)fminf(255.0f, c[2] * k), a * fade); };
    auto hw = [&](float y) { float u = (y - top) / (N * pitch); return 55.0f + 22.0f * (u < 0 ? 0 : u > 1 ? 1 : u); };   // narrow at the top
    int lit = (int)(frac * N + 0.5f);
    if (frac > 0.0f && lit < 1) lit = 1;
    if (lit > N) lit = N;
    float pulse = 0.5f + 0.5f * sinf(t * 2.0f);
    float ybase = top + N * pitch;
    // the glow behind and under the tower
    for (int g = 5; g >= 1; g--)
        dl->AddCircleFilled(Q(0, (top + ybase) * 0.5f), (44.0f + g * 22.0f) * s, col(1.0f, (0.030f + 0.012f * pulse * (sel ? 1 : 0)) * (6 - g) * bloom), 44);
    // the floors, from the bottom up: a neon frame with a lit pane inside
    for (int i = 0; i < N; i++) {
        float y = ybase - (i + 1) * pitch + (pitch - sh);
        float w = hw(y + sh * 0.5f);
        bool boss = i == N - 1 || i == 6, on = i < lit;
        int bc[3] = { boss ? 255 : c[0], boss ? 214 : c[1], boss ? 70 : c[2] };
        ImVec2 a = Q(-w, y), b = Q(w, y + sh);
        float rr = sh * 0.5f * s;
        dl->AddRectFilled(a, b, tb_rgba(6, 8, 20, 0.70f * fade), rr);
        if (on) {
            for (int g = 4; g >= 1; g--)
                dl->AddRect(ImVec2(a.x - g * 2.0f * s, a.y - g * 2.0f * s), ImVec2(b.x + g * 2.0f * s, b.y + g * 2.0f * s),
                            tb_rgba(bc[0], bc[1], bc[2], (0.07f + 0.03f * pulse * (sel ? 1 : 0)) * (5 - g) * bloom * fade), rr + g * 2.0f * s, 0, 2.4f * s);
            float fl = sel ? 0.86f + 0.14f * sinf(t * 1.8f + i * 1.7f) : 0.9f;
            ImU32 lo = boss ? tb_rgba(255, 226, 120, fl * fade) : tb_rgba(150, 175, 255, fl * fade), hi = boss ? tb_rgba(255, 246, 190, fl * fade) : tb_rgba(215, 228, 255, fl * fade);
            dl->AddRectFilledMultiColor(ImVec2(a.x + 3.0f * s, a.y + 2.5f * s), ImVec2(b.x - 3.0f * s, b.y - 2.5f * s), hi, hi, lo, lo);
            dl->AddRect(a, b, tb_rgba(bc[0], bc[1], bc[2], fade), rr, 0, 2.2f * s);
            dl->AddRect(a, b, tb_rgba(255, 255, 255, 0.35f * fade), rr, 0, 0.8f * s);
        } else {
            dl->AddRectFilled(ImVec2(a.x + 3.0f * s, a.y + 2.5f * s), ImVec2(b.x - 3.0f * s, b.y - 2.5f * s),
                              boss ? tb_rgba(150, 110, 10, 0.60f * fade) : tb_rgba(80, 100, 160, 0.26f * fade), rr);
            dl->AddRect(a, b, tb_rgba(bc[0], bc[1], bc[2], 0.55f * fade), rr, 0, 1.6f * s);
        }
    }
    // the posts down the sides
    for (int sd = -1; sd <= 1; sd += 2) {
        ImVec2 p = Q(sd * (hw(top) + 3), top), q = Q(sd * (hw(ybase) + 3), ybase);
        dl->AddLine(p, q, col(1.0f, 0.20f * bloom), 7.0f * s);
        dl->AddLine(p, q, col(1.2f, 0.85f), 1.8f * s);
    }
    // two ribbons of light spiralling round the tower, turning slowly: the near side bright, the far side dim
    for (int rb = 0; rb < 2; rb++) {
        const int seg = 72;
        const float turns = 2.6f, spin = t * (sel ? 0.9f : 0.5f) + rb * 3.1416f;
        float lx = 0, ly = 0;
        for (int k = 0; k <= seg; k++) {
            float u = (float)k / seg, ang = u * turns * 6.2832f + spin;
            float y = ybase - 2.0f - u * (ybase - top + 6.0f), r = hw(y) + 17.0f;
            float x = r * sinf(ang), depth = cosf(ang), yy = y + depth * 6.0f;
            if (k) {
                float al = depth > 0 ? 1.0f : 0.25f;
                ImVec2 p = Q(lx, ly), q = Q(x, yy);
                dl->AddLine(p, q, col(1.0f, 0.13f * al * bloom), 11.0f * s);
                dl->AddLine(p, q, col(1.0f, 0.30f * al), 5.0f * s);
                dl->AddLine(p, q, col(1.25f, 0.95f * al), 2.8f * s);
                if (depth > 0.3f) dl->AddLine(p, q, tb_rgba(255, 255, 255, 0.7f * fade), 1.1f * s);
            }
            lx = x; ly = yy;
        }
    }
    // the base: stepped, lit, with the light spilling onto the ground
    {
        float hb = hw(ybase);
        for (int g = 6; g >= 1; g--)
            dl->AddRectFilledMultiColor(Q(-hb - 34 - g * 5.0f, ybase + 24 - g * 4.0f), Q(hb + 34 + g * 5.0f, ybase + 28),
                                        col(1.0f, 0.0f), col(1.0f, 0.0f), col(1.0f, 0.06f * bloom * 1.4f), col(1.0f, 0.06f * bloom * 1.4f));
        ImVec2 a1 = Q(-hb - 12, ybase + 2), b1 = Q(hb + 12, ybase + 11), a2 = Q(-hb - 28, ybase + 11), b2 = Q(hb + 28, ybase + 21);
        dl->AddRectFilled(a1, b1, tb_rgba(6, 8, 20, 0.8f * fade), 2 * s);
        dl->AddRectFilled(a2, b2, tb_rgba(6, 8, 20, 0.8f * fade), 2 * s);
        for (int g = 3; g >= 1; g--)
            dl->AddRect(ImVec2(a2.x - g * 2 * s, a2.y - g * 2 * s), ImVec2(b2.x + g * 2 * s, b2.y + g * 2 * s), col(1.0f, 0.07f * (4 - g) * bloom), 3 * s, 0, 2.4f * s);
        dl->AddRect(a1, b1, col(1.1f, 0.95f), 2 * s, 0, 2.0f * s);
        dl->AddRect(a2, b2, col(1.1f, 1.0f), 2 * s, 0, 2.2f * s);
        dl->AddLine(ImVec2(a2.x, b2.y), ImVec2(b2.x, b2.y), tb_rgba(255, 255, 255, 0.7f * fade), 1.2f * s);
        // the little lights along the base
        for (int k = 0; k < 7; k++) {
            float lx2 = -hb - 20 + (hb * 2 + 40) * (k / 6.0f), tw2 = 0.55f + 0.45f * sinf(t * 2.3f + k * 1.9f);
            dl->AddCircleFilled(Q(lx2, ybase + 16), 1.9f * s, tb_rgba(255, 255, 255, tw2 * fade), 8);
        }
    }
    // sparkles drifting round the tower
    for (int k = 0; k < 7; k++) {
        float ph = fmodf(t * 0.35f + k * 0.147f, 1.0f), tw2 = sinf(ph * 3.1416f);
        float sx = (k % 2 ? 1 : -1) * (hw(ybase) + 14 + (k * 37 % 29)), sy = ybase - 10 - ph * (ybase - top + 20) ;
        float r = (2.0f + 4.5f * tw2) * s;
        ImVec2 p = Q(sx, sy);
        dl->AddLine(ImVec2(p.x - r, p.y), ImVec2(p.x + r, p.y), tb_rgba(255, 255, 255, 0.85f * tw2 * fade), 1.3f * s);
        dl->AddLine(ImVec2(p.x, p.y - r), ImVec2(p.x, p.y + r), tb_rgba(255, 255, 255, 0.85f * tw2 * fade), 1.3f * s);
        dl->AddCircleFilled(p, 1.6f * s, col(1.3f, 0.9f * tw2), 8);
    }
    // the top: a crown for Single Man, lettering for the others
    {
        float ty = top - 4.0f;
        if (mode == 0) {
            for (int g = 5; g >= 1; g--)
                dl->AddCircleFilled(Q(0, ty - 14), (12.0f + g * 8.0f) * s, tb_rgba(255, 200, 70, (0.10f + 0.04f * pulse) * (6 - g) * 0.55f * fade * bloom), 36);
            const ImU32 gold = tb_rgba(255, 204, 64, fade), deep = tb_rgba(214, 146, 28, fade), lite = tb_rgba(255, 244, 170, fade);
            static const float px[5] = { -28, -14, 0, 14, 28 }, py[5] = { -24, -28, -38, -28, -24 };
            for (int i = 0; i < 5; i++) {
                dl->AddTriangleFilled(Q(px[i] - 15, ty - 10), Q(px[i], ty + py[i]), Q(px[i] + 15, ty - 10), gold);
                dl->AddTriangleFilled(Q(px[i] - 5, ty - 10), Q(px[i], ty + py[i]), Q(px[i] + 3, ty - 10), lite);
                dl->AddCircleFilled(Q(px[i], ty + py[i]), 2.8f * s, tb_rgba(255, 252, 232, fade), 10);
            }
            dl->AddRectFilled(Q(-32, ty - 10), Q(32, ty + 1), deep);
            dl->AddRectFilled(Q(-32, ty - 10), Q(32, ty - 7), gold);
            for (int i = -1; i <= 1; i++) dl->AddCircleFilled(Q(i * 17.0f, ty - 4), 2.5f * s, tb_rgba(255, 90, 60, fade), 10);
            int k = (int)(t * 1.5f) % 5;
            float tw = 0.5f + 0.5f * sinf(t * 9.0f), r = (3.5f + 4.5f * tw) * s;
            ImVec2 p = Q(px[k], ty + py[k]);
            dl->AddLine(ImVec2(p.x - r, p.y), ImVec2(p.x + r, p.y), tb_rgba(255, 255, 255, 0.9f * fade), 1.3f * s);
            dl->AddLine(ImVec2(p.x, p.y - r), ImVec2(p.x, p.y + r), tb_rgba(255, 255, 255, 0.9f * fade), 1.3f * s);
        } else {
            const char *word = mode == 1 ? "TT" : "FFA";
            float fs = 42.0f * s, w = text_size(df, fs, word).x;
            for (int g = 0; g < 8; g++)
                text_mid(dl, df, fs, ox + cx * s - w * 0.5f + cosf(g * 0.7854f) * 3.6f * s, oy + (ty - 14) * s + sinf(g * 0.7854f) * 3.6f * s, col(1.0f, 0.22f * bloom), word);
            text_mid(dl, df, fs, ox + cx * s - w * 0.5f, oy + (ty - 14) * s, col(1.3f, 1.0f), word);
            text_mid(dl, df, fs, ox + cx * s - w * 0.5f + 1.0f * s, oy + (ty - 15) * s, tb_rgba(255, 255, 255, 0.35f * fade), word);
        }
    }
}

static bool towers_hub_draw(ImVec2 d)
{
    using namespace ps5ui;
    static int pool[512], list[520], vlist[96];
    static const char *const k_title[TW_MODES] = { "SINGLE MAN", "TAG TEAM", "FREE FOR ALL" };
    static const char *const k_blurb[TW_MODES] = {
        "One fighter. Up to 100 floors. Every win takes you higher.",
        "You and a partner, CPU or Player 2. Bosses wait on floors 10, 20 and 30.",
        "Four-way brawls. Twenty floors, three new rivals each time.",
    };
    static const int k_col[TW_MODES][3] = { { 255, 150, 40 }, { 80, 190, 255 }, { 255, 60, 170 } };
    static const int k_floors[TW_MODES] = { 100, 36, 20 };
    static const char *const k_mod_name[3] = { "NO HEALING", "ONE VENUE", "NO BLAZINS" };
    static const char *const k_mod_what[3] = { "Your health carries over from fight to fight: no refill after a win.",
                                               "Every floor is fought at one venue. You choose which on the VENUE tab.",
                                               "Nobody's meter ever fills: no Blazins for you or for them." };
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    ImFont *df = display_font(), *bf = ImGui::GetFont();
    double now = ImGui::GetTime();
    bool leave = false;
    float s = fminf(d.x / 1280.0f, d.y / 720.0f), ox = (d.x - 1280.0f * s) * 0.5f, oy = (d.y - 720.0f * s) * 0.5f;
    auto P = [&](float x, float y) { return ImVec2(ox + x * s, oy + y * s); };
    char a[160], b[96], c[96];

    if (!g_tb_was_open) {
        ts_load();
        fp_ensure_atlas();
        {   static bool said = false;
            if (!said && g_fp_atlas_reg) {
                said = true;
                for (int i = 0; i < fighter_banks_count() && i < (int)g_fp_tile_ready.size(); i++) {
                    const FighterBanksEntry *fb = fighter_banks_at(i);
                    if (fb && !g_fp_tile_ready[i] && !(ts_tile(fb->id) >= 0 && g_ts_ready[ts_tile(fb->id)]))
                        fprintf(stderr, "[TOWERS] no picture for %d \"%s\": none in the game's screens.viv or in mods/portraits (it shows its initial)\n", fb->id, fb->name);
                }
            }
        }                        // the pictures are read here, on the menu, not in a floor's loading
        g_tb_open_at = now; g_tb_view = TB_VIEW_TOWERS; g_tb_tab = 0; g_tb_mod = 0; g_tb_filter = 0;
        g_tb_cur[0] = g_tb_cur[1] = 0; g_tb_venue_cur = 0; g_tb_venue = -1;
        g_tb_scroll[0] = g_tb_scroll[1] = g_tb_scroll[2] = 0.0f;
    }
    g_tb_was_open = true;
    bool live = now - g_tb_open_at > 0.4;       // the press that opened the page must not act on it

    TowersView v;
    towers_view(&v);
    bool over = v.state == TOWERS_LOST || v.state == TOWERS_CLEARED;
    TowerRun saved;
    bool have = tb_saved(g_tw_mode, &saved);
    int n = tb_pool(g_tw_mode, pool, 512);
    bool tag = g_tw_mode == TW_TAG;
    bool few = g_tw_mode == TW_FFA && n < 4;
    ImU32 accent = IM_COL32(k_col[g_tw_mode][0], k_col[g_tw_mode][1], k_col[g_tw_mode][2], 255);

    // the tabs of the set-up
    int tabs[5], nt = 0;
    tabs[nt++] = TBT_FIGHTER;
    if (tag) tabs[nt++] = TBT_PARTNER;
    tabs[nt++] = TBT_MODS;
    if (g_tw_mods & TOWER_MOD_ONEVENUE) tabs[nt++] = TBT_VENUE;
    tabs[nt++] = TBT_START;
    if (g_tb_tab >= nt) g_tb_tab = nt - 1;
    int tab = tabs[g_tb_tab];
    int vcount = 0;
    if (g_tb_view == TB_VIEW_SETUP && tab == TBT_VENUE) {
        vlist[0] = -1;
        vcount = 1 + towers_venues(tw_tower(g_tw_mode), g_tw_mode == TW_FFA, vlist + 1, 95);
    }

    // ---- input and the grids' picks
    int pick_cur = -2;
    bool start_now = false;
    if (live && over) {
        if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false)) { towers_done(); g_tb_view = TB_VIEW_TOWERS; }
        else if (tb_pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape, false)) { towers_done(); leave = true; }
    } else if (live && g_tb_view == TB_VIEW_TOWERS) {
        if (tb_pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, true)) g_tw_mode = (g_tw_mode + TW_MODES - 1) % TW_MODES;
        if (tb_pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow, true)) g_tw_mode = (g_tw_mode + 1) % TW_MODES;
        if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false) && !few) {
            if (have) tb_start(g_tw_mode, true); else { g_tb_view = TB_VIEW_SETUP; g_tb_tab = 0; g_tb_filter = 0; }
        }
        if (have && !few && tb_pressed(ImGuiKey_GamepadFaceUp, ImGuiKey_N, false)) { g_tb_view = TB_VIEW_SETUP; g_tb_tab = 0; g_tb_filter = 0; }
        if (tb_pressed(ImGuiKey_GamepadFaceLeft, ImGuiKey_M, false) && !few) {
            g_tb_view = TB_VIEW_SETUP; g_tb_filter = 0;
            g_tb_tab = tag ? 2 : 1;                         // the MODIFIERS tab
        }
        if (tb_pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape, false)) leave = true;
        g_tb_venue = -1;
    } else if (live && g_tb_view == TB_VIEW_SETUP) {
        if (tb_pressed(ImGuiKey_GamepadL1, ImGuiKey_Q, false)) g_tb_tab = (g_tb_tab + nt - 1) % nt;
        if (tb_pressed(ImGuiKey_GamepadR1, ImGuiKey_E, false)) g_tb_tab = (g_tb_tab + 1) % nt;
        if (tb_pressed(ImGuiKey_GamepadL2, ImGuiKey_Z, false)) { g_tb_filter = (g_tb_filter + 2) % 3; g_tb_cur[0] = g_tb_cur[1] = 0; }
        if (tb_pressed(ImGuiKey_GamepadR2, ImGuiKey_X, false)) { g_tb_filter = (g_tb_filter + 1) % 3; g_tb_cur[0] = g_tb_cur[1] = 0; }
        if (tb_pressed(ImGuiKey_GamepadFaceUp, ImGuiKey_N, false) && !few) start_now = true;
        if (tb_pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape, false)) g_tb_view = TB_VIEW_TOWERS;
        if (tab == TBT_PARTNER && tb_pressed(ImGuiKey_GamepadFaceLeft, ImGuiKey_M, false)) g_tw_partner_cpu = !g_tw_partner_cpu;
        if (tab == TBT_MODS) {
            if (tb_pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow, true)) g_tb_mod = (g_tb_mod + 2) % 3;
            if (tb_pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow, true)) g_tb_mod = (g_tb_mod + 1) % 3;
            if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false)) g_tw_mods ^= 1 << g_tb_mod;
        }
        if (tab == TBT_START && tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false) && !few) start_now = true;
    }

    // ---- the picture, the rain
    tb_backdrop(dl, d);

    // ---- the results of a run
    if (over) {
        const TowerRun *run = towers_run();
        bool cleared = v.state == TOWERS_CLEARED;
        int beaten = cleared ? v.floors : (v.last_floor > 0 ? v.last_floor - 1 : v.floor - 1);
        if (beaten < 0) beaten = 0;
        bool ffa = towers_run_is_ffa() != 0;
        const char *mode = ffa ? "FREE FOR ALL" : v.team ? "TAG TEAM" : "SINGLE MAN";
        ImU32 hot = cleared ? IM_COL32(255, 210, 74, 255) : IM_COL32(255, 80, 80, 255);
        text_mid(dl, df, 22.0f * s, ox + 48 * s, oy + 40 * s, IM_COL32(255, 150, 40, 255), mode);
        text_mid(dl, df, 80.0f * s, ox + 48 * s, oy + 100 * s, hot, cleared ? "TOWER CLEARED" : "RUN OVER");
        snprintf(a, sizeof a, "%d", beaten);
        text_mid(dl, df, 150.0f * s, ox + 48 * s, oy + 250 * s, IM_COL32(244, 236, 224, 255), a);
        float bw = text_size(df, 150.0f * s, a).x;
        snprintf(a, sizeof a, "OF %d FLOORS BEATEN", v.floors);
        text_mid(dl, df, 26.0f * s, ox + 48 * s + bw + 18 * s, oy + 262 * s, IM_COL32(190, 184, 172, 255), a);
        if (v.new_best) text_mid(dl, df, 26.0f * s, ox + 48 * s + bw + 18 * s, oy + 224 * s, IM_COL32(255, 210, 74, 255), "A NEW BEST RUN");
        else { snprintf(a, sizeof a, "BEST RUN  %d", v.best); text_mid(dl, df, 24.0f * s, ox + 48 * s + bw + 18 * s, oy + 224 * s, IM_COL32(255, 210, 74, 255), a); }
        // who you were, who beat you
        {
            int ids[2] = { v.fighter, v.fighter2 }, nl = v.team ? 2 : 1;
            float pw = 150, ph = 190, x = 48, y = 330;
            text_mid(dl, df, 18.0f * s, ox + x * s, oy + (y - 14) * s, IM_COL32(150, 144, 134, 255), v.team ? "YOUR TEAM" : "YOUR FIGHTER");
            for (int i = 0; i < nl; i++) {
                tw_fighter(ids[i], b, sizeof b);
                ImVec2 p0 = P(x + i * (pw + 12), y), p1 = P(x + i * (pw + 12) + pw, y + ph);
                tb_glass(dl, p0, p1, 10 * s, 0.7f, IM_COL32(80, 190, 255, 255));
                tb_face_or_initial(dl, ids[i], b, p0.x + 6 * s, p0.y + 6 * s, (pw - 12) * s, (ph - 40) * s, IM_COL32(80, 190, 255, 255), IM_COL32_WHITE);
                char up[64]; tb_upper(b, up, sizeof up);
                float fs = 18.0f * s; ImVec2 ts = text_size(df, fs, up);
                if (ts.x > (pw - 8) * s) { fs *= (pw - 8) * s / ts.x; ts = text_size(df, fs, up); }
                text_mid(dl, df, fs, (p0.x + p1.x - ts.x) * 0.5f, p1.y - 16 * s, IM_COL32(244, 236, 224, 255), up);
            }
            if (!cleared && v.last_opponent >= 0) {
                int foes[2] = { v.last_opponent, v.last_opponent2 }, nf = v.team && v.last_opponent2 >= 0 ? 2 : 1;
                float x2 = 430;
                text_mid(dl, df, 18.0f * s, ox + x2 * s, oy + (y - 14) * s, IM_COL32(150, 144, 134, 255), v.left_fight ? "THE FIGHT YOU LEFT" : "BEATEN BY");
                for (int i = 0; i < nf; i++) {
                    tw_fighter(foes[i], b, sizeof b);
                    ImVec2 p0 = P(x2 + i * (pw + 12), y), p1 = P(x2 + i * (pw + 12) + pw, y + ph);
                    tb_glass(dl, p0, p1, 10 * s, 0.7f, IM_COL32(255, 70, 70, 255));
                    tb_face_or_initial(dl, foes[i], b, p0.x + 6 * s, p0.y + 6 * s, (pw - 12) * s, (ph - 40) * s, IM_COL32(255, 70, 70, 255), IM_COL32_WHITE);
                    char up[64]; tb_upper(b, up, sizeof up);
                    float fs = 18.0f * s; ImVec2 ts = text_size(df, fs, up);
                    if (ts.x > (pw - 8) * s) { fs *= (pw - 8) * s / ts.x; ts = text_size(df, fs, up); }
                    text_mid(dl, df, fs, (p0.x + p1.x - ts.x) * 0.5f, p1.y - 16 * s, IM_COL32(244, 236, 224, 255), up);
                }
            }
        }
        // the numbers
        {
            float x = 860, y = 322;
            tb_glass(dl, P(x, y), P(1232, y + 300), 12 * s, 0.7f, IM_COL32(255, 255, 255, 50));
            auto line = [&](int i, const char *k, const char *val) {
                text_mid(dl, df, 20.0f * s, ox + (x + 22) * s, oy + (y + 32 + i * 40) * s, IM_COL32(170, 162, 150, 255), k);
                text_mid(dl, df, 24.0f * s, ox + 1210 * s - text_size(df, 24.0f * s, val).x, oy + (y + 32 + i * 40) * s, IM_COL32(244, 236, 224, 255), val);
            };
            int i = 0;
            if (!cleared) {
                snprintf(a, sizeof a, "FLOOR %d", v.last_floor > 0 ? v.last_floor : v.floor);
                line(i++, "LOST ON", v.left_fight ? "LEFT THE FIGHT" : v.draw_loss ? "A SECOND DRAW" : a);
            }
            tw_time(v.climb_ms, a, sizeof a);
            line(i++, "TIME IN FIGHTS", a);
            snprintf(a, sizeof a, "%d", run ? run->draws : 0);
            line(i++, "DRAWS", a);
            if (run && run->skipped) { snprintf(a, sizeof a, "%d", run->skipped); line(i++, "FLOORS PASSED", a); }
            int mods = towers_run_mods();
            snprintf(a, sizeof a, "%s%s%s%s", (mods & TOWER_MOD_NOHEAL) ? "NO HEALING " : "", (mods & TOWER_MOD_ONEVENUE) ? "ONE VENUE " : "",
                     (mods & TOWER_MOD_NOBLAZIN) ? "NO BLAZINS" : "", mods ? "" : "NONE");
            line(i++, "MODIFIERS", a);
            snprintf(a, sizeof a, "%08X", v.seed);
            line(i++, "SEED", a);
        }
        // the legend
        {
            float cy = oy + 668 * s, gh = 24.0f * s, x = ox + 48 * s;
            x += draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, G_CROSS) + 8 * s;
            text_mid(dl, df, 21.0f * s, x, cy, IM_COL32(214, 206, 192, 255), "BACK TO THE TOWERS");
            x += text_size(df, 21.0f * s, "BACK TO THE TOWERS").x + 30 * s;
            x += draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, G_CIRCLE) + 8 * s;
            text_mid(dl, df, 21.0f * s, x, cy, IM_COL32(214, 206, 192, 255), "CLOSE");
        }
        if (leave) g_tb_was_open = false;
        return leave;
    }

    // ---- header
    {
        float big = 58.0f * s;
        text_mid(dl, df, big, ox + 48 * s, oy + 58 * s, IM_COL32(244, 236, 224, 255), "TOWERS");
        float w = text_size(df, big, "TOWERS").x;
        text_mid(dl, df, 20.0f * s, ox + 48 * s + w + 18 * s, oy + 68 * s, IM_COL32(255, 150, 40, 255), g_tb_view == TB_VIEW_SETUP ? k_title[g_tw_mode] : "CLIMB TO THE TOP");
        int best = towers_best(tw_tower(g_tw_mode));
        snprintf(a, sizeof a, "BEST FLOOR  %d", best);
        float bw = text_size(df, 30.0f * s, a).x;
        text_mid(dl, df, 30.0f * s, ox + 1232 * s - bw, oy + 62 * s, IM_COL32(255, 210, 74, 255), a);
    }

    if (g_tb_view == TB_VIEW_TOWERS) {
        // ---- the three cards
        for (int m = 0; m < TW_MODES; m++) {
            bool sel = m == g_tw_mode;
            float x = 48 + m * 404.0f, y = 120 + (sel ? -8.0f : 0.0f), w = 380, h = 340;
            ImU32 col = IM_COL32(k_col[m][0], k_col[m][1], k_col[m][2], 255);
            ImVec2 p0 = P(x, y), p1 = P(x + w, y + h);
            if (sel) {
                for (int g = 5; g >= 1; g--)
                    dl->AddRect(ImVec2(p0.x - g * 3 * s, p0.y - g * 3 * s), ImVec2(p1.x + g * 3 * s, p1.y + g * 3 * s),
                                tb_rgba(k_col[m][0], k_col[m][1], k_col[m][2], 0.07f * (6 - g)), 16 * s, 0, 3.0f * s);
            }
            tb_glass(dl, p0, p1, 14 * s, sel ? 0.72f : 0.55f, sel ? col : IM_COL32(255, 255, 255, 46));
            text_mid(dl, df, 40.0f * s, p0.x + 20 * s, p0.y + 38 * s, sel ? col : tb_rgba(k_col[m][0], k_col[m][1], k_col[m][2], 0.7f), k_title[m]);
            dl->AddText(bf, 17.0f * s, ImVec2(p0.x + 20 * s, p0.y + 68 * s), IM_COL32(205, 196, 182, sel ? 255 : 190), k_blurb[m], nullptr, (w - 40) * s);
            // the tower: a column of floors, lit up to the saved run (or the best run), the gold ones are bosses
            TowerRun sv;
            bool hv = tb_saved(m, &sv);
            int best = towers_best(tw_tower(m));
            float frac = hv && sv.floors > 0 ? (float)(sv.floor - 1) / (float)sv.floors : (float)best / (float)k_floors[m];
            tb_neon(dl, df, s, ox, oy, x + w * 0.5f, y, sel, m, frac, now);      // the neon tower (update 17)
            if (hv) snprintf(a, sizeof a, "FLOOR %d / %d", sv.floor, sv.floors); else snprintf(a, sizeof a, "BEST %d", best);
            text_mid(dl, df, 24.0f * s, p0.x + 20 * s, p1.y - 26 * s, IM_COL32(255, 210, 74, 255), a);
            const char *tag2 = hv ? "SAVED RUN" : "NEW CLIMB";
            text_mid(dl, df, 22.0f * s, p1.x - 20 * s - text_size(df, 22.0f * s, tag2).x, p1.y - 26 * s,
                     hv ? IM_COL32(120, 230, 150, 255) : IM_COL32(190, 184, 172, 255), tag2);
        }
        // ---- what the next climb is set to
        {
            float y = 484;
            tb_glass(dl, P(48, y), P(1232, y + 110), 12 * s, 0.55f, IM_COL32(255, 255, 255, 40));
            auto who = [&](int slot, char *out, size_t sz) {
                int pick = g_tw_pick[slot];
                if (pick <= 0 || pick > n) snprintf(out, sz, "RANDOM"); else tw_fighter(pool[pick - 1], out, sz);
                char up[96]; tb_upper(out, up, sizeof up); snprintf(out, sz, "%s", up);
            };
            who(0, b, sizeof b);
            snprintf(a, sizeof a, "FIGHTER  %s", b);
            text_mid(dl, df, 24.0f * s, ox + 70 * s, oy + (y + 30) * s, IM_COL32(236, 228, 214, 255), a);
            if (tag) {
                who(1, c, sizeof c);
                snprintf(a, sizeof a, "PARTNER  %s  (%s)", c, g_tw_partner_cpu ? "CPU" : "PLAYER 2");
                text_mid(dl, df, 24.0f * s, ox + 520 * s, oy + (y + 30) * s, IM_COL32(236, 228, 214, 255), a);
            }
            int mods = g_tw_mods;
            snprintf(a, sizeof a, "MODIFIERS  %s%s%s%s", (mods & TOWER_MOD_NOHEAL) ? "NO HEALING   " : "", (mods & TOWER_MOD_ONEVENUE) ? "ONE VENUE   " : "",
                     (mods & TOWER_MOD_NOBLAZIN) ? "NO BLAZINS" : "", mods ? "" : "NONE");
            text_mid(dl, df, 24.0f * s, ox + 70 * s, oy + (y + 66) * s, mods ? IM_COL32(255, 90, 160, 255) : IM_COL32(170, 162, 150, 255), a);
            snprintf(a, sizeof a, "%d FIGHTERS", n);
            text_mid(dl, df, 18.0f * s, ox + 1212 * s - text_size(df, 18.0f * s, a).x, oy + (y + 66) * s, IM_COL32(150, 144, 134, 255), a);
            dl->AddText(bf, 16.0f * s, ImVec2(ox + 70 * s, oy + (y + 84) * s), IM_COL32(170, 162, 150, 255),
                        have ? "Cross continues the saved run. Triangle starts a new climb: pick the fighter, the modifiers and the venue first."
                             : "Cross opens the set-up: pick the fighter, the modifiers and the venue, then start.");
        }
    } else {
        // ---- the set-up: the tabs, then the tab's own content
        {
            float x = 48;
            x += draw_glyph(dl, P(x, 108), 26.0f * s, G_L1) / s + 8;
            for (int i = 0; i < nt; i++) {
                static const char *const names[5] = { "FIGHTER", "PARTNER", "MODIFIERS", "VENUE", "START" };
                const char *nm = names[tabs[i]];
                bool on = i == g_tb_tab;
                float tw = text_size(df, 22.0f * s, nm).x / s, cw = tw + 40;
                ImVec2 q0 = P(x, 104), q1 = P(x + cw, 140);
                dl->AddRectFilled(q0, q1, on ? tb_rgba(k_col[g_tw_mode][0], k_col[g_tw_mode][1], k_col[g_tw_mode][2], 0.28f) : IM_COL32(0, 0, 0, 110), 18 * s);
                dl->AddRect(q0, q1, on ? accent : IM_COL32(120, 114, 106, 255), 18 * s, 0, on ? 2.4f * s : 1.4f * s);
                text_mid(dl, df, 22.0f * s, q0.x + 20 * s, (q0.y + q1.y) * 0.5f, on ? IM_COL32(255, 255, 255, 255) : IM_COL32(176, 168, 156, 255), nm);
                x += cw + 10;
            }
            x += 6;
            draw_glyph(dl, P(x, 108), 26.0f * s, G_R1);
        }
        tb_glass(dl, P(48, 152), P(1232, 636), 12 * s, 0.6f, IM_COL32(255, 255, 255, 40));
        if (tab == TBT_FIGHTER || tab == TBT_PARTNER) {
            int slot = tab == TBT_FIGHTER ? 0 : 1;
            int cnt = tb_filtered(pool, n, g_tb_filter, list, 520);
            static const char *const fl[3] = { "ALL", "STOCK", "CUSTOM" };
            float cx = 70;
            for (int i = 0; i < 3; i++) {
                float tw = text_size(df, 18.0f * s, fl[i]).x / s, cw = tw + 28;
                ImVec2 q0 = P(cx, 162), q1 = P(cx + cw, 188);
                bool on = i == g_tb_filter;
                dl->AddRectFilled(q0, q1, on ? IM_COL32(255, 255, 255, 50) : IM_COL32(0, 0, 0, 100), 13 * s);
                dl->AddRect(q0, q1, on ? IM_COL32(255, 255, 255, 220) : IM_COL32(120, 114, 106, 255), 13 * s, 0, 1.4f * s);
                text_mid(dl, df, 18.0f * s, q0.x + 14 * s, (q0.y + q1.y) * 0.5f, on ? IM_COL32_WHITE : IM_COL32(176, 168, 156, 255), fl[i]);
                cx += cw + 8;
            }
            snprintf(a, sizeof a, "%d FIGHTERS", cnt - 1);
            text_mid(dl, df, 18.0f * s, ox + (cx + 8) * s, oy + 175 * s, IM_COL32(150, 144, 134, 255), a);
            if (tab == TBT_PARTNER) {
                snprintf(a, sizeof a, "PARTNER IS  %s", g_tw_partner_cpu ? "CPU" : "PLAYER 2");
                float pw = text_size(df, 20.0f * s, a).x / s;
                text_mid(dl, df, 20.0f * s, ox + (1212 - pw) * s, oy + 175 * s, IM_COL32(255, 210, 74, 255), a);
            }
            int got = tb_grid(dl, s, ox, oy, 70, 198, 1140, 428, pool, list, cnt, g_tw_pick[slot], &g_tb_cur[slot], &g_tb_scroll[slot], live, accent);
            if (got >= 0 && got < cnt) {
                g_tw_pick[slot] = list[got] + 1;              // -1 (RANDOM) + 1 = 0
                g_tb_tab = (g_tb_tab + 1) % nt;
            }
            (void)pick_cur;
        } else if (tab == TBT_MODS) {
            for (int i = 0; i < 3; i++) {
                bool on = (g_tw_mods >> i) & 1, foc = g_tb_mod == i;
                float y = 176 + i * 140.0f;
                ImVec2 p0 = P(70, y), p1 = P(1210, y + 120);
                tb_glass(dl, p0, p1, 12 * s, foc ? 0.82f : 0.5f, foc ? IM_COL32(255, 255, 255, 190) : on ? IM_COL32(255, 60, 142, 200) : IM_COL32(255, 255, 255, 36));
                // the switch
                ImVec2 s0 = P(96, y + 36), s1 = P(180, y + 84);
                dl->AddRectFilled(s0, s1, on ? IM_COL32(255, 60, 142, 255) : IM_COL32(70, 66, 62, 255), 24 * s);
                float kx = on ? s1.x - 24 * s : s0.x + 24 * s;
                dl->AddRectFilled(ImVec2(kx - 18 * s, s0.y + 6 * s), ImVec2(kx + 18 * s, s1.y - 6 * s), IM_COL32(244, 236, 224, 255), 18 * s);
                text_mid(dl, df, 36.0f * s, ox + 216 * s, oy + (y + 40) * s, on ? IM_COL32(255, 255, 255, 255) : IM_COL32(214, 206, 192, 255), k_mod_name[i]);
                dl->AddText(bf, 19.0f * s, ImVec2(ox + 216 * s, oy + (y + 66) * s), IM_COL32(205, 196, 182, 255), k_mod_what[i], nullptr, 940 * s);
                text_mid(dl, df, 26.0f * s, ox + 1190 * s - text_size(df, 26.0f * s, on ? "ON" : "OFF").x, oy + (y + 60) * s,
                         on ? IM_COL32(255, 90, 160, 255) : IM_COL32(150, 144, 134, 255), on ? "ON" : "OFF");
            }
        } else if (tab == TBT_VENUE) {
            const int cols = 4;
            float gap = 12.0f, tw = (1140.0f - gap * (cols - 1)) / cols, th = 64.0f;
            if (live) {
                if (tb_pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, true) && g_tb_venue_cur > 0) g_tb_venue_cur--;
                if (tb_pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow, true) && g_tb_venue_cur < vcount - 1) g_tb_venue_cur++;
                if (tb_pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow, true) && g_tb_venue_cur >= cols) g_tb_venue_cur -= cols;
                if (tb_pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow, true) && g_tb_venue_cur + cols < vcount) g_tb_venue_cur += cols;
                if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false)) {
                    g_tb_venue = vlist[g_tb_venue_cur];
                    g_tb_tab = (g_tb_tab + 1) % nt;
                }
            }
            if (g_tb_venue_cur >= vcount) g_tb_venue_cur = vcount - 1;
            if (g_tb_venue_cur < 0) g_tb_venue_cur = 0;
            float rows_vis = 428.0f / (th + gap), want = (float)(g_tb_venue_cur / cols) - (rows_vis - 1.0f) * 0.5f;
            float maxs = fmaxf(0.0f, (float)((vcount - 1) / cols + 1) - rows_vis);
            want = want < 0.0f ? 0.0f : want > maxs ? maxs : want;
            g_tb_scroll[2] += (want - g_tb_scroll[2]) * 0.25f;
            text_mid(dl, df, 20.0f * s, ox + 70 * s, oy + 175 * s, IM_COL32(255, 90, 160, 255), "WHERE EVERY FLOOR IS FOUGHT");
            dl->PushClipRect(P(70, 198), P(1210, 626), true);
            for (int k = 0; k < vcount; k++) {
                int r = k / cols, c2 = k % cols;
                float tx = 70 + c2 * (tw + gap), ty = 198 + ((float)r - g_tb_scroll[2]) * (th + gap);
                if (ty + th < 196 || ty > 628) continue;
                bool foc = k == g_tb_venue_cur, chosen = vlist[k] == g_tb_venue;
                ImVec2 p0 = P(tx, ty), p1 = P(tx + tw, ty + th);
                tb_glass(dl, p0, p1, 8 * s, foc ? 0.85f : 0.6f, foc ? accent : chosen ? IM_COL32(120, 230, 150, 255) : IM_COL32(255, 255, 255, 40));
                char nm[64], up[64];
                if (vlist[k] < 0) snprintf(nm, sizeof nm, "RANDOM"); else snprintf(nm, sizeof nm, "%s", towers_venue_name(vlist[k]));
                tb_upper(nm, up, sizeof up);
                float fs = 22.0f * s; ImVec2 ts = text_size(df, fs, up);
                if (ts.x > (tw - 24) * s) { fs *= (tw - 24) * s / ts.x; ts = text_size(df, fs, up); }
                text_mid(dl, df, fs, p0.x + 14 * s, (p0.y + p1.y) * 0.5f, foc ? IM_COL32_WHITE : IM_COL32(214, 206, 192, 255), up);
                if (chosen) text_mid(dl, df, 16.0f * s, p1.x - 30 * s, (p0.y + p1.y) * 0.5f, IM_COL32(120, 230, 150, 255), "OK");
            }
            dl->PopClipRect();
        } else {
            // START: what the climb will be, and the button
            {
                auto who = [&](int slot, char *out, size_t sz) {
                    int pick = g_tw_pick[slot];
                    if (pick <= 0 || pick > n) snprintf(out, sz, "RANDOM"); else tw_fighter(pool[pick - 1], out, sz);
                    char up[96]; tb_upper(out, up, sizeof up); snprintf(out, sz, "%s", up);
                };
                float y = 190;
                text_mid(dl, df, 52.0f * s, ox + 90 * s, oy + (y + 20) * s, accent, k_title[g_tw_mode]);
                who(0, b, sizeof b);
                snprintf(a, sizeof a, "FIGHTER   %s", b);
                text_mid(dl, df, 30.0f * s, ox + 90 * s, oy + (y + 84) * s, IM_COL32(244, 236, 224, 255), a);
                float yy = y + 128;
                if (tag) {
                    who(1, c, sizeof c);
                    snprintf(a, sizeof a, "PARTNER   %s  (%s)", c, g_tw_partner_cpu ? "CPU" : "PLAYER 2");
                    text_mid(dl, df, 30.0f * s, ox + 90 * s, oy + yy * s, IM_COL32(244, 236, 224, 255), a);
                    yy += 44;
                }
                int mods = g_tw_mods;
                snprintf(a, sizeof a, "MODIFIERS   %s%s%s%s", (mods & TOWER_MOD_NOHEAL) ? "NO HEALING   " : "", (mods & TOWER_MOD_ONEVENUE) ? "ONE VENUE   " : "",
                         (mods & TOWER_MOD_NOBLAZIN) ? "NO BLAZINS" : "", mods ? "" : "NONE");
                text_mid(dl, df, 30.0f * s, ox + 90 * s, oy + yy * s, mods ? IM_COL32(255, 90, 160, 255) : IM_COL32(170, 162, 150, 255), a);
                yy += 44;
                if (mods & TOWER_MOD_ONEVENUE) {
                    if (g_tb_venue < 0) snprintf(b, sizeof b, "RANDOM"); else snprintf(b, sizeof b, "%s", towers_venue_name(g_tb_venue));
                    char up[96]; tb_upper(b, up, sizeof up);
                    snprintf(a, sizeof a, "VENUE   %s", up);
                    text_mid(dl, df, 30.0f * s, ox + 90 * s, oy + yy * s, IM_COL32(244, 236, 224, 255), a);
                }
                ImVec2 b0 = P(90, 520), b1 = P(520, 596);
                const char *label = few ? "NEEDS FOUR FIGHTERS" : "START THE CLIMB";
                dl->AddRectFilled(b0, b1, few ? IM_COL32(60, 60, 60, 220) : tb_rgba(k_col[g_tw_mode][0], k_col[g_tw_mode][1], k_col[g_tw_mode][2], 0.35f), 38 * s);
                dl->AddRect(b0, b1, few ? IM_COL32(120, 120, 120, 255) : accent, 38 * s, 0, 3.0f * s);
                ImVec2 ts = text_size(df, 34.0f * s, label);
                text_mid(dl, df, 34.0f * s, (b0.x + b1.x - ts.x) * 0.5f, (b0.y + b1.y) * 0.5f, IM_COL32_WHITE, label);
            }
        }
    }

    // ---- the legend, an error
    {
        float cy = oy + 674 * s, gh = 24.0f * s, fs = 20.0f * s, x = ox + 48 * s;
        struct Item { int g; const char *what; };      // g: a Glyph, or -1 for words alone
        Item cards[4] = { { G_CROSS, have ? "CONTINUE" : "SET UP" }, { G_TRIANGLE, have ? "NEW CLIMB" : "" }, { G_SQUARE, "MODIFIERS" }, { G_CIRCLE, "BACK" } };
        Item setup[5] = { { G_CROSS, tab == TBT_START ? "START" : tab == TBT_MODS ? "SWITCH" : "PICK" }, { G_TRIANGLE, "START NOW" },
                          { G_L1, "TABS" }, { -1, tab == TBT_FIGHTER || tab == TBT_PARTNER ? "L2 R2  FILTER" : "" }, { G_CIRCLE, "BACK" } };
        const Item *it = g_tb_view == TB_VIEW_TOWERS ? cards : setup;
        int cnt = g_tb_view == TB_VIEW_TOWERS ? 4 : 5;
        for (int i = 0; i < cnt; i++) {
            if (!it[i].what[0]) continue;
            if (it[i].g < 0) { text_mid(dl, df, fs, x, cy, IM_COL32(214, 206, 192, 255), it[i].what); x += text_size(df, fs, it[i].what).x + 30 * s; continue; }
            x += draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, (Glyph)it[i].g) + 8 * s;
            text_mid(dl, df, fs, x, cy, IM_COL32(214, 206, 192, 255), it[i].what);
            x += text_size(df, fs, it[i].what).x + 30 * s;
        }
        const char *why = towers_start_error();
        if (few) snprintf(a, sizeof a, "FREE FOR ALL NEEDS AT LEAST FOUR FIGHTERS");
        else if (why && *why) snprintf(a, sizeof a, "%.100s", why);
        else a[0] = 0;
        if (a[0]) text_mid(dl, df, 20.0f * s, ox + 1232 * s - text_size(df, 20.0f * s, a).x, cy, IM_COL32(255, 186, 64, 255), a);
    }

    if (start_now && !few) { tb_start(g_tw_mode, false); }
    if (g_leave_menu) { g_leave_menu = false; leave = true; }
    if (leave) { g_tb_was_open = false; }
    (void)bf; (void)c;
    return leave;
}

// True while the big page should be on screen: the Towers screen is up and no climb is under way (a run just over too).
static bool towers_hub_wanted()
{
    TowersView v;
    if (!ps5ui::towers_screen_open()) { g_tb_was_open = false; return false; }
    towers_view(&v);
    return v.state == TOWERS_IDLE || v.state == TOWERS_LOST || v.state == TOWERS_CLEARED;
}

// ---- the card between floors --------------------------------------------------------------------------------------
// From the moment a floor is asked for until its fight's first step: the same picture and rain, the floor, who you face
// (their pictures), the modifiers that are on, and after a win a lift carrying you up from the floor you beat. It takes no
// input (the game's pad stays the game's) and gives itself up after 25 seconds whatever happens.

static long long g_tc_on = -1, g_tc_off = -1;
static int g_tc_last_floor = 0, g_tc_from = 0;

static bool towers_card_tick()
{
    long long now = ui_now_ms();
    int cf = 0, ahead = 0, kind = towers_card_state(&cf, &ahead);
    bool w = kind >= 0 && !ps5ui::towers_screen_open();
    if (towers_state() == TOWERS_IDLE) g_tc_last_floor = 0;
    if (w) {
        if (g_tc_on < 0) {
            g_tc_on = now;
            g_tc_from = ahead ? cf - 1 : (g_tc_last_floor > 0 && cf == g_tc_last_floor + 1 ? g_tc_last_floor : 0);
        }
        g_tc_off = -1;
        return now - g_tc_on < 40000;
    }
    if (g_tc_on >= 0) {
        if (g_tc_off < 0) g_tc_off = now;
        if (now - g_tc_off < 450 && now - g_tc_on < 40000) return true;
        g_tc_on = g_tc_off = -1;
    }
    return false;
}

// One fighter's plate: the picture (or the initial) over the name.
static void tc_plate(ImDrawList *dl, float x, float y, float w, float h, float s, ImU32 edge, int fighter, const char *name, float alpha)
{
    ImFont *df = ps5ui::display_font();
    ImVec2 p0(x, y), p1(x + w, y + h);
    tb_glass(dl, p0, p1, 12 * s, 0.7f * alpha, (edge & 0x00FFFFFF) | ((unsigned)(alpha * 255.0f) << 24));
    float m = 10 * s, side = w - 2 * m, ph = h - 62 * s;
    ImU32 tint = IM_COL32(255, 255, 255, (int)(alpha * 255.0f));
    tb_face_or_initial(dl, fighter, name, p0.x + m, p0.y + m, side, ph, edge, tint);
    char up[64];
    tb_upper(name, up, sizeof up);
    float fs = 30.0f * s;
    ImVec2 ts = ps5ui::text_size(df, fs, up);
    if (ts.x > w - 2 * m) { fs *= (w - 2 * m) / ts.x; ts = ps5ui::text_size(df, fs, up); }
    ps5ui::text_mid(dl, df, fs, p0.x + (w - ts.x) * 0.5f, p1.y - 28 * s, IM_COL32(244, 236, 224, (int)(alpha * 255.0f)), up);
}

static void towers_card_draw(ImVec2 d)
{
    using namespace ps5ui;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    ImDrawList *fg = ImGui::GetForegroundDrawList();
    ImFont *df = display_font();
    long long now = ui_now_ms();
    float alpha = 1.0f;
    if (g_tc_off >= 0) alpha = 1.0f - (float)(now - g_tc_off) / 450.0f;
    else if (g_tc_on >= 0) alpha = fminf(1.0f, (float)(now - g_tc_on) / 350.0f);
    if (alpha < 0.0f) alpha = 0.0f;
    float s = fminf(d.x / 1280.0f, d.y / 720.0f), ox = (d.x - 1280.0f * s) * 0.5f, oy = (d.y - 720.0f * s) * 0.5f;
    char a[128], nm[2][3][64];
    TowersView v;
    towers_view(&v);
    static int s_foes[3], s_nf, s_cf, s_kind;
    static TowerFloorRules s_rules;
    static bool s_ffa;
    int cf = v.floor, ahead = 0, kind = towers_card_state(&cf, &ahead);
    int foes[3] = { -1, -1, -1 }, nf = 0;
    TowerFloorRules rules;
    bool ffa;
    if (kind >= 0) {                                // live: what the run says now, kept for the fade out
        nf = kind == 0 ? towers_card_foes(foes, 3) : 0;
        towers_card_rules(&rules);
        ffa = towers_run_is_ffa() != 0;
        memcpy(s_foes, foes, sizeof foes); s_nf = nf; s_cf = cf; s_kind = kind; s_rules = rules; s_ffa = ffa;
    } else {                                        // fading out: the last card as it was
        memcpy(foes, s_foes, sizeof foes); nf = s_nf; cf = s_cf; kind = s_kind; rules = s_rules; ffa = s_ffa;
    }
    if (kind == 0 && nf < 1) return;
    if (kind == 0 && g_tc_off < 0) g_tc_last_floor = cf;
    if (kind != 0) {
        // the results are coming (a lost run, the top beaten): the page's picture and rain, and the word
        tb_backdrop(dl, d);
        const char *t = kind == 2 ? "TOWER CLEARED" : "RUN OVER";
        float fs = 110.0f * s;
        text_mid(dl, df, fs, ox + 640 * s - text_size(df, fs, t).x * 0.5f, oy + 330 * s, kind == 2 ? IM_COL32(255, 210, 74, 255) : IM_COL32(255, 80, 80, 255), t);
        text_mid(dl, df, 26.0f * s, ox + 640 * s - text_size(df, 26.0f * s, "YOUR RESULTS ARE COMING UP").x * 0.5f, oy + 410 * s,
                 IM_COL32(190, 184, 172, 255), "YOUR RESULTS ARE COMING UP");
        if (alpha < 1.0f) fg->AddRectFilled(ImVec2(0, 0), d, IM_COL32(0, 0, 0, (int)((1.0f - alpha) * 255.0f)));
        return;
    }

    // the lift: after a win, the floor number rolls up and the climbers rise into place
    float since = g_tc_on >= 0 ? (float)(now - g_tc_on) / 1000.0f : 9.0f, p = g_tc_from > 0 ? fminf(1.0f, since / 2.2f) : 1.0f;
    float e = 1.0f - (1.0f - p) * (1.0f - p) * (1.0f - p);

    tb_backdrop(dl, d);
    if (g_tc_from > 0) {
        // the shaft: markers sliding down both sides while the lift climbs, slowing as it arrives
        float scroll = 900.0f * e + since * 24.0f;
        for (int side = 0; side < 2; side++) {
            float x = side ? 1226.0f : 54.0f;
            dl->AddRectFilled(ImVec2(ox + (x - 3) * s, oy), ImVec2(ox + (x + 3) * s, oy + 720 * s), IM_COL32(255, 255, 255, 26));
            for (int k = 0; k < 20; k++) {
                float y = fmodf((float)k * 40.0f + scroll, 800.0f) - 40.0f;
                bool big = k % 5 == 0;
                dl->AddRectFilled(ImVec2(ox + (x - (big ? 14 : 8)) * s, oy + y * s), ImVec2(ox + (x + (big ? 14 : 8)) * s, oy + (y + 4) * s),
                                  IM_COL32(255, 210, 74, (int)((big ? 150 : 70) * (1.0f - e * 0.5f))));
            }
        }
    }

    // header
    const char *mode = ffa ? "FREE FOR ALL" : v.team ? "TAG TEAM" : "SINGLE MAN";
    text_mid(dl, df, 22.0f * s, ox + 640 * s - text_size(df, 22.0f * s, mode).x * 0.5f, oy + 46 * s, IM_COL32(255, 150, 40, 255), mode);
    snprintf(a, sizeof a, "FLOOR %d", cf);
    float fw = text_size(df, 96.0f * s, a).x;
    dl->PushClipRect(ImVec2(ox, oy + 40 * s), ImVec2(ox + 1280 * s, oy + 150 * s), true);
    if (g_tc_from > 0 && p < 1.0f) {
        char old[32];
        snprintf(old, sizeof old, "FLOOR %d", g_tc_from);
        float ow = text_size(df, 96.0f * s, old).x;
        text_mid(dl, df, 96.0f * s, ox + 640 * s - ow * 0.5f, oy + (112.0f - 110.0f * e) * s, IM_COL32(244, 236, 224, (int)(255 * (1.0f - e))), old);
        text_mid(dl, df, 96.0f * s, ox + 640 * s - fw * 0.5f, oy + (112.0f + 110.0f * (1.0f - e)) * s, IM_COL32(244, 236, 224, (int)(255 * e)), a);
    } else {
        text_mid(dl, df, 96.0f * s, ox + 640 * s - fw * 0.5f, oy + 112 * s, IM_COL32(244, 236, 224, 255), a);
    }
    dl->PopClipRect();
    snprintf(a, sizeof a, "OF %d", v.floors);
    text_mid(dl, df, 24.0f * s, ox + 640 * s + fw * 0.5f + 14 * s, oy + 132 * s, IM_COL32(190, 184, 172, 255), a);
    if (g_tc_from > 0 && p < 1.0f)
        text_mid(dl, df, 22.0f * s, ox + 640 * s - text_size(df, 22.0f * s, "GOING UP").x * 0.5f, oy + 168 * s, IM_COL32(255, 210, 74, (int)(255 * (1.0f - e * 0.5f))), "GOING UP");
    else if (rules.boss) {
        const char *t = "BOSS FLOOR";
        float tw = text_size(df, 26.0f * s, t).x, bx = ox + 640 * s - tw * 0.5f - 18 * s, by = oy + 168 * s;
        dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + tw + 36 * s, by + 38 * s), IM_COL32(138, 106, 10, 235), 19 * s);
        dl->AddRect(ImVec2(bx, by), ImVec2(bx + tw + 36 * s, by + 38 * s), IM_COL32(255, 210, 74, 255), 19 * s, 0, 2.0f * s);
        text_mid(dl, df, 26.0f * s, bx + 18 * s, by + 19 * s, IM_COL32(255, 232, 140, 255), t);
    }
    if (g_tc_from > 0 && p < 1.0f && rules.boss) {
        const char *t = "BOSS FLOOR";
        text_mid(dl, df, 22.0f * s, ox + 640 * s - text_size(df, 22.0f * s, t).x * 0.5f, oy + 200 * s, IM_COL32(255, 232, 140, (int)(255 * e)), t);
    }

    // you (left) against them (right): you rise from below with the lift, they step in after
    int nl = v.team ? 2 : 1;
    int ids_l[2] = { v.fighter, v.fighter2 };
    float pw = (nl + nf >= 4) ? 190.0f : (nl + nf == 3 ? 226.0f : 270.0f), ph = 300.0f, gap = 18.0f, mid = 130.0f;
    float lw = nl * pw + (nl - 1) * gap, rw = nf * pw + (nf - 1) * gap;
    float x0 = 640.0f - (lw + mid + rw) * 0.5f, y0 = 230.0f;
    float rise = (1.0f - e) * 260.0f, foe_a = g_tc_from > 0 ? fmaxf(0.0f, (p - 0.55f) / 0.45f) : 1.0f;
    for (int i = 0; i < nl; i++) {
        tw_fighter(ids_l[i], nm[0][i], sizeof nm[0][i]);
        tc_plate(dl, ox + (x0 + i * (pw + gap)) * s, oy + (y0 + rise) * s, pw * s, ph * s, s, IM_COL32(80, 190, 255, 255), ids_l[i], nm[0][i], 1.0f);
    }
    text_mid(dl, df, 78.0f * s, ox + (x0 + lw + mid * 0.5f) * s - text_size(df, 78.0f * s, "VS").x * 0.5f, oy + (y0 + ph * 0.5f) * s,
             IM_COL32(255, 150, 40, (int)(255 * foe_a)), "VS");
    for (int i = 0; i < nf; i++) {
        tw_fighter(foes[i], nm[1][i], sizeof nm[1][i]);
        tc_plate(dl, ox + (x0 + lw + mid + i * (pw + gap)) * s, oy + y0 * s, pw * s, ph * s, s, IM_COL32(255, 70, 70, 255), foes[i], nm[1][i], foe_a);
    }

    // how hard, and the modifiers that are on
    {
        static const char *const lvl[3] = { "EASY", "NORMAL", "HARD" };
        int li = rules.cpu_level < 0 ? 0 : rules.cpu_level > 2 ? 2 : rules.cpu_level;
        char chips[4][40];
        int nc = 0;
        snprintf(chips[nc++], sizeof chips[0], "CPU  %s", lvl[li]);
        if (rules.cpu_damage > 1.01f) snprintf(chips[nc++], sizeof chips[0], "DAMAGE +%d%%", (int)((rules.cpu_damage - 1.0f) * 100.0f + 0.5f));
        if (rules.cpu_health > 1.01f) snprintf(chips[nc++], sizeof chips[0], "HEALTH +%d%%", (int)((rules.cpu_health - 1.0f) * 100.0f + 0.5f));
        float cw = 0;
        for (int i = 0; i < nc; i++) cw += text_size(df, 22.0f * s, chips[i]).x + 40 * s + 10 * s;
        float x = ox + 640 * s - cw * 0.5f, y = oy + 546 * s;
        for (int i = 0; i < nc; i++) {
            float tw = text_size(df, 22.0f * s, chips[i]).x;
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + tw + 30 * s, y + 32 * s), IM_COL32(0, 0, 0, 130), 16 * s);
            dl->AddRect(ImVec2(x, y), ImVec2(x + tw + 30 * s, y + 32 * s), IM_COL32(190, 184, 172, 200), 16 * s, 0, 1.5f * s);
            text_mid(dl, df, 22.0f * s, x + 15 * s, y + 16 * s, IM_COL32(236, 228, 214, 255), chips[i]);
            x += tw + 40 * s;
        }
        int mods = towers_run_mods();
        if (mods) {
            static const char *const nmn[3] = { "NO HEALING", "ONE VENUE", "NO BLAZINS" };
            float my = oy + 596 * s;
            tb_glass(dl, ImVec2(ox + 200 * s, my), ImVec2(ox + 1080 * s, my + 74 * s), 12 * s, 0.7f, IM_COL32(255, 60, 150, 220));
            text_mid(dl, df, 20.0f * s, ox + 224 * s, my + 22 * s, IM_COL32(255, 90, 160, 255), "MODIFIERS ON");
            float cx = ox + 224 * s;
            for (int i = 0; i < 3; i++) {
                if (!((mods >> i) & 1)) continue;
                float tw = text_size(df, 22.0f * s, nmn[i]).x;
                dl->AddRectFilled(ImVec2(cx, my + 36 * s), ImVec2(cx + tw + 28 * s, my + 66 * s), IM_COL32(255, 60, 142, 80), 15 * s);
                dl->AddRect(ImVec2(cx, my + 36 * s), ImVec2(cx + tw + 28 * s, my + 66 * s), IM_COL32(255, 60, 142, 255), 15 * s, 0, 1.6f * s);
                text_mid(dl, df, 22.0f * s, cx + 14 * s, my + 51 * s, IM_COL32(255, 255, 255, 255), nmn[i]);
                cx += tw + 40 * s;
            }
        }
    }

    if (alpha < 1.0f) fg->AddRectFilled(ImVec2(0, 0), d, IM_COL32(0, 0, 0, (int)((1.0f - alpha) * 255.0f)));
}
