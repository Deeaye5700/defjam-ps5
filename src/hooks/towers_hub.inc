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
    if (tb_picture() && g_tb_w > 0 && g_tb_h > 0 && (float)g_tb_h > (float)g_tb_w * 1.2f) {
        // [update 41] a tall picture: the screen climbs it slowly, bottom to top and back; its neon signs flicker, its drones bob
        float cover = (W / (float)g_tb_w) * (1.04f + 0.02f * (0.5f - 0.5f * cosf(t * 6.2832f / 37.0f)));
        float pw = (float)g_tb_w * cover, ph = (float)g_tb_h * cover;
        float room = fmaxf(0.0f, ph - H), climb = 0.5f - 0.5f * cosf(t * 6.2832f / 110.0f);
        float x0 = (W - pw) * 0.5f, y0 = -room * (1.0f - climb);
        ImVec2 uv0(-x0 / pw, -y0 / ph), uv1((W - x0) / pw, (H - y0) / ph);
        dl->AddImage(g_tb_tex.GetTexRef(), ImVec2(0, 0), d, uv0, uv1, IM_COL32_WHITE);
        dl->AddRectFilled(ImVec2(0, 0), d, IM_COL32(0, 0, 0, 96));
        struct Sign { float fx, fy; int r, g, b; float rad; };
        static const Sign signs[] = {
            { 0.586f, 0.076f, 60, 220, 255, 95 }, { 0.592f, 0.149f, 255, 60, 200, 95 }, { 0.540f, 0.465f, 80, 210, 255, 150 },
            { 0.224f, 0.570f, 255, 60, 200, 80 }, { 0.797f, 0.661f, 60, 220, 255, 80 }, { 0.645f, 0.762f, 255, 60, 200, 85 },
        };
        for (int i = 0; i < (int)(sizeof signs / sizeof signs[0]); i++) {
            const Sign &g = signs[i];
            float cy = y0 + g.fy * ph, cx = x0 + g.fx * pw;
            if (cy < -300.0f || cy > H + 300.0f) continue;
            float fl = 0.78f + 0.22f * sinf(t * (2.0f + tb_hash((unsigned)i, 9) * 3.0f) + (float)i * 1.7f);
            if (fmodf(t * 0.37f + (float)i * 0.21f, 1.0f) < 0.035f) fl = 0.25f;           // a sign stutters now and then
            for (int k = 6; k >= 1; k--)
                dl->AddCircleFilled(ImVec2(cx, cy), g.rad * cover * (float)k / 6.0f * 1.4f, tb_rgba(g.r, g.g, g.b, 0.045f * fl), 28);
        }
        static const float drones[2][2] = { { 0.104f, 0.145f }, { 0.833f, 0.109f } };
        for (int i = 0; i < 2; i++) {
            float cx = x0 + drones[i][0] * pw + sinf(t * 0.7f + (float)i * 2.0f) * 12.0f * cover;
            float cy = y0 + drones[i][1] * ph + sinf(t * 1.3f + (float)i) * 7.0f * cover;
            if (cy < -100.0f || cy > H + 100.0f) continue;
            bool on = fmodf(t * 1.6f + (float)i * 0.5f, 1.0f) < 0.5f;
            for (int k = -1; k <= 1; k += 2)
                dl->AddCircleFilled(ImVec2(cx + (float)k * 34.0f * cover, cy), 4.0f * cover, on ? IM_COL32(120, 235, 255, 255) : IM_COL32(40, 110, 140, 200), 12);
            dl->AddCircleFilled(ImVec2(cx, cy + 6.0f * cover), 16.0f * cover, tb_rgba(90, 220, 255, on ? 0.16f : 0.06f), 20);
        }
    } else if (tb_picture() && g_tb_w > 0 && g_tb_h > 0) {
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
static double g_tb_view_at = 0.0;        /* [update 47] when the page last changed view (cards / set-up) */
static int g_tb_view_prev = -1;
static double g_tb_del_at = -1.0;      /* [update 39] START asked once: press it again within 3 s to delete the saved climb */
static double g_tb_clear_at = -1.0;    /* [update 40] when the TOWER CLEARED screen came up (the number counts up from then) */
static bool g_tb_prev = false;        /* [update 38] the test: look at the TOWER CLEARED screen without a climb */

static bool tb_pressed(ImGuiKey pad, ImGuiKey key, bool repeat)
{
    return ImGui::IsKeyPressed(pad, repeat) || ImGui::IsKeyPressed(key, repeat);
}

// The saved run of a mode, with the plain screen's rules (a plain Uptown run is not Free For All).
#define TB_MODES 4          /* [update 46] Single Man, Tag Team, Free For All, The Weekly (mode 3) */
static uint32_t towers_weekly_seed_wk(void) { return towers_weekly_seed_now(); }
static bool tb_saved(int mode, TowerRun *out)
{
    using namespace ps5ui;
    int tower = tw_tower(mode);
    bool have = towers_saved(tower, out) != 0;
    if (have && mode == 3) {            // a Weekly run of another week is over
        char wk[12];
        towers_weekly_week_now(wk, (int)sizeof wk);
        if (strcmp(out->week, wk)) { towers_forget(tower); have = false; }
    }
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
    else if (mode == 3) ok = towers_start(3, f1, 0);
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
    static const int tc[4][3] = { { 255, 190, 40 }, { 40, 160, 255 }, { 214, 60, 255 }, { 40, 220, 150 } };
    const int *c = tc[mode < 0 || mode > 3 ? 0 : mode];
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
    // [update 43] pixel tower: stacked steel blocks with balconies, lit windows with little fighters, neon signs, a shop at the foot
    for (int i = 0; i < N; i++) {
        float y = ybase - (i + 1) * pitch + (pitch - sh);
        float w = hw(y + sh * 0.5f);
        bool boss = i == N - 1 || i == 6, on = i < lit, ledge = (i % 2) == 0, sign = i == 8 || i == 3;
        int bc[3] = { boss ? 255 : c[0], boss ? 214 : c[1], boss ? 70 : c[2] };
        ImVec2 a = Q(-w, y), b = Q(w, y + sh);
        float rr = 1.6f * s;
        // the steel block, with its seams
        ImU32 stl_hi = tb_rgba(62, 68, 98, 0.94f * fade), stl_lo = tb_rgba(26, 30, 48, 0.94f * fade);
        dl->AddRectFilledMultiColor(a, b, stl_hi, stl_hi, stl_lo, stl_lo);
        for (int k = 1; k < 5; k++) { float sx = -w + 2.0f * w * (float)k / 5.0f; dl->AddLine(Q(sx, y), Q(sx, y + sh), tb_rgba(10, 12, 24, 0.30f * fade), 0.8f * s); }
        float wx0 = -w + 5.0f, wx1 = w - 5.0f, wy0 = y + 2.0f, wy1 = y + sh - 2.4f;
        if (on) {
            for (int g = 4; g >= 1; g--)
                dl->AddRect(ImVec2(a.x - g * 2.0f * s, a.y - g * 2.0f * s), ImVec2(b.x + g * 2.0f * s, b.y + g * 2.0f * s),
                            tb_rgba(bc[0], bc[1], bc[2], (0.07f + 0.03f * pulse * (sel ? 1 : 0)) * (5 - g) * bloom * fade), rr + g * 2.0f * s, 0, 2.4f * s);
        }
        if (sign) {
            // a neon sign instead of a window: CLIMB (cool) / FIGHT (hot)
            bool cool = i == 8;
            int sr = cool ? 70 : 255, sg = cool ? 215 : 70, sb = cool ? 255 : 205;
            float fl = 0.80f + 0.20f * sinf(t * 2.6f + (float)i);
            if (fmodf(t * 0.31f + (float)i * 0.27f, 1.0f) < 0.04f) fl = 0.3f;
            ImVec2 q0 = Q(wx0, wy0), q1 = Q(wx1, wy1);
            dl->AddRectFilled(q0, q1, tb_rgba(8, 8, 22, 0.92f * fade), rr);
            dl->AddRect(q0, q1, tb_rgba(sr, sg, sb, 0.85f * fl * fade), rr, 0, 1.4f * s);
            const char *word = cool ? "CLIMB" : "FIGHT";
            float fs = 8.6f * s;
            ImVec2 ts = text_size(df, fs, word);
            float tx = (q0.x + q1.x - ts.x) * 0.5f, ty = (q0.y + q1.y) * 0.5f;
            text_mid(dl, df, fs, tx - 0.8f * s, ty, tb_rgba(sr, sg, sb, 0.45f * fl * fade), word);
            text_mid(dl, df, fs, tx, ty, tb_rgba(sr + (255 - sr) / 2, sg + (255 - sg) / 2, sb + (255 - sb) / 2, fl * fade), word);
        } else if (i == 0) {
            // the shop at the foot: a striped awning over a warm doorway
            ImVec2 q0 = Q(wx0, wy0 + 2.4f), q1 = Q(wx1, wy1);
            dl->AddRectFilledMultiColor(q0, q1, tb_rgba(255, 214, 140, 0.95f * fade), tb_rgba(255, 214, 140, 0.95f * fade), tb_rgba(255, 150, 70, 0.95f * fade), tb_rgba(255, 150, 70, 0.95f * fade));
            const int ns = 6;
            for (int k = 0; k < ns; k++) {
                float sx0 = wx0 + (wx1 - wx0) * (float)k / ns, sx1 = wx0 + (wx1 - wx0) * (float)(k + 1) / ns;
                dl->AddRectFilled(Q(sx0, wy0), Q(sx1, wy0 + 2.8f), (k % 2) ? tb_rgba(40, 200, 190, fade) : tb_rgba(255, 70, 190, fade));
            }
            dl->AddRectFilled(Q(-3.0f, wy0 + 4.0f), Q(3.0f, wy1), tb_rgba(60, 28, 20, 0.85f * fade));
        } else if (on) {
            // a lit window with little fighters mixing it up
            ImVec2 q0 = Q(wx0, wy0), q1 = Q(wx1, wy1);
            float fl = sel ? 0.86f + 0.14f * sinf(t * 1.8f + (float)i * 1.7f) : 0.9f;
            ImU32 hi = boss ? tb_rgba(255, 238, 160, fl * fade) : tb_rgba(255, 214, 140, fl * fade);
            ImU32 lo = boss ? tb_rgba(255, 190, 60, fl * fade) : tb_rgba(255, 150, 80, fl * fade);
            dl->AddRectFilledMultiColor(q0, q1, hi, hi, lo, lo);
            int nf = 2 + (i % 2);
            for (int f = 0; f < nf; f++) {
                float fx = wx0 + (wx1 - wx0) * ((float)f + 0.5f) / (float)nf + sinf(t * 3.0f + (float)i * 1.3f + (float)f * 2.1f) * (sel ? 1.6f : 0.5f);
                float dir = (f % 2) ? 1.0f : -1.0f, sw = sinf(t * 5.0f + (float)(i * 3 + f));
                ImU32 sil = tb_rgba(30, 20, 34, 0.92f * fade);
                dl->AddRectFilled(Q(fx - 1.3f, wy1 - 4.4f), Q(fx + 1.3f, wy1), sil);
                dl->AddCircleFilled(Q(fx, wy1 - 5.6f), 1.3f * s, sil, 8);
                dl->AddLine(Q(fx, wy1 - 3.6f), Q(fx + dir * (2.4f + 0.8f * (sel ? sw : 0.0f)), wy1 - 4.6f - (sel ? 0.8f * sw : 0.0f)), sil, 1.0f * s);
            }
            dl->AddLine(Q(0, wy0), Q(0, wy1), tb_rgba(40, 24, 30, 0.55f * fade), 0.8f * s);
        } else {
            ImVec2 q0 = Q(wx0, wy0), q1 = Q(wx1, wy1);
            dl->AddRectFilled(q0, q1, boss ? tb_rgba(150, 110, 10, 0.60f * fade) : tb_rgba(60, 84, 150, 0.34f * fade));
            dl->AddLine(Q(wx0 + 2.0f, wy1 - 1.0f), Q(wx0 + 8.0f, wy0 + 1.0f), tb_rgba(150, 190, 255, 0.28f * fade), 1.0f * s);
            dl->AddLine(Q(0, wy0), Q(0, wy1), tb_rgba(10, 12, 24, 0.55f * fade), 0.8f * s);
        }
        // the neon frame, as before
        dl->AddRect(a, b, tb_rgba(bc[0], bc[1], bc[2], on ? fade : 0.55f * fade), rr, 0, on ? 2.0f * s : 1.5f * s);
        if (on) dl->AddRect(a, b, tb_rgba(255, 255, 255, 0.30f * fade), rr, 0, 0.8f * s);
        // a balcony under the floor: a slab with a lit edge and a railing
        if (ledge) {
            dl->AddRectFilled(Q(-w - 5.0f, y + sh - 1.6f), Q(w + 5.0f, y + sh + 0.9f), tb_rgba(18, 20, 34, 0.96f * fade));
            dl->AddLine(Q(-w - 5.0f, y + sh - 1.6f), Q(w + 5.0f, y + sh - 1.6f), tb_rgba(bc[0], bc[1], bc[2], (on ? 0.8f : 0.4f) * fade), 1.0f * s);
            for (int k = 0; k < 6; k++) { float rx = -w - 4.0f + (2.0f * w + 8.0f) * (float)k / 5.0f; dl->AddLine(Q(rx, y + sh - 3.6f), Q(rx, y + sh - 1.6f), tb_rgba(150, 160, 200, 0.45f * fade), 0.7f * s); }
        }
    }
    // a mast on top (the Single Man tower has its crown instead), its light blinking
    if (mode != 0) {
        float mt = top - 15.0f;
        dl->AddLine(Q(0, top), Q(0, mt), tb_rgba(150, 160, 200, 0.85f * fade), 1.4f * s);
        dl->AddLine(Q(-4, top - 7.0f), Q(4, top - 7.0f), tb_rgba(150, 160, 200, 0.7f * fade), 1.0f * s);
        bool blink = fmodf(t * 1.1f, 1.0f) < 0.5f;
        dl->AddCircleFilled(Q(0, mt), 2.0f * s, blink ? tb_rgba(255, 70, 70, fade) : tb_rgba(120, 30, 30, fade), 10);
        if (blink) dl->AddCircleFilled(Q(0, mt), 5.0f * s, tb_rgba(255, 60, 60, 0.22f * fade), 14);
    }
    // a pair of drones circling the tower
    for (int dn = 0; dn < 2; dn++) {
        float ang = t * (0.55f + 0.1f * dn) + dn * 3.1416f, dx = (hw(top) + 24.0f) * sinf(ang), dy = top + 22.0f + 38.0f * dn + 5.0f * sinf(t * 1.7f + dn);
        if (cosf(ang) < 0.0f) continue;                      // behind the tower
        ImVec2 q = Q(dx, dy);
        dl->AddLine(ImVec2(q.x - 4.0f * s, q.y - 2.0f * s), ImVec2(q.x + 4.0f * s, q.y - 2.0f * s), tb_rgba(190, 200, 230, 0.9f * fade), 1.0f * s);
        dl->AddCircleFilled(q, 1.9f * s, tb_rgba(20, 24, 40, 0.95f * fade), 8);
        bool on2 = fmodf(t * 2.0f + dn * 0.5f, 1.0f) < 0.5f;
        dl->AddCircleFilled(q, 1.0f * s, on2 ? tb_rgba(120, 235, 255, fade) : tb_rgba(40, 110, 140, 0.8f * fade), 6);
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
            const char *word = mode == 1 ? "TT" : mode == 3 ? "WK" : "FFA";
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
    static const char *const k_title[TB_MODES] = { "SINGLE MAN", "TAG TEAM", "FREE FOR ALL", "THE WEEKLY" };
    static const char *const k_blurb[TB_MODES] = {
        "One fighter. Up to 100 floors. Every win takes you higher.",
        "You and a partner, CPU or Player 2. Bosses wait on floors 10, 20 and 30.",
        "Four-way brawls. Twenty floors, three new rivals each time.",
        "New every week. 35 floors, random fighters, a hard CPU from floor one.",
    };
    static const int k_col[TB_MODES][3] = { { 255, 150, 40 }, { 80, 190, 255 }, { 255, 60, 170 }, { 60, 230, 160 } };
    static const int k_floors[TB_MODES] = { 100, 36, 20, 35 };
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
    if (g_tb_prev) {
        v.state = TOWERS_CLEARED; v.floors = 40; v.floor = 41; v.new_best = 1; v.best = 40; v.climb_ms = 1847000u; v.seed = 0x1D5EEDu;
        v.team = g_tw_mode == TW_TAG; v.fighter2 = 1; v.last_opponent = -1;
        if (v.fighter < 0) v.fighter = 0;
    }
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
    if (g_tw_mode != 3) tabs[nt++] = TBT_MODS;     // [update 46] the Weekly has its own twist, not the modifiers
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
    if (live && over && g_tb_prev) {
        if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false) || tb_pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape, false)) g_tb_prev = false;
    } else if (live && over) {
        if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false)) { towers_done(); g_tb_view = TB_VIEW_TOWERS; }
        else if (tb_pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape, false)) { towers_done(); leave = true; }
    } else if (live && g_tb_view == TB_VIEW_TOWERS) {
        if (tb_pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, true)) g_tw_mode = (g_tw_mode + TB_MODES - 1) % TB_MODES;
        if (tb_pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow, true)) g_tw_mode = (g_tw_mode + 1) % TB_MODES;
        if (tb_pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, false) && !few) {
            if (have) tb_start(g_tw_mode, true); else { g_tb_view = TB_VIEW_SETUP; g_tb_tab = 0; g_tb_filter = 0; }
        }
        if (have && !few && tb_pressed(ImGuiKey_GamepadFaceUp, ImGuiKey_N, false)) { g_tb_view = TB_VIEW_SETUP; g_tb_tab = 0; g_tb_filter = 0; }
        if (tb_pressed(ImGuiKey_GamepadFaceLeft, ImGuiKey_M, false) && !few && g_tw_mode != 3) {
            g_tb_view = TB_VIEW_SETUP; g_tb_filter = 0;
            g_tb_tab = tag ? 2 : 1;                         // the MODIFIERS tab
        }
        {   // [update 39] the test: tap L1, R1, L1, R1 (or P on a keyboard) to look at the TOWER CLEARED screen
            static int s_seq = 0; static double s_seq_t = 0.0;
            bool l1 = ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false), r1 = ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false);
            if (s_seq && now - s_seq_t > 2.5) s_seq = 0;
            if (l1 != r1) {
                if ((s_seq % 2 == 0) == l1) { s_seq++; s_seq_t = now; }
                else { s_seq = l1 ? 1 : 0; s_seq_t = now; }
            }
            if (s_seq >= 4) s_seq = 0;      // [update 45] the preview shortcut is gone
        }
        if (g_tb_del_at > 0.0 && (now - g_tb_del_at > 3.0 || !have)) g_tb_del_at = -1.0;
        if (have && tb_pressed(ImGuiKey_GamepadStart, ImGuiKey_Delete, false)) {
            if (g_tb_del_at > 0.0) { towers_forget(tw_tower(g_tw_mode)); g_tb_del_at = -1.0; }
            else g_tb_del_at = now;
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

    if (g_tb_view != g_tb_view_prev) { g_tb_view_prev = g_tb_view; g_tb_view_at = now; }
    // ---- the picture, the rain
    tb_backdrop(dl, d);

    // ---- the results of a run
    if (!over) g_tb_clear_at = -1.0;
    if (over) {
        if (g_tb_clear_at < 0.0) g_tb_clear_at = now;
        const TowerRun *run = g_tb_prev ? nullptr : towers_run();
        bool cleared = v.state == TOWERS_CLEARED;
        int beaten = cleared ? v.floors : (v.last_floor > 0 ? v.last_floor - 1 : v.floor - 1);
        if (beaten < 0) beaten = 0;
        bool ffa = towers_run_is_ffa() != 0;
        const char *mode = ffa ? "FREE FOR ALL" : v.tower == TOWER_WEEKLY ? "THE WEEKLY" : v.team ? "TAG TEAM" : "SINGLE MAN";
        ImU32 hot = cleared ? IM_COL32(255, 210, 74, 255) : IM_COL32(255, 80, 80, 255);
        const float tt = (float)now;
        // [update 40] a word that shimmers: a light runs along the letters (returns the width)
        auto shine = [&](const char *str, float fs, float x, float y, int r, int g, int b, float speed) -> float {
            char one[2] = { 0, 0 };
            float cx = x;
            for (int i = 0; str[i]; i++) {
                one[0] = str[i];
                float k = sinf(tt * speed - (float)i * 0.42f);
                k = k > 0.0f ? powf(k, 8.0f) : 0.0f;
                text_mid(dl, df, fs, cx + 2.0f * s, y + 2.0f * s, IM_COL32(r, g, b, 55 + (int)(60 * k)), one);
                text_mid(dl, df, fs, cx, y, IM_COL32(r + (int)((255 - r) * k), g + (int)((255 - g) * k), b + (int)((255 - b) * k), 255), one);
                cx += text_size(df, fs, one).x;
            }
            return cx - x;
        };
        if (cleared) {
            // confetti and sparkles drifting down the whole screen
            for (int k = 0; k < 72; k++) {
                unsigned h = (unsigned)(k + 1) * 2654435761u;
                float fx = (float)((h >> 8) & 1023) / 1023.0f, fy = (float)((h >> 18) & 1023) / 1023.0f, sp = 38.0f + (float)(h & 63) * 2.0f;
                float x = fx * 1280.0f + sinf(tt * 0.8f + (float)k) * 18.0f, y = fmodf(fy * 760.0f + tt * sp, 760.0f) - 20.0f;
                int al = 80 + (int)(110.0f * (0.5f + 0.5f * sinf(tt * 3.0f + (float)k)));
                int c = k % 4;
                ImU32 col = c == 0 ? IM_COL32(255, 210, 74, al) : c == 1 ? IM_COL32(255, 150, 40, al) : c == 2 ? IM_COL32(255, 255, 255, al) : IM_COL32(110, 200, 255, al);
                if (k % 3 == 0) {
                    float z = 5.0f + 4.0f * (0.5f + 0.5f * sinf(tt * 4.0f + (float)k));
                    dl->AddRectFilled(P(x - z, y - 1), P(x + z, y + 1), col);
                    dl->AddRectFilled(P(x - 1, y - z), P(x + 1, y + z), col);
                } else {
                    float w = 2.5f + 4.0f * fabsf(cosf(tt * 3.0f + (float)k));
                    dl->AddRectFilled(P(x - w, y - 4), P(x + w, y + 4), col);
                }
            }
            shine("CONGRATULATIONS!  YOU GOT A V FOR VENDETTA!", 26.0f * s, ox + 48 * s, oy + 30 * s, 255, 150, 40, 3.0f);
            shine("CHAMPION!", 66.0f * s, ox + 48 * s, oy + 86 * s, 255, 210, 74, 3.6f);
            float kw = shine("KING OF NEW YORK", 34.0f * s, ox + 48 * s, oy + 142 * s, 244, 236, 224, 2.6f);
            shine("TOWER CLEARED!", 34.0f * s, ox + 48 * s + kw + 26 * s, oy + 142 * s, 255, 210, 74, 3.2f);
        } else {
            text_mid(dl, df, 22.0f * s, ox + 48 * s, oy + 40 * s, IM_COL32(255, 150, 40, 255), mode);
            text_mid(dl, df, 80.0f * s, ox + 48 * s, oy + 100 * s, hot, "RUN OVER");
        }
        char full[16];
        snprintf(full, sizeof full, "%d", beaten);
        {   // [update 40] the floors count up
            int shown = beaten;
            if (cleared && !g_tb_prev) { float q = fminf(1.0f, (float)(now - g_tb_clear_at) / 1.6f); shown = (int)(beaten * (1.0f - (1.0f - q) * (1.0f - q))); }
            else if (cleared) { float q = fminf(1.0f, (float)(now - g_tb_clear_at) / 1.6f); shown = (int)(beaten * (1.0f - (1.0f - q) * (1.0f - q))); }
            snprintf(a, sizeof a, "%d", shown);
        }
        text_mid(dl, df, 150.0f * s, ox + 48 * s, oy + 250 * s, IM_COL32(244, 236, 224, 255), a);
        float bw = text_size(df, 150.0f * s, full).x;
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
            if (cleared) line(i++, "MODE", mode);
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
        }
        if (cleared) {          // [update 38] try a modifier, and the thank-yous
            float x = 430, y = 330;
            int mm = towers_run_mods();
            float pul = 0.5f + 0.5f * sinf(tt * 3.0f);
            for (int g = 4; g >= 1; g--)
                dl->AddRect(P(x - g * 3, y - g * 3), P(x + 400 + g * 3, y + 190 + g * 3), IM_COL32(255, 210, 74, (int)(14.0f * (5 - g) * (0.4f + 0.6f * pul))), 16 * s, 0, 3.0f * s);
            tb_glass(dl, P(x, y), P(x + 400, y + 190), 12 * s, 0.7f, IM_COL32(255, 210, 74, 150 + (int)(105.0f * pul)));
            dl->PushClipRect(P(x, y), P(x + 400, y + 190), true);
            {   float sx = x - 80 + fmodf(tt * 190.0f, 640.0f);
                dl->AddRectFilledMultiColor(P(sx, y), P(sx + 70, y + 190), IM_COL32(255, 255, 255, 0), IM_COL32(255, 244, 200, 46), IM_COL32(255, 244, 200, 46), IM_COL32(255, 255, 255, 0)); }
            dl->PopClipRect();
            text_mid(dl, df, 24.0f * s, ox + (x + 22) * s, oy + (y + 34) * s, IM_COL32(255, 210, 74, 255), g_tb_prev || !mm ? "NOW TRY A TOWER WITH A MODIFIER" : "TRY EVEN MORE MODIFIERS");
            text_mid(dl, df, 20.0f * s, ox + (x + 22) * s, oy + (y + 78) * s, IM_COL32(244, 236, 224, 255), "NO HEALING   -   health carries over");
            text_mid(dl, df, 20.0f * s, ox + (x + 22) * s, oy + (y + 110) * s, IM_COL32(244, 236, 224, 255), "ONE VENUE   -   every floor, one ring");
            text_mid(dl, df, 20.0f * s, ox + (x + 22) * s, oy + (y + 142) * s, IM_COL32(244, 236, 224, 255), "NO BLAZINS   -   win it the hard way");
            const char *cr = "MADE BY DEEAYE5700   -   THANK YOU SWEAAX AND ELRIPALDA";
            shine(cr, 18.0f * s, ox + 640 * s - text_size(df, 18.0f * s, cr).x * 0.5f, oy + 703 * s, 255, 210, 74, 2.2f);
            {   // [update 41] where the custom fighters come from
                float bx = 430, by = 534;
                float pu = 0.5f + 0.5f * sinf(tt * 2.4f);
                tb_glass(dl, P(bx, by), P(bx + 420, by + 104), 12 * s, 0.7f, IM_COL32(80, 210, 255, 130 + (int)(100.0f * pu)));
                shine("ADD CUSTOM CHARS THROUGH FFNY STUDIO", 19.0f * s, ox + (bx + 20) * s, oy + (by + 30) * s, 80, 210, 255, 2.8f);
                text_mid(dl, df, 18.0f * s, ox + (bx + 20) * s, oy + (by + 62) * s, IM_COL32(244, 236, 224, 255), "GET IT HERE:");
                dl->AddText(bf, 20.0f * s, ImVec2(ox + (bx + 20) * s, oy + (by + 72) * s), IM_COL32(255, 210, 74, 255), "https://discord.gg/FqZe5SVs2");
            }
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
        for (int m = 0; m < TB_MODES; m++) {
            bool sel = m == g_tw_mode;
            float x = 48 + m * 298.0f, y = 120 + (sel ? -8.0f : 0.0f), w = 288, h = 340;
            ImU32 col = IM_COL32(k_col[m][0], k_col[m][1], k_col[m][2], 255);
            ImVec2 p0 = P(x, y), p1 = P(x + w, y + h);
            if (sel) {
                for (int g = 5; g >= 1; g--)
                    dl->AddRect(ImVec2(p0.x - g * 3 * s, p0.y - g * 3 * s), ImVec2(p1.x + g * 3 * s, p1.y + g * 3 * s),
                                tb_rgba(k_col[m][0], k_col[m][1], k_col[m][2], 0.07f * (6 - g)), 16 * s, 0, 3.0f * s);
            }
            tb_glass(dl, p0, p1, 14 * s, sel ? 0.44f : 0.30f, sel ? col : IM_COL32(255, 255, 255, 46));
            text_mid(dl, df, 31.0f * s, p0.x + 18 * s, p0.y + 36 * s, sel ? col : tb_rgba(k_col[m][0], k_col[m][1], k_col[m][2], 0.7f), k_title[m]);
            dl->AddText(bf, 17.0f * s, ImVec2(p0.x + 18 * s, p0.y + 64 * s), IM_COL32(205, 196, 182, sel ? 255 : 190), k_blurb[m], nullptr, (w - 36) * s);
            // the tower: a column of floors, lit up to the saved run (or the best run), the gold ones are bosses
            TowerRun sv;
            bool hv = tb_saved(m, &sv);
            int best = towers_best(tw_tower(m));
            float frac = hv && sv.floors > 0 ? (float)(sv.floor - 1) / (float)sv.floors : (float)best / (float)k_floors[m];
            tb_neon(dl, df, s, ox, oy, x + w * 0.5f, y, sel, m, frac, now);      // the neon tower (update 17)
            if (hv) snprintf(a, sizeof a, "FLOOR %d / %d", sv.floor, sv.floors); else snprintf(a, sizeof a, "BEST %d", best);
            text_mid(dl, df, 20.0f * s, p0.x + 16 * s, p1.y - 24 * s, IM_COL32(255, 210, 74, 255), a);
            const char *tag2 = hv ? "SAVED RUN" : "NEW CLIMB";
            text_mid(dl, df, 17.0f * s, p1.x - 16 * s - text_size(df, 17.0f * s, tag2).x, p1.y - 24 * s,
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
            if (g_tw_mode == 3) {       // [update 46] this week's twist and the CPU's extras
                char wkn[12];
                towers_weekly_week_now(wkn, (int)sizeof wkn);
                uint32_t wsd = towers_weekly_seed(wkn);
                mods = 1;
                snprintf(a, sizeof a, "THIS WEEK  %s     CPU HEALTH +%d%%     CPU POWER +%d%%", towers_twist_title(towers_weekly_twist_for(wsd)),
                         (int)((towers_weekly_health(wsd) - 1.0f) * 100.0f + 0.5f), (int)((towers_weekly_power(wsd) - 1.0f) * 100.0f + 0.5f));
            } else
            snprintf(a, sizeof a, "MODIFIERS  %s%s%s%s", (mods & TOWER_MOD_NOHEAL) ? "NO HEALING   " : "", (mods & TOWER_MOD_ONEVENUE) ? "ONE VENUE   " : "",
                     (mods & TOWER_MOD_NOBLAZIN) ? "NO BLAZINS" : "", mods ? "" : "NONE");
            text_mid(dl, df, 24.0f * s, ox + 70 * s, oy + (y + 66) * s, mods ? IM_COL32(255, 90, 160, 255) : IM_COL32(170, 162, 150, 255), a);
            snprintf(a, sizeof a, "%d FIGHTERS", n);
            text_mid(dl, df, 18.0f * s, ox + 1212 * s - text_size(df, 18.0f * s, a).x, oy + (y + 66) * s, IM_COL32(150, 144, 134, 255), a);
            dl->AddText(bf, 16.0f * s, ImVec2(ox + 70 * s, oy + (y + 84) * s), IM_COL32(170, 162, 150, 255),
                        g_tw_mode == 3 ? towers_twist_text(towers_weekly_twist_for(towers_weekly_seed_wk()))
                        : have ? "Cross continues the saved run. Triangle starts a new climb: pick the fighter, the modifiers and the venue first."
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
                snprintf(a, sizeof a, "PARTNER IS  %s   (SQUARE: %s)", g_tw_partner_cpu ? "CPU" : "PLAYER 2", g_tw_partner_cpu ? "PLAYER 2" : "CPU");
                float pw = text_size(df, 20.0f * s, a).x / s;
                text_mid(dl, df, 20.0f * s, ox + (1212 - pw) * s, oy + 175 * s, IM_COL32(255, 210, 74, 255), a);
            }
            int got = tb_grid(dl, s, ox, oy, 70, 198, 1140, 428, pool, list, cnt, g_tw_pick[slot], &g_tb_cur[slot], &g_tb_scroll[slot], live && now - g_tb_view_at > 0.25, accent);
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

    if (g_tb_view == TB_VIEW_TOWERS) {      // [update 41] everyone's names, under the cards, see-through
        const char *cr = "MADE BY DEEAYE5700   -   BUILT ON THE WORK OF SWEEAX   -   THANK YOU ELRIPALDA";
        float fs = 19.0f * s, pu = 0.5f + 0.5f * sinf((float)now * 1.6f);
        ImVec2 ts = text_size(df, fs, cr);
        text_mid(dl, df, fs, ox + 640 * s - ts.x * 0.5f, oy + 628 * s, IM_COL32(255, 210, 74, 120 + (int)(70.0f * pu)), cr);
        {   // [update 44] where the custom fighters come from, under the credits
            const char *l1 = "ADD CUSTOM CHARS THROUGH FFNY STUDIO  -  GET HERE:  ", *url = "https://discord.gg/FqZe5SVs2";
            float f2 = 17.0f * s;
            ImVec2 w1 = text_size(df, f2, l1), w2 = bf->CalcTextSizeA(f2 * 1.05f, FLT_MAX, 0.0f, url);
            float x2 = ox + 640 * s - (w1.x + w2.x) * 0.5f;
            text_mid(dl, df, f2, x2, oy + 651 * s, IM_COL32(80, 210, 255, 130 + (int)(80.0f * pu)), l1);
            dl->AddText(bf, f2 * 1.05f, ImVec2(x2 + w1.x, oy + 651 * s - w2.y * 0.5f), IM_COL32(255, 210, 74, 150 + (int)(80.0f * pu)), url);
        }
    }

    // ---- the legend, an error
    {
        float cy = oy + 674 * s, gh = 24.0f * s, fs = 20.0f * s, x = ox + 48 * s;
        struct Item { int g; const char *what; };      // g: a Glyph, or -1 for words alone
        Item cards[5] = { { G_CROSS, have ? "CONTINUE" : "SET UP" }, { G_TRIANGLE, have ? "NEW CLIMB" : "" }, { G_SQUARE, "MODIFIERS" }, { G_CIRCLE, "BACK" },
                          { -1, have ? (g_tb_del_at > 0.0 ? "START: PRESS AGAIN TO DELETE" : "START: DELETE SAVED CLIMB") : "" } };
        Item setup[6] = { { G_CROSS, tab == TBT_START ? "START" : tab == TBT_MODS ? "SWITCH" : "PICK" }, { G_TRIANGLE, "START NOW" },
                          { G_L1, "TABS" }, { -1, tab == TBT_FIGHTER || tab == TBT_PARTNER ? "L2 R2  FILTER" : "" },
                          { G_SQUARE, tab == TBT_PARTNER ? (g_tw_partner_cpu ? "SWITCH TO PLAYER 2" : "SWITCH TO CPU") : "" }, { G_CIRCLE, "BACK" } };
        const Item *it = g_tb_view == TB_VIEW_TOWERS ? cards : setup;
        int cnt = g_tb_view == TB_VIEW_TOWERS ? 5 : 6;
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

// ---- the loading card of a battle-mode fight with community fighters (versus_card.h) ----------------------------------
// From the game's loading screen asking who fights until the fight itself begins: the page's picture, the fighters' pictures and names
// (the same pictures Towers uses), and "LOADING". It takes no input.

static long long g_vc_on = -1, g_vc_off = -1;

static bool vs_card_tick()
{
    long long now = ui_now_ms();
    int ids[4], n = 0;
    if (versus_card_get(ids, &n)) {
        if (g_vc_on < 0) {
            g_vc_on = now;
            ts_load();                  // the pictures are read once, at the first card (the loading itself has begun)
            fp_ensure_atlas();
        }
        g_vc_off = -1;
        return true;
    }
    if (g_vc_on >= 0) {
        if (g_vc_off < 0) g_vc_off = now;
        if (now - g_vc_off < 450) return true;
        g_vc_on = g_vc_off = -1;
    }
    return false;
}

static bool vs_card_active() { return g_vc_on >= 0; }

static void vs_card_draw(ImVec2 d)
{
    using namespace ps5ui;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    ImDrawList *fg = ImGui::GetForegroundDrawList();
    ImFont *df = display_font();
    long long now = ui_now_ms();
    float alpha = 1.0f;
    if (g_vc_off >= 0) alpha = 1.0f - (float)(now - g_vc_off) / 450.0f;
    else if (g_vc_on >= 0) alpha = fminf(1.0f, (float)(now - g_vc_on) / 250.0f);
    if (alpha < 0.0f) alpha = 0.0f;
    float s = fminf(d.x / 1280.0f, d.y / 720.0f), ox = (d.x - 1280.0f * s) * 0.5f, oy = (d.y - 720.0f * s) * 0.5f;
    static int s_ids[4], s_n;
    int ids[4], n = 0;
    if (versus_card_get(ids, &n)) { memcpy(s_ids, ids, sizeof ids); s_n = n; }       // live; kept for the fade out
    else { memcpy(ids, s_ids, sizeof ids); n = s_n; }
    if (n < 2) return;
    static const ImU32 edges[4] = { IM_COL32(80, 190, 255, 255), IM_COL32(255, 70, 70, 255), IM_COL32(255, 190, 40, 255), IM_COL32(214, 60, 255, 255) };
    tb_backdrop(dl, d);
    const char *head = "GET READY";
    text_mid(dl, df, 30.0f * s, ox + 640 * s - text_size(df, 30.0f * s, head).x * 0.5f, oy + 70 * s, IM_COL32(255, 150, 40, 255), head);
    float pw = n >= 4 ? 190.0f : n == 3 ? 226.0f : 270.0f, ph = 320.0f, gap = 18.0f, mid = n == 2 ? 150.0f : 0.0f;
    float total = n * pw + (n - 1) * gap + (n == 2 ? mid - gap : 0.0f);
    float x0 = 640.0f - total * 0.5f, y0 = 150.0f;
    for (int i = 0; i < n; i++) {
        char nm[64];
        tw_fighter(ids[i], nm, sizeof nm);
        float x = x0 + i * (pw + gap) + (n == 2 && i == 1 ? mid - gap : 0.0f);
        tc_plate(dl, ox + x * s, oy + y0 * s, pw * s, ph * s, s, edges[i], ids[i], nm, 1.0f);
    }
    if (n == 2) {
        float vx = x0 + pw + gap + (mid - gap) * 0.5f - gap * 0.5f + gap * 0.5f;
        text_mid(dl, df, 78.0f * s, ox + (x0 + pw + (mid + gap) * 0.5f - gap * 0.5f) * s - text_size(df, 78.0f * s, "VS").x * 0.5f, oy + (y0 + ph * 0.5f) * s,
                 IM_COL32(255, 150, 40, 255), "VS");
        (void)vx;
    }
    int dots = (int)(now / 400) % 4;
    char lt[16] = "LOADING";
    for (int i = 0; i < dots; i++) strcat(lt, ".");
    float lw = text_size(df, 34.0f * s, "LOADING...").x;
    text_mid(dl, df, 34.0f * s, ox + 640 * s - lw * 0.5f, oy + 560 * s, IM_COL32(236, 228, 214, 255), lt);
    if (alpha < 1.0f) fg->AddRectFilled(ImVec2(0, 0), d, IM_COL32(0, 0, 0, (int)((1.0f - alpha) * 255.0f)));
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
    const char *mode = ffa ? "FREE FOR ALL" : v.tower == TOWER_WEEKLY ? "THE WEEKLY" : v.team ? "TAG TEAM" : "SINGLE MAN";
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
