// ---- [ps5 port] High-res PNG Studio fighter portraits for MORE FIGHTERS ----
// Loads crisp 256x256 art/head.png files from /app0/mods/portraits/<id>.png via stbi_load
// into ONE pre-allocated 1920x1920 ImTextureData atlas (10x10 tiles of 192x192).

static ImTextureData g_fp_atlas;
static bool g_fp_atlas_reg = false;
static uint8_t *g_fp_atlas_buf = nullptr;
static std::atomic<bool> g_fp_atlas_dirty{false};
static std::atomic<int> g_fp_started{0};
static std::vector<uint8_t> g_fp_tile_ready;

static constexpr int FP_TILE = 192;
static constexpr int FP_COLS = 10;
static constexpr int FP_ROWS = 10;

static void fp_blit_rgba_to_tile(const uint8_t *rgba, int w, int h, int idx)
{
    if (!rgba || w <= 0 || h <= 0 || !g_fp_atlas_buf) return;
    int col = idx % FP_COLS, row = idx / FP_COLS;
    for (int dy = 0; dy < FP_TILE; dy++) {
        float fy = (dy + 0.5f) * (float)h / (float)FP_TILE - 0.5f;
        int y0 = (int)floorf(fy), y1 = y0 + 1;
        float wy = fy - y0;
        if (y0 < 0) { y0 = 0; wy = 0.0f; }
        if (y1 >= h) y1 = h - 1;
        for (int dx = 0; dx < FP_TILE; dx++) {
            float fx = (dx + 0.5f) * (float)w / (float)FP_TILE - 0.5f;
            int x0 = (int)floorf(fx), x1 = x0 + 1;
            float wx = fx - x0;
            if (x0 < 0) { x0 = 0; wx = 0.0f; }
            if (x1 >= w) x1 = w - 1;
            const uint8_t *p00 = rgba + ((size_t)y0 * w + x0) * 4;
            const uint8_t *p10 = rgba + ((size_t)y0 * w + x1) * 4;
            const uint8_t *p01 = rgba + ((size_t)y1 * w + x0) * 4;
            const uint8_t *p11 = rgba + ((size_t)y1 * w + x1) * 4;
            size_t dst_off = (((size_t)row * FP_TILE + dy) * (FP_COLS * FP_TILE) + (size_t)col * FP_TILE + dx) * 4;
            for (int c = 0; c < 3; c++) {
                float v = (p00[c] * (1.0f - wx) + p10[c] * wx) * (1.0f - wy) +
                          (p01[c] * (1.0f - wx) + p11[c] * wx) * wy;
                g_fp_atlas_buf[dst_off + c] = (uint8_t)(v + 0.5f);
            }
            g_fp_atlas_buf[dst_off + 3] = 255;
        }
    }
}

static void fp_load_sync()
{
    int n = fighter_banks_count();
    if (n <= 0 || !g_fp_atlas_buf) return;
    if (n > FP_COLS * FP_ROWS) n = FP_COLS * FP_ROWS;

    const char *dirs[] = {
        "/app0/mods/portraits",
        "/data/homebrew/PPSA92046/mods/portraits",
        nullptr
    };

    int loaded = 0;
    for (int i = 0; i < n; i++) {
        const FighterBanksEntry *fb = fighter_banks_at(i);
        if (!fb) continue;
        for (int d = 0; dirs[d]; d++) {
            char path[256];
            snprintf(path, sizeof path, "%s/%d.png", dirs[d], fb->id);
            int w = 0, h = 0, comp = 0;
            unsigned char *img = stbi_load(path, &w, &h, &comp, 4);
            if (img) {
                fp_blit_rgba_to_tile(img, w, h, i);
                stbi_image_free(img);
                g_fp_tile_ready[i] = 1;
                loaded++;
                break;
            }
        }
    }
    g_fp_atlas_dirty.store(true);
    fprintf(stderr, "[BANKS] high-res PNG portraits: loaded %d/%d into 1920x1920 atlas\n", loaded, n);
}

static bool fp_ensure_atlas()
{
    if (!g_fp_started.exchange(1)) {
        int n = fighter_banks_count();
        if (n > 0) {
            int aw = FP_COLS * FP_TILE, ah = FP_ROWS * FP_TILE;
            g_fp_atlas_buf = (uint8_t *)calloc((size_t)aw * ah, 4);
            g_fp_tile_ready.assign((size_t)n, 0);
            fp_load_sync();
        }
    }
    if (g_fp_atlas_reg) return true;
    if (!g_fp_atlas_dirty.load() || !g_fp_atlas_buf) return false;
    int aw = FP_COLS * FP_TILE, ah = FP_ROWS * FP_TILE;
    g_fp_atlas.Create(ImTextureFormat_RGBA32, aw, ah);
    memcpy(g_fp_atlas.GetPixels(), g_fp_atlas_buf, (size_t)aw * ah * 4);
    g_fp_atlas.UseColors = true;
    ImGui::RegisterUserTexture(&g_fp_atlas);
    free(g_fp_atlas_buf);
    g_fp_atlas_buf = nullptr;
    g_fp_atlas_reg = true;
    return true;
}

static bool fp_tile_uv(int idx, ImVec2 &uv0, ImVec2 &uv1)
{
    if (idx < 0 || idx >= (int)g_fp_tile_ready.size() || !g_fp_tile_ready[idx]) return false;
    int col = idx % FP_COLS, row = idx / FP_COLS;
    uv0 = ImVec2((float)col / FP_COLS, (float)row / FP_ROWS);
    uv1 = ImVec2((float)(col + 1) / FP_COLS, (float)(row + 1) / FP_ROWS);
    return true;
}
