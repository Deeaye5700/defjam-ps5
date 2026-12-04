// [ps5 port] The in-game menu on the console. Included by pc_ui.cpp in place of the desktop pages.
//
// A console settings screen rather than a desktop dialog: four pages switched with L1 and R1, one setting
// per row, up and down to move, left and right to change a value, Cross to switch or act, Circle to close.
// The row in focus explains itself in one line at the bottom. Black, white and the logo's red, with
// condensed type (Oswald for text, Bebas Neue for headings) like the game's own lettering.
//
// Needs from pc_ui.cpp: find(), commit(), restart_needed(), the pad capture (g_capture, capture_start,
// capture_cancel, capture_poll_pad, ui_capturing), ui_ticks(), g_font_display and g_font_body_mid.

#include "custom_music.h"      // [ps5 port] custom music: the song count, the skip
#define PS5_PORT_VERSION "1.0.0"

#include <string.h>
#include "automatch.h"
#include "towers.h"            // [ps5 port] offline Towers (sweeax-exe, FFNY Online)
#include "online_data.h"

namespace ps5ui {

const ImU32 kAccent    = IM_COL32(226, 30, 38, 255);
const ImU32 kText      = IM_COL32(240, 240, 240, 255);
const ImU32 kTextSoft  = IM_COL32(200, 200, 206, 255);
const ImU32 kTextDim   = IM_COL32(140, 140, 148, 255);
const ImU32 kTextFaint = IM_COL32(92, 92, 100, 255);
const ImU32 kRowFocus  = IM_COL32(255, 255, 255, 22);
const ImU32 kLine      = IM_COL32(255, 255, 255, 30);
const ImU32 kAmber     = IM_COL32(255, 186, 64, 255);

enum Page { VIDEO, CONTROLS, BUTTONS, GAME, PAGE_COUNT, TOWERS };     // TOWERS is its own in-game screen, not a tab
const char *const k_page_names[PAGE_COUNT] = { "VIDEO", "CONTROLS", "BUTTONS", "GAME" };
bool g_tw_screen;               // the Towers screen (the ONLINE tile) is up: no settings tabs, no L1/R1 pages

int g_page;
bool g_focus_first = true;      // put the cursor on the page's first row
std::string g_help;             // the focused row's line, shown at the bottom
UiTick g_reset_until;           // "reset all settings" waits this long for the second press
UiTick g_restart_until;         // the same for "restart to apply"
bool g_restart_failed;          // the system said no: the player closes and starts the game

extern "C" int ps5_frame_gen_available(void);
extern "C" int ps5_restart_app(void);

// ---- drawing --------------------------------------------------------------------------------------------------

ImFont *display_font() { return g_font_display ? g_font_display : ImGui::GetFont(); }

float font_mid(ImFont *f) { return f == g_font_display ? 0.458f : g_font_body_mid; }

ImVec2 text_size(ImFont *f, float size, const char *t) { return f->CalcTextSizeA(size, FLT_MAX, 0.0f, t); }

// Text whose capitals are centred on `cy`.
void text_mid(ImDrawList *dl, ImFont *f, float size, float x, float cy, ImU32 col, const char *t)
{
    dl->AddText(f, size, ImVec2(floorf(x + 0.5f), floorf(cy - size * font_mid(f) + 0.5f)), col, t);
}

// A PlayStation button as the system draws it: a white disc with the symbol in it, or a tab for L1 and R1.
enum Glyph { G_CROSS, G_CIRCLE, G_SQUARE, G_TRIANGLE, G_L1, G_R1 };

float draw_glyph(ImDrawList *dl, ImVec2 p, float h, Glyph g)
{
    const ImU32 ink = IM_COL32(18, 18, 20, 255), paper = IM_COL32(236, 236, 236, 255);
    if (g >= G_L1) {
        const char *name = g == G_L1 ? "L1" : "R1";
        ImFont *f = display_font();
        float fs = h * 0.95f, w = text_size(f, fs, name).x + h * 0.62f;
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), paper, h * 0.28f);
        text_mid(dl, f, fs, p.x + h * 0.31f, p.y + h * 0.5f, ink, name);
        return w;
    }
    float r = h * 0.5f, k = r * 0.44f, t = h * 0.1f;
    ImVec2 c(p.x + r, p.y + r);
    dl->AddCircleFilled(c, r, paper, 32);
    switch (g) {
    case G_CROSS:
        dl->AddLine(ImVec2(c.x - k, c.y - k), ImVec2(c.x + k, c.y + k), ink, t);
        dl->AddLine(ImVec2(c.x - k, c.y + k), ImVec2(c.x + k, c.y - k), ink, t);
        break;
    case G_CIRCLE:
        dl->AddCircle(c, k * 1.05f, ink, 24, t);
        break;
    case G_SQUARE:
        dl->AddRect(ImVec2(c.x - k * 0.9f, c.y - k * 0.9f), ImVec2(c.x + k * 0.9f, c.y + k * 0.9f), ink, 0.0f, 0, t);
        break;
    default:
        dl->AddTriangle(ImVec2(c.x, c.y - k * 1.05f), ImVec2(c.x + k * 1.1f, c.y + k * 0.8f),
                        ImVec2(c.x - k * 1.1f, c.y + k * 0.8f), ink, t);
        break;
    }
    return h;
}

void arrow(ImDrawList *dl, float x, float cy, float a, int dir, ImU32 col)
{
    if (dir < 0)
        dl->AddTriangleFilled(ImVec2(x, cy), ImVec2(x + a, cy - a * 1.15f), ImVec2(x + a, cy + a * 1.15f), col);
    else
        dl->AddTriangleFilled(ImVec2(x, cy - a * 1.15f), ImVec2(x + a, cy), ImVec2(x, cy + a * 1.15f), col);
}

// ---- rows -----------------------------------------------------------------------------------------------------

enum RowKind { ROW_TOGGLE, ROW_CHOICE, ROW_SLIDER, ROW_ACTION, ROW_INFO };

struct Row {
    const char *label;
    const char *value;          // CHOICE, SLIDER, ACTION, INFO
    const char *help;
    RowKind kind;
    bool on;                    // TOGGLE
    float fraction;             // SLIDER, 0..1
    bool amber;                 // the value waits for something
};

enum { ROW_LEFT = -1, ROW_NONE = 0, ROW_RIGHT = 1, ROW_PRESS = 2 };

// One setting across the page: its name on the left, its value on the right. Returns what was asked of it.
int row(const char *id, const Row &r)
{
    float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x, h = F * 1.75f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(id);
    bool pressed = false, focused = false;
    if (r.kind == ROW_INFO) {
        ImGui::Dummy(ImVec2(w, h * 0.86f));
        h *= 0.86f;
    } else {
        if (g_focus_first) {
            ImGui::SetKeyboardFocusHere();
            g_focus_first = false;
        }
        ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32(0, 0, 0, 0));
        pressed = ImGui::InvisibleButton("##row", ImVec2(w, h), ImGuiButtonFlags_EnableNav);
        ImGui::PopStyleColor();
        focused = ImGui::IsItemFocused();
    }
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = ImGui::GetFont();
    float pad = F * 0.85f, cy = p.y + h * 0.5f;
    if (focused) {
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), kRowFocus, F * 0.22f);
        dl->AddRectFilled(p, ImVec2(p.x + F * 0.16f, p.y + h), kAccent, F * 0.08f, ImDrawFlags_RoundCornersLeft);
    }
    text_mid(dl, f, F, p.x + pad, cy, focused ? kText : r.kind == ROW_INFO ? kTextDim : kTextSoft, r.label);

    float x1 = p.x + w - pad, vw = F * 9.5f, x0 = x1 - vw;
    ImU32 vcol = r.amber ? kAmber : focused || r.kind == ROW_INFO ? kText : kTextDim;
    switch (r.kind) {
    case ROW_TOGGLE: {
        float pw = F * 1.9f, ph = F * 1.0f, px = x1 - pw, py = cy - ph * 0.5f;
        dl->AddRectFilled(ImVec2(px, py), ImVec2(x1, py + ph), r.on ? kAccent : IM_COL32(255, 255, 255, 38), ph * 0.5f);
        float kr = ph * 0.5f - F * 0.12f;
        dl->AddCircleFilled(ImVec2(r.on ? x1 - ph * 0.5f : px + ph * 0.5f, cy), kr,
                            r.on ? IM_COL32(255, 255, 255, 255) : IM_COL32(170, 170, 176, 255), 24);
        const char *t = r.on ? "On" : "Off";
        text_mid(dl, f, F, px - F * 0.55f - text_size(f, F, t).x, cy, vcol, t);
        break;
    }
    case ROW_CHOICE: {
        float a = F * 0.26f;
        ImU32 ac = focused ? kAccent : kTextFaint;
        arrow(dl, x0, cy, a, -1, ac);
        arrow(dl, x1 - a, cy, a, 1, ac);
        float tw = text_size(f, F, r.value).x;
        text_mid(dl, f, F, (x0 + x1 - tw) * 0.5f, cy, vcol, r.value);
        break;
    }
    case ROW_SLIDER: {
        float tx1 = x1 - F * 3.0f, th = F * 0.14f;
        dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(tx1, cy + th * 0.5f), IM_COL32(255, 255, 255, 38), th);
        float kx = x0 + (tx1 - x0) * r.fraction;
        dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(kx, cy + th * 0.5f), focused ? kAccent : kTextDim, th);
        dl->AddCircleFilled(ImVec2(kx, cy), F * 0.3f, focused ? kText : kTextSoft, 20);
        text_mid(dl, f, F, x1 - text_size(f, F, r.value).x, cy, vcol, r.value);
        break;
    }
    case ROW_ACTION: {
        float a = F * 0.24f;
        arrow(dl, x1 - a, cy, a, 1, focused ? kAccent : kTextFaint);
        if (r.value && *r.value)
            text_mid(dl, f, F, x1 - a - F * 0.6f - text_size(f, F, r.value).x, cy, vcol, r.value);
        break;
    }
    case ROW_INFO:
        if (r.value && *r.value)
            text_mid(dl, f, F, x1 - text_size(f, F, r.value).x, cy, kTextSoft, r.value);
        break;
    }

    int asked = ROW_NONE;
    if (focused) {
        if (r.help) g_help = r.help;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickLeft))
            asked = ROW_LEFT;
        else if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickRight))
            asked = ROW_RIGHT;
    }
    if (pressed) asked = ROW_PRESS;
    ImGui::PopID();
    return asked;
}

void section(const char *title)
{
    float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x;
    ImGui::Dummy(ImVec2(w, F * 0.5f));
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    float fs = F * 0.95f, h = F * 1.15f, cy = p.y + h * 0.5f;
    float tw = text_size(display_font(), fs, title).x;
    text_mid(dl, display_font(), fs, p.x + F * 0.85f, cy, kAccent, title);
    dl->AddLine(ImVec2(p.x + F * 1.4f + tw, cy), ImVec2(p.x + w - F * 0.85f, cy), kLine, 1.0f);
    ImGui::Dummy(ImVec2(w, h));
}

void set_value(RecompSetting *s, int v)
{
    if (s->type == RECOMP_SETTING_INT) v = v < s->min ? s->min : v > s->max ? s->max : v;
    if (v == s->stored) return;
    recomp_settings_set(s->section, s->key, v);
    commit();
}

void toggle_row(const char *section_name, const char *key, const char *label, const char *help)
{
    RecompSetting *s = find(section_name, key);
    if (!s) return;
    Row r = { label, nullptr, help, ROW_TOGGLE, s->stored != 0, 0.0f, false };
    if (row(key, r) != ROW_NONE) set_value(s, s->stored ? 0 : 1);
}

// A choice among `n` of the setting's values, shown with `names`; left and right go round.
void choice_row(const char *section_name, const char *key, const char *label, const char *help,
                const char *const *names, const int *values, int n)
{
    RecompSetting *s = find(section_name, key);
    if (!s) return;
    int cur = -1;
    for (int i = 0; i < n; i++)
        if (values[i] == s->stored) cur = i;
    const char *shown = cur >= 0 ? names[cur] : s->choices ? s->choices[s->stored] : "?";
    Row r = { label, shown, help, ROW_CHOICE, false, 0.0f, false };
    int asked = row(key, r);
    if (asked == ROW_NONE) return;
    int step = asked == ROW_LEFT ? -1 : 1;
    set_value(s, values[cur < 0 ? 0 : (cur + step + n) % n]);
}

void slider_row(const char *section_name, const char *key, const char *label, const char *help, int step,
                const char *zero_text = nullptr)
{
    RecompSetting *s = find(section_name, key);
    if (!s) return;
    char value[32];
    if (s->stored == 0 && zero_text) snprintf(value, sizeof value, "%s", zero_text);
    else snprintf(value, sizeof value, "%d%%", s->stored);
    float span = (float)(s->max - s->min);
    Row r = { label, value, help, ROW_SLIDER, false, span > 0 ? (s->stored - s->min) / span : 0.0f, false };
    int asked = row(key, r);
    if (asked == ROW_LEFT) set_value(s, (s->stored - step) / step * step);
    else if (asked == ROW_RIGHT) set_value(s, (s->stored + step) / step * step);
}

void info_row(const char *id, const char *label, const char *value)
{
    Row r = { label, value, nullptr, ROW_INFO, false, 0.0f, false };
    row(id, r);
}

// ---- the pages --------------------------------------------------------------------------------------------------

void page_video()
{
    section("PICTURE");
    {
        static const char *const names[] = { "4:3", "Stretch", "16:9" };
        static const int values[] = { 0, 1, 3 };
        choice_row("display", "aspect", "Screen shape",
                   "16:9 widens the fights. Menus and movies keep their 4:3 shape.", names, values, 3);
    }
    if (recomp_settings_get("display", "aspect", 0) >= 2) {
        // The side fill and, for the border, which picture: one list.
        static const char *const fill[] = { "Logo border", "Red border", "Gold border", "Plain border", "Blur", "Black" };
        RecompSetting *mode = find("display", "widescreen_side_fill"), *pick = find("display", "border");
        if (mode && pick) {
            int cur = mode->stored == 2 ? (pick->stored >= 0 && pick->stored < 4 ? pick->stored : 0) : mode->stored == 0 ? 4 : 5;
            Row r = { "Beside 4:3 screens", fill[cur], "What fills the sides of menus and movies. The borders are in borders/.",
                      ROW_CHOICE, false, 0.0f, false };
            int asked = row("side_fill", r);
            if (asked != ROW_NONE) {
                cur = (cur + (asked == ROW_LEFT ? -1 : 1) + 6) % 6;
                if (cur < 4) {
                    set_value(mode, 2);
                    set_value(pick, cur);
                } else {
                    set_value(mode, cur == 4 ? 0 : 1);
                }
            }
        }
        static const char *const scenes[] = { "As made", "Fill" };
        static const int scene_values[] = { 0, 1 };
        choice_row("display", "widescreen_cutscenes", "Story scenes",
                   "Framed as the game made them, or filling the screen.", scenes, scene_values, 2);
    }
    {
        static const char *const names[] = { "Smooth", "Sharp" };
        static const int values[] = { 0, 1 };
        choice_row("display", "filter", "Picture filter", "How the picture is scaled to the TV.", names, values, 2);
    }

    section("QUALITY");
    if (RecompSetting *s = find("display", "render_scale")) {
        bool wide = recomp_settings_get("display", "aspect", 0) >= 2;
        char value[48];
        int across = wide ? (int)(480.0f * s->stored * 16.0f / 9.0f + 0.5f) : 640 * s->stored;
        snprintf(value, sizeof value, "%dx  ·  %d×%d", s->stored, across, 480 * s->stored);
        Row r = { "Resolution", value, "How sharp the game is drawn. 4x is close to 4K; lower it if fights slow down.",
                  ROW_CHOICE, false, 0.0f, false };
        int asked = row("render_scale", r);
        if (asked == ROW_LEFT) set_value(s, s->stored > s->min ? s->stored - 1 : s->max);
        else if (asked != ROW_NONE) set_value(s, s->stored < s->max ? s->stored + 1 : s->min);
    }
    // No 4K output switch: the console's video output takes a 3840×2160 picture and the system scales it to the TV.
    toggle_row("textures", "enabled", "HD textures", "Fighters, venues and crowds at 4x (the HD packs in mods). Switches at once.");
    toggle_row("textures", "menus", "HD menus", "The AI-remastered menus and HUD (mods/hd-menus). Off by default.");
    toggle_row("textures", "compress", "Compressed textures",
               "Textures kept compressed on the GPU: a quarter of the memory, and HD ones load faster the next time. Off: every pixel exact.");
    toggle_row("display", "sharp_text", "Sharper text", "Menu text redrawn with clean edges.");
    toggle_row("display", "gamma", "Original brightness", "The game's own brightness curve, as it shipped.");

    section("SCREEN");
    toggle_row("ui", "show_fps", "Frame counter", "Frames per second in the corner.");
    toggle_row("display", "frame_gen", "Frame generation (beta)",
               ps5_frame_gen_available()
                   ? "120 fps: the TV switches to 120 Hz and a made-up picture goes between every two frames. Off: 60 Hz."
                   : "Your TV did not switch to 120 Hz, so frames are shown as they are.");
}

const char *pad_source_label(int src)
{
    static const struct { int src; const char *name; } names[] = {
        { INPUT_SRC_SOUTH, "Cross" }, { INPUT_SRC_EAST, "Circle" }, { INPUT_SRC_WEST, "Square" },
        { INPUT_SRC_NORTH, "Triangle" }, { INPUT_SRC_LEFT_SHOULDER, "L1" }, { INPUT_SRC_RIGHT_SHOULDER, "R1" },
        { INPUT_SRC_LEFT_TRIGGER, "L2" }, { INPUT_SRC_RIGHT_TRIGGER, "R2" },
        { INPUT_SRC_LEFT_STICK_CLICK, "L3" }, { INPUT_SRC_RIGHT_STICK_CLICK, "R3" },
        { INPUT_SRC_START, "Options" }, { INPUT_SRC_BACK, "Touchpad" },
        { INPUT_SRC_DPAD_UP, "Up" }, { INPUT_SRC_DPAD_DOWN, "Down" }, { INPUT_SRC_DPAD_LEFT, "Left" },
        { INPUT_SRC_DPAD_RIGHT, "Right" },
        { INPUT_SRC_LSTICK_UP, "Left stick up" }, { INPUT_SRC_LSTICK_DOWN, "Left stick down" },
        { INPUT_SRC_LSTICK_LEFT, "Left stick left" }, { INPUT_SRC_LSTICK_RIGHT, "Left stick right" },
        { INPUT_SRC_RSTICK_UP, "Right stick up" }, { INPUT_SRC_RSTICK_DOWN, "Right stick down" },
        { INPUT_SRC_RSTICK_LEFT, "Right stick left" }, { INPUT_SRC_RSTICK_RIGHT, "Right stick right" },
        { INPUT_SRC_NONE, "Nothing" },
    };
    for (const auto &n : names)
        if (n.src == src) return n.name;
    const char *raw = input_source_name(src);
    return raw ? raw : "?";
}

// The order left and right go through.
const int k_pad_sources[] = {
    INPUT_SRC_SOUTH, INPUT_SRC_EAST, INPUT_SRC_WEST, INPUT_SRC_NORTH,
    INPUT_SRC_LEFT_SHOULDER, INPUT_SRC_RIGHT_SHOULDER, INPUT_SRC_LEFT_TRIGGER, INPUT_SRC_RIGHT_TRIGGER,
    INPUT_SRC_LEFT_STICK_CLICK, INPUT_SRC_RIGHT_STICK_CLICK, INPUT_SRC_START, INPUT_SRC_BACK,
    INPUT_SRC_DPAD_UP, INPUT_SRC_DPAD_DOWN, INPUT_SRC_DPAD_LEFT, INPUT_SRC_DPAD_RIGHT,
    INPUT_SRC_LSTICK_UP, INPUT_SRC_LSTICK_DOWN, INPUT_SRC_LSTICK_LEFT, INPUT_SRC_LSTICK_RIGHT,
    INPUT_SRC_RSTICK_UP, INPUT_SRC_RSTICK_DOWN, INPUT_SRC_RSTICK_LEFT, INPUT_SRC_RSTICK_RIGHT,
    INPUT_SRC_NONE,
};

void draw_tester()
{
    float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x, h = F * 3.6f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(w, h));
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = ImGui::GetFont();
    InputRaw raw;
    int slot = -1;
    for (int i = 0; i < 4 && slot < 0; i++)
        if (xbox_HostInputRawPad(i, &raw)) slot = i;
    float cy = p.y + h * 0.5f, x = p.x + F * 0.85f;
    if (slot < 0) {
        text_mid(dl, f, F, x, cy, kTextDim, "Connect a controller to test it.");
        return;
    }
    InputPadMap map;
    pc_input_current_padmap(&map);
    InputPad pad;
    input_pad_map(&map, &raw, &pad);
    float r = F * 1.35f;
    for (int stick = 0; stick < 2; stick++) {
        ImVec2 c(x + r, cy);
        float sx = (stick ? pad.rx : pad.lx) / 32767.0f, sy = (stick ? pad.ry : pad.ly) / 32767.0f;
        dl->AddCircle(c, r, IM_COL32(255, 255, 255, 60), 40, F * 0.08f);
        dl->AddLine(ImVec2(c.x - r * 0.25f, c.y), ImVec2(c.x + r * 0.25f, c.y), kLine);
        dl->AddLine(ImVec2(c.x, c.y - r * 0.25f), ImVec2(c.x, c.y + r * 0.25f), kLine);
        dl->AddCircleFilled(ImVec2(c.x + sx * r * 0.85f, c.y - sy * r * 0.85f), F * 0.26f, kAccent, 20);
        x += r * 2 + F * 0.8f;
    }
    static const char *const analog[8] = { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2" };
    static const char *const digital[8] = { "Up", "Down", "Left", "Right", "Options", "Touchpad", "L3", "R3" };
    std::string held;
    for (int i = 0; i < 8; i++)
        if (pad.analog[i] > 30) { held += held.empty() ? "" : "  "; held += analog[i]; }
    for (int i = 0; i < 8; i++)
        if (pad.buttons & (1 << i)) { held += held.empty() ? "" : "  "; held += digital[i]; }
    x += F * 0.4f;
    text_mid(dl, display_font(), F * 0.85f, x, cy - F * 0.62f, kTextDim, "THE GAME SEES");
    text_mid(dl, f, F, x, cy + F * 0.5f, held.empty() ? kTextFaint : kText, held.empty() ? "Nothing pressed" : held.c_str());
}

void page_controls()
{
    section("CONTROLLERS");
    int shown = 0;
    for (int slot = 0; slot < 4; slot++) {
        char name[64], label[16], id[16];
        int what = xbox_HostInputSlotInfo(slot, name, sizeof name);
        if (!what) continue;
        snprintf(label, sizeof label, "Player %d", slot + 1);
        snprintf(id, sizeof id, "slot%d", slot);
        Row r = { label, name, "Press Cross to test the vibration.", (what & 1) ? ROW_ACTION : ROW_INFO, false, 0.0f, false };
        if (row(id, r) == ROW_PRESS) xbox_HostInputRumbleTest(slot);
        shown++;
    }
    if (!shown) info_row("none", "No controller connected", "");

    section("VIBRATION");
    slider_row("input", "rumble", "Strength", "How hard the controller vibrates.", 10, "Off");
    toggle_row("input", "rumble_on_connect", "Buzz on connect", "A short buzz when a controller connects.");

    section("STICKS AND TRIGGERS");
    slider_row("gamepad", "left_deadzone", "Left stick dead zone",
               "Extra play before the stick counts. The game has its own.", 5, "None");
    slider_row("gamepad", "right_deadzone", "Right stick dead zone",
               "Extra play before the stick counts. The game has its own.", 5, "None");
    slider_row("gamepad", "trigger_threshold", "Trigger press point", "How far L2 and R2 go down before they count.", 5);

    section("TEST");
    draw_tester();
}

void page_buttons()
{
    static const struct { int control; const char *name; } controls[] = {
        { INPUT_A, "Cross" }, { INPUT_B, "Circle" }, { INPUT_X, "Square" }, { INPUT_Y, "Triangle" },
        { INPUT_BLACK, "L1" }, { INPUT_WHITE, "R1" }, { INPUT_LEFT_TRIGGER, "L2" }, { INPUT_RIGHT_TRIGGER, "R2" },
        { INPUT_LEFT_THUMB, "L3" }, { INPUT_RIGHT_THUMB, "R3" }, { INPUT_START, "Options" }, { INPUT_BACK, "Touchpad" },
        { INPUT_DPAD_UP, "Up" }, { INPUT_DPAD_DOWN, "Down" }, { INPUT_DPAD_LEFT, "Left" }, { INPUT_DPAD_RIGHT, "Right" },
    };
    const int n_sources = (int)(sizeof k_pad_sources / sizeof k_pad_sources[0]);
    bool detecting = g_capture.kind == Capture::PAD;
    if (detecting && ui_ticks() > g_capture.armed_at + 5000) {
        capture_cancel();                       // nothing pressed: leave it as it was
        detecting = false;
    }

    section("LAYOUT");
    {
        Row r = { "Reset to default", "", "Every button back to where the game had it.", ROW_ACTION, false, 0.0f, false };
        if (row("reset", r) == ROW_PRESS) {
            for (const auto &c : controls) recomp_settings_reset_to_default("gamepad", input_control_name(c.control));
            commit();
        }
    }

    section("IN THE GAME  ·  YOUR BUTTON");
    for (const auto &c : controls) {
        const char *key = input_control_name(c.control);
        RecompSetting *s = find("gamepad", key);
        if (!s) continue;
        int cur = input_source_from_name(s->stored_text);
        bool this_one = detecting && g_capture.key == key;
        Row r = { c.name, this_one ? "Press a button…" : pad_source_label(cur < 0 ? INPUT_SRC_NONE : cur),
                  this_one ? "Press the button to use. Nothing in 5 seconds keeps the old one."
                           : "Cross, then press a button to use it. Left and right pick from a list.",
                  ROW_CHOICE, false, 0.0f, this_one };
        int asked = row(key, r);
        if (asked == ROW_PRESS) {
            capture_start(Capture::PAD, "gamepad", key, false);
        } else if (asked != ROW_NONE) {
            int at = 0;
            for (int i = 0; i < n_sources; i++)
                if (k_pad_sources[i] == cur) at = i;
            at = (at + (asked == ROW_LEFT ? -1 : 1) + n_sources) % n_sources;
            recomp_settings_set_text("gamepad", key, input_source_name(k_pad_sources[at]));
            commit();
        }
    }
}

void page_game()
{
    section("MENU");
    slider_row("ui", "scale", "Menu size", "The size of this menu.", 10);
    info_row("open", "Open this menu", "Hold L3 + R3");

    section("MATCH");
    toggle_row("game", "watch_mode", "Watch mode (CPU vs. CPU)",
               "Make Player 1 CPU-controlled so every fight is AI vs. AI. Press Start to pause or exit.");
    toggle_row("game", "all_venues_all_modes", "All stages in all modes",
        "Enable every stage (including Crow's Office, Babylon, Chop Shop, Inferno, Subway) in every Battle mode.");

    {
        static const char *const boost_names[] = { "Off", "Hard", "1.5x", "2x" };
        static const int boost_values[] = { 0, 1, 2, 3 };
        choice_row("game", "cpu_boost", "CPU strength boost",
                   "Every CPU fighter plays at Hard or tougher: more aggressive, better defence, stronger stats. "
                   "Restart to apply.", boost_names, boost_values, 4);
    }

    section("PROFILE");
    toggle_row("debug", "unlock_all", "Unlock all fighters and venues",
               "For testing. It changes your profile and saves it, so keep it off on a save you care about.");

    section("SETTINGS");
    {
        bool armed = ui_ticks() < g_reset_until;
        Row r = { "Reset all settings", armed ? "Press Cross again" : "", "Every option on these pages back to default.",
                  ROW_ACTION, false, 0.0f, armed };
        if (row("reset_all", r) == ROW_PRESS) {
            if (!armed) {
                g_reset_until = ui_ticks() + 3000;
            } else {
                for (size_t i = 0; i < recomp_settings_count(); i++) {
                    RecompSetting *s = recomp_settings_at(i);
                    if (strcmp(s->section, "ps5"))
                        recomp_settings_reset_to_default(s->section, s->key);
                }
                commit();
                g_reset_until = 0;
            }
        }
    }

    section("ABOUT");
    info_row("recomp", "PC recompilation", "Vlad Yanhursky  ·  DefJamFFNY-recomp");
    info_row("toolkit", "Recompiler", "sp00nz  ·  xboxrecomp");
    info_row("port", "PlayStation 5 port", "@elripalda");
    info_row("framegen", "Frame generation", "mihawk-99  ·  MihawkGen");
    info_row("version", "Version", PS5_PORT_VERSION);
    info_row("licences", "Also uses", "Dear ImGui  ·  SDL3  ·  Bebas Neue  ·  Oswald");
}


// ---- [ps5 port] Towers: the screen the main menu's ONLINE tile opens --------------------------------------------
// Offline towers (sweeax-exe's Tower mode from FFNY Online, GPL-3.0-or-later): climb floor after floor against the
// CPU, alone, with a CPU partner or a second player on pad 2. Single Man Towers (one against one), Tag Team Towers
// (two against two) and Free For All Towers (one against three). Fighters you add are in the pool by themselves.
// The Rematch prompt after a floor answers itself, a win starts the next floor, a loss shows this screen with the run.

enum { TW_SINGLE, TW_TAG, TW_FFA, TW_MODES };
const char *const k_tw_modes[TW_MODES] = { "Single Man Towers", "Tag Team Towers", "Free For All Towers" };
const char *const k_tw_help[TW_MODES] = {
    "One against one, floor after floor. Your pick against the CPU, a different fighter every floor.",
    "Two against two. Your partner is a CPU or a second player on pad 2; two CPUs a floor.",
    "Free for all: you against three CPUs a floor. Be the last one standing.",
};
int g_tw_mode, g_tw_partner_cpu = 1;
int g_tw_mods;                  // TOWER_MOD_* the next climb starts with
int g_tw_pick[3];               // 0 RANDOM, else the pool's index + 1: player 1, partner, (unused)

int tw_tower(int mode) { return mode == TW_SINGLE ? 2 : mode == TW_TAG ? 5 : mode == 3 ? 3 : 1; }      // [update 46] mode 3: The Weekly

const char *tw_fighter(int id, char *buf, size_t size)
{
    if (id >= 1000) {
        const FighterBanksEntry *e = fighter_banks_find(id);
        snprintf(buf, size, "%s", e ? e->name : "Fighter");
    } else {
        snprintf(buf, size, "%s", online_fighter_name(id));
    }
    return buf;
}

// The pool of this mode on this PC, ids in the list's order.
int tw_pool(int mode, int *ids, int max)
{
    if (mode == TW_FFA) return towers_pool_ffa(ids, max);      // [ps5 port] the custom fighters too
    return towers_pool(tw_tower(mode), ids, max);
}

void tw_time(unsigned ms, char *buf, size_t size)
{
    unsigned s = ms / 1000;
    snprintf(buf, size, "%u:%02u", s / 60, s % 60);
}

// One CHOICE row that cycles RANDOM and the pool.
int tw_pick_row(const char *id, const char *label, int *pick, const int *pool, int n, const char *help)
{
    char name[48], val[64];
    const char *shown;
    if (*pick < 0 || *pick > n) *pick = 0;
    shown = *pick == 0 ? "RANDOM" : tw_fighter(pool[*pick - 1], name, sizeof name);
    snprintf(val, sizeof val, "%s", shown);
    Row r = { label, val, help, ROW_CHOICE, false, 0.0f, false };
    int a = row(id, r);
    if (a == ROW_RIGHT || a == ROW_PRESS) *pick = (*pick + 1) % (n + 1);
    else if (a == ROW_LEFT) *pick = (*pick + n) % (n + 1);
    return a;
}

bool g_leave_menu;              // closes the overlay once the frame ends (a climb began: the floor starts by itself)

void page_towers()
{
    TowersView v;
    towers_view(&v);
    char a[96], b[96], c[96];

    if (v.state == TOWERS_LOST || v.state == TOWERS_CLEARED) {
        // The run is over: its stats and info.
        const TowerRun *run = towers_run();
        bool cleared = v.state == TOWERS_CLEARED;
        int beaten = cleared ? v.floors : (v.last_floor > 0 ? v.last_floor - 1 : v.floor - 1);
        if (beaten < 0) beaten = 0;
        const char *mode = towers_run_is_ffa() ? k_tw_modes[TW_FFA] : v.team ? k_tw_modes[TW_TAG] : k_tw_modes[TW_SINGLE];
        section(cleared ? "TOWER CLEARED" : "RUN OVER");
        info_row("tw_mode", "Tower", mode);
        snprintf(a, sizeof a, "%d of %d", beaten, v.floors);
        info_row("tw_floors", "Floors beaten", a);
        snprintf(a, sizeof a, "%d", v.best);
        info_row("tw_best", v.new_best ? "Best run (a new best)" : "Best run", a);
        if (!cleared) {
            snprintf(a, sizeof a, "Floor %d", v.last_floor > 0 ? v.last_floor : v.floor);
            info_row("tw_lost_on", "Lost on", v.left_fight ? "Left the fight" : v.draw_loss ? "A second draw" : a);
            if (v.last_opponent >= 0) {
                if (v.team && v.last_opponent2 >= 0) {
                    snprintf(a, sizeof a, "%s + %s", tw_fighter(v.last_opponent, b, sizeof b), tw_fighter(v.last_opponent2, c, sizeof c));
                    info_row("tw_beat_by", "Beaten by", a);
                } else {
                    info_row("tw_beat_by", "Beaten by", tw_fighter(v.last_opponent, b, sizeof b));
                }
            }
        }
        if (v.team) {
            snprintf(a, sizeof a, "%s + %s", tw_fighter(v.fighter, b, sizeof b), tw_fighter(v.fighter2, c, sizeof c));
            info_row("tw_you", "Your team", a);
        } else {
            info_row("tw_you", "Your fighter", tw_fighter(v.fighter, b, sizeof b));
        }
        tw_time(v.climb_ms, a, sizeof a);
        info_row("tw_time", "Time in fights", a);
        if (run) {
            snprintf(a, sizeof a, "%d", run->draws);
            info_row("tw_draws", "Draws", a);
            if (run->skipped) {
                snprintf(a, sizeof a, "%d", run->skipped);
                info_row("tw_skipped", "Floors passed (fighter missing)", a);
            }
        }
        snprintf(a, sizeof a, "%08X", v.seed);
        info_row("tw_seed", "Seed", a);
        Row done = { "Back to the towers", "", "Choose a tower and climb again.", ROW_ACTION, false, 0.0f, false };
        if (row("tw_done", done) == ROW_PRESS) towers_done();
        return;
    }

    if (v.state != TOWERS_IDLE) {
        // A climb is under way (the floor waits for the menu, or is being fought): this screen only reports it.
        section("CLIMB UNDER WAY");
        snprintf(a, sizeof a, "%d of %d", v.floor, v.floors);
        info_row("tw_now", "Floor", a);
        if (v.team) {
            snprintf(a, sizeof a, "%s + %s", tw_fighter(v.fighter, b, sizeof b), tw_fighter(v.fighter2, c, sizeof c));
            info_row("tw_you", "Your team", a);
        } else {
            info_row("tw_you", "Your fighter", tw_fighter(v.fighter, b, sizeof b));
        }
        if (towers_run_mods()) {
            snprintf(a, sizeof a, "%s%s%s", (towers_run_mods() & TOWER_MOD_NOHEAL) ? "No healing  " : "",
                     (towers_run_mods() & TOWER_MOD_ONEVENUE) ? "One venue  " : "", (towers_run_mods() & TOWER_MOD_NOBLAZIN) ? "No Blazins" : "");
            info_row("tw_mods", "Modifiers", a);
        }
        if (v.state == TOWERS_ARMED)
            info_row("tw_next", "Next", "The floor is being set up and starts by itself");
        else
            info_row("tw_next", "Next", "Win the floor: the next one starts by itself");
        Row stop = { "Cancel this climb", "", "Stops the climb under way so you can start another. Your saved run stays.",
                     ROW_ACTION, false, 0.0f, false };
        if (row("tw_cancel", stop) == ROW_PRESS) towers_cancel();
        return;
    }

    static int pool[512];
    section("TOWERS");
    // The mode.
    {
        if (g_tw_mode >= TW_MODES) g_tw_mode = 0;
        Row r = { "Tower", k_tw_modes[g_tw_mode], k_tw_help[g_tw_mode], ROW_CHOICE, false, 0.0f, false };
        int x = row("tw_mode_row", r);
        if (x == ROW_RIGHT || x == ROW_PRESS) g_tw_mode = (g_tw_mode + 1) % TW_MODES;
        else if (x == ROW_LEFT) g_tw_mode = (g_tw_mode + TW_MODES - 1) % TW_MODES;
    }
    int n = tw_pool(g_tw_mode, pool, 512);
    int tower = tw_tower(g_tw_mode);
    TowerRun saved;
    bool have = towers_saved(tower, &saved) != 0;
    if (have && g_tw_mode == TW_FFA && saved.twist != 99) have = false;     // a plain Uptown run is not this tower
    if (have && g_tw_mode != TW_FFA && tower == 1) have = false;
    int best = towers_best(tower);
    if (best > 0) {
        snprintf(a, sizeof a, "%d floors", best);
        info_row("tw_best_row", "Best run", a);
    }

    section(have ? "YOUR CLIMB" : "NEW CLIMB");
    if (have) {
        snprintf(a, sizeof a, "Floor %d of %d", saved.floor, saved.floors);
        Row r = { "Continue your climb", a, "Pick up where you stopped: the next floor starts when you close this menu.",
                  ROW_ACTION, false, 0.0f, false };
        if (row("tw_continue", r) == ROW_PRESS) {
            if (g_tw_mode == TW_TAG) towers_set_partner_cpu(g_tw_partner_cpu);
            if (towers_resume(tower)) g_leave_menu = true;
        }
    }
    if (n < 4 && (g_tw_mode == TW_FFA)) {
        info_row("tw_few", "Not enough fighters", "Free For All needs at least four");
        return;
    }
    tw_pick_row("tw_p1", g_tw_mode == TW_TAG ? "Your fighter" : "Fighter", &g_tw_pick[0], pool, n,
                "RANDOM picks a different fighter every climb. Fighters you add are in the list.");
    if (g_tw_mode == TW_TAG) {
        Row r = { "Partner", g_tw_partner_cpu ? "CPU" : "Player 2 (pad 2)",
                  "A CPU partner, or a second player on pad 2 on your side.", ROW_CHOICE, false, 0.0f, false };
        int x = row("tw_partner", r);
        if (x == ROW_LEFT || x == ROW_RIGHT || x == ROW_PRESS) g_tw_partner_cpu = !g_tw_partner_cpu;
        tw_pick_row("tw_p2", "Partner's fighter", &g_tw_pick[1], pool, n, "RANDOM picks one every climb.");
    }
    if (n <= 0) { info_row("tw_none", "No fighters read", "The game's fighter list could not be read"); return; }
    snprintf(a, sizeof a, "%d fighters in the pool", n);
    info_row("tw_pool", "Pool", a);
    section("MODIFIERS");
    {
        static const struct { int bit; const char *id, *label, *help; } k_mods[3] = {
            { TOWER_MOD_NOHEAL, "tw_m_heal", "No healing", "Every floor starts with the health your last win ended with." },
            { TOWER_MOD_ONEVENUE, "tw_m_venue", "One venue", "Every floor is fought at the same venue." },
            { TOWER_MOD_NOBLAZIN, "tw_m_blazin", "No Blazins", "Nobody's momentum meter fills: no Blazin for you or the CPU." },
        };
        for (int i = 0; i < 3; i++) {
            Row m = { k_mods[i].label, (g_tw_mods & k_mods[i].bit) ? "ON" : "OFF", k_mods[i].help, ROW_CHOICE, false, 0.0f, false };
            int x = row(k_mods[i].id, m);
            if (x == ROW_LEFT || x == ROW_RIGHT || x == ROW_PRESS) g_tw_mods ^= k_mods[i].bit;
        }
    }
    Row go = { have ? "Start a new climb (replaces the saved one)" : "Start the climb", "",
               "The first floor starts when you close this menu. Rematch closes itself; a win starts the next floor.",
               ROW_ACTION, false, 0.0f, false };
    if (row("tw_start", go) == ROW_PRESS && n > 0) {
        int f1 = g_tw_pick[0] ? pool[g_tw_pick[0] - 1] : -1;
        int f2 = g_tw_pick[1] ? pool[g_tw_pick[1] - 1] : -1;
        int ok = 0;
        towers_set_partner_cpu(g_tw_partner_cpu);
        towers_set_mods(g_tw_mods);
        if (g_tw_mode == TW_SINGLE) ok = towers_start(2, f1, 0);
        else if (g_tw_mode == TW_TAG) ok = towers_start_team(5, f1, 0, f2, 0);
        else ok = towers_start_ffa(f1, 0);
        if (ok) g_leave_menu = true;
        else fprintf(stderr, "[TOWERS] the climb did not start: %s\n", towers_start_error());
    }
    if (g_tw_mode == TW_TAG) {
        // test: a Tag Team climb that starts on a boss floor, to see who is there and that it loads
        static const int k_test_floors[3] = { 10, 20, 30 };
        static const char *const k_test_ids[3] = { "tw_t10", "tw_t20", "tw_t30" };
        static const char *const k_test_names[3] = { "Test: start on floor 10", "Test: start on floor 20", "Test: start on floor 30" };
        for (int i = 0; i < 3; i++) {
            Row t = { k_test_names[i], "", "A Tag Team climb that starts on this boss floor (replaces the saved climb).",
                      ROW_ACTION, false, 0.0f, false };
            if (row(k_test_ids[i], t) == ROW_PRESS && n > 0) {
                int f1 = g_tw_pick[0] ? pool[g_tw_pick[0] - 1] : -1;
                int f2 = g_tw_pick[1] ? pool[g_tw_pick[1] - 1] : -1;
                towers_set_partner_cpu(g_tw_partner_cpu);
                towers_set_mods(g_tw_mods);
                if (towers_test_team(k_test_floors[i], f1, f2)) g_leave_menu = true;
                else fprintf(stderr, "[TOWERS] the test climb did not start: %s\n", towers_start_error());
            }
        }
    }
    const char *why = towers_start_error();
    if (why && *why) info_row("tw_err", "Could not start", why);
}

// Called from the overlay when the main menu's ONLINE tile (or the end of a run) asked for this screen.
void towers_show()
{
    g_tw_screen = true;
    g_page = TOWERS;
    g_focus_first = true;
}
bool towers_screen_open() { return g_tw_screen; }
void towers_screen_close() { g_tw_screen = false; if (g_page == TOWERS) g_page = GAME; }

// ---- the frame around them ------------------------------------------------------------------------------------

void towers_header()
{
    float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *d = display_font();
    float big = F * 2.4f, h = F * 1.9f, cy = p.y + h * 0.5f;
    text_mid(dl, d, big, p.x, cy, kText, "TOWERS");
    float x = p.x + text_size(d, big, "TOWERS").x + F * 0.6f;
    float ts = F * 1.05f, tw = text_size(d, ts, "OFFLINE").x, th = F * 0.95f;
    dl->AddRectFilled(ImVec2(x, cy - th * 0.5f), ImVec2(x + tw + F * 0.6f, cy + th * 0.5f), kAccent, F * 0.12f);
    text_mid(dl, d, ts, x + F * 0.3f, cy, kText, "OFFLINE");
    float ss = F * 1.1f;
    text_mid(dl, d, ss, p.x + w - text_size(d, ss, "SWEEAX-EXE  FFNY ONLINE").x, cy, kTextDim, "SWEEAX-EXE  FFNY ONLINE");
    dl->AddLine(ImVec2(p.x, p.y + h), ImVec2(p.x + w, p.y + h), kLine, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + F * 0.3f));
    ImGui::Dummy(ImVec2(w, 0.0f));
}

void header()
{
    float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *d = display_font();
    float big = F * 2.1f, h = F * 1.75f, cy = p.y + h * 0.5f;
    const char *title = "DEF JAM: FIGHT FOR NY";
    text_mid(dl, d, big, p.x, cy, kText, title);
    float x = p.x + text_size(d, big, title).x + F * 0.55f;
    float ts = F * 1.05f, tw = text_size(d, ts, "REMASTERED").x, th = F * 0.95f;
    dl->AddRectFilled(ImVec2(x, cy - th * 0.5f), ImVec2(x + tw + F * 0.6f, cy + th * 0.5f), kAccent, F * 0.12f);
    text_mid(dl, d, ts, x + F * 0.3f, cy, kText, "REMASTERED");
    float ss = F * 1.3f;
    text_mid(dl, d, ss, p.x + w - text_size(d, ss, "SETTINGS").x, cy, kTextDim, "SETTINGS");
    ImGui::Dummy(ImVec2(w, h + F * 0.35f));
}

void tabs()
{
    float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *d = display_font();
    float h = F * 1.8f, fs = F * 1.3f, gh = F * 0.95f, cy = p.y + h * 0.5f;
    float x = p.x;
    x += draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, G_L1) + F * 1.1f;
    for (int i = 0; i < PAGE_COUNT; i++) {
        float tw = text_size(d, fs, k_page_names[i]).x;
        bool sel = i == g_page;
        ImGui::SetCursorScreenPos(ImVec2(x, p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##tab", ImVec2(tw, h)) && g_page != i) {     // touch or mouse; the pad uses L1/R1
            g_page = i;
            g_focus_first = true;
        }
        ImGui::PopID();
        text_mid(dl, d, fs, x, cy, sel ? kText : kTextDim, k_page_names[i]);
        if (sel)
            dl->AddRectFilled(ImVec2(x, p.y + h - F * 0.16f), ImVec2(x + tw, p.y + h), kAccent);
        x += tw + F * 1.5f;
    }
    x += F * 0.1f - F * 0.4f;
    draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, G_R1);
    dl->AddLine(ImVec2(p.x, p.y + h), ImVec2(p.x + w, p.y + h), kLine, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + F * 0.2f));
    ImGui::Dummy(ImVec2(w, 0.0f));
}

float footer_height() { return ImGui::GetFontSize() * 3.5f; }

void footer()
{
    float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = ImGui::GetFont(), *d = display_font();
    dl->AddLine(ImVec2(p.x, p.y), ImVec2(p.x + w, p.y), kLine, 1.0f);
    if (!g_help.empty())
        dl->AddText(f, F * 0.95f, ImVec2(p.x + F * 0.85f, p.y + F * 0.35f), kTextSoft, g_help.c_str(), nullptr, w - F * 1.7f);

    // What the buttons do, from the right. Triangle restarts when a change waits for it.
    float cy = p.y + F * 2.75f, gh = F * 0.9f, fs = F * 1.0f, x = p.x + w - F * 0.85f;
    std::string waiting = restart_needed();
    if (custom_music_count() > 0) {      // Touchpad skips to the next song
        const char *t = "TOUCHPAD x2: NEXT SONG";
        x -= text_size(d, fs, t).x;
        text_mid(dl, d, fs, x, cy, kTextSoft, t);
        x -= F * 1.2f;
    }
    struct Legend { Glyph g; const char *what; } legend[] = { { G_L1, "PAGES" }, { G_CIRCLE, g_tw_screen ? "BACK" : "CLOSE" }, { G_CROSS, "SELECT" },
                                                              { G_TRIANGLE, "RESTART" } };
    for (const Legend &l : legend) {
        if (l.g == G_TRIANGLE && (waiting.empty() || g_restart_failed)) continue;
        if (l.g == G_L1 && g_tw_screen) continue;
        x -= text_size(d, fs, l.what).x;
        text_mid(dl, d, fs, x, cy, kTextSoft, l.what);
        x -= F * 0.35f;
        if (l.g == G_L1) {
            float r1 = draw_glyph(dl, ImVec2(-1000, 0), gh, G_R1);   // its width
            x -= r1;
            draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, G_R1);
            x -= F * 0.2f + r1;
            draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, G_L1);
        } else {
            x -= gh;
            draw_glyph(dl, ImVec2(x, cy - gh * 0.5f), gh, l.g);
        }
        x -= F * 1.2f;
    }
    if (!waiting.empty()) {
        // As much as fits beside the legend.
        std::string said = g_restart_failed ? std::string("Close the game and start it again to apply: ") + waiting
                         : ui_ticks() < g_restart_until ? std::string("Press Triangle again to restart now. Play since your last save is lost.")
                         : std::string("Restart to apply: ") + waiting;
        float room = x - (p.x + F * 0.85f) + F * 0.4f;
        if (text_size(f, F * 0.95f, said.c_str()).x > room)
            said = g_restart_failed ? "Close the game and start it again to apply your changes."
                 : ui_ticks() < g_restart_until ? "Press Triangle again to restart now." : "Restart to apply your changes.";
        text_mid(dl, f, F * 0.95f, p.x + F * 0.85f, cy, kAmber, said.c_str());
    } else {
        char ms[200];
        custom_music_status(ms, sizeof ms);
        float room = x - (p.x + F * 0.85f) + F * 0.4f;
        if (text_size(f, F * 0.95f, ms).x > room) snprintf(ms, sizeof ms, "MUSIC  %d SONGS", custom_music_count());
        if (text_size(f, F * 0.95f, ms).x <= room) text_mid(dl, f, F * 0.95f, p.x + F * 0.85f, cy, kTextSoft, ms);
    }
    ImGui::Dummy(ImVec2(w, footer_height() - ImGui::GetStyle().ItemSpacing.y));
}

} // namespace ps5ui

UiResult ui_draw(UiMode, float x, float y, float width, float height)
{
    using namespace ps5ui;
    UiResult result;
    capture_poll_pad();
    if (!ui_capturing()) {
        if (!g_tw_screen && ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) { g_page = (g_page + PAGE_COUNT - 1) % PAGE_COUNT; g_focus_first = true; }
        if (!g_tw_screen && ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false)) { g_page = (g_page + 1) % PAGE_COUNT; g_focus_first = true; }
        // Triangle twice: start the game again, so the changes that need it take effect.
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false) && !g_restart_failed && !restart_needed().empty()) {
            if (ui_ticks() < g_restart_until) {
                commit();
                g_restart_failed = ps5_restart_app() != 0;     // returns only when the system refused
                g_restart_until = 0;
            } else {
                g_restart_until = ui_ticks() + 4000;
            }
        }
    }

    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(ImVec2(width, height));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::Begin("##settings", nullptr, flags);
    if (ImGui::IsWindowAppearing()) {
        g_focus_first = true;
        g_reset_until = 0;
        g_restart_until = 0;
    }
    {
        // The game's red along the top edge.
        ImVec2 wp = ImGui::GetWindowPos();
        float F = ImGui::GetFontSize(), rounding = ImGui::GetStyle().WindowRounding;
        ImGui::GetWindowDrawList()->AddRectFilled(wp, ImVec2(wp.x + width, wp.y + F * 0.14f + rounding * 0.3f), kAccent,
                                                  rounding, ImDrawFlags_RoundCornersTop);
    }
    if (g_tw_screen) towers_header();
    else { header(); tabs(); }

    g_help.clear();
    if (g_focus_first) ImGui::SetNextWindowScroll(ImVec2(0.0f, 0.0f));
    ImGui::BeginChild(g_tw_screen ? "TOWERS" : k_page_names[g_page], ImVec2(0, -footer_height()), ImGuiChildFlags_NavFlattened);
    switch (g_page) {
    case VIDEO: page_video(); break;
    case CONTROLS: page_controls(); break;
    case BUTTONS: page_buttons(); break;
    case TOWERS: page_towers(); break;
    default: page_game(); break;
    }
    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.5f));
    ImGui::EndChild();
    footer();
    ImGui::End();
    if (g_leave_menu) { g_leave_menu = false; result.leave = true; }     // a climb began: the menu closes, the floor starts
    return result;
}
