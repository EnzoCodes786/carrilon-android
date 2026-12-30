#include "UIManager.h"
#include "LevelManager.h"
#include "Touch.h"
#include <cstring>

static const Color INK{11, 14, 18, 255}, BONE{232, 224, 208, 255}, DIM{150, 146, 136, 255}, BRONZE{214, 152, 74, 255};
static UIManager* gUi = nullptr;
Font& SignFont() { static Font fb = GetFontDefault(); return gUi ? gUi->body : fb; }

void UIManager::Load() {
    gUi = this;
    std::vector<int> cp; for (int i = 32; i < 256; i++) cp.push_back(i); for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026}) cp.push_back(c);
    auto load = [&](const char* f, int size, bool& own) {
        std::string p = Paths::Asset(std::string("fonts/") + f); Font r{};
        if (Paths::Exists(p)) r = LoadFontEx(p.c_str(), size, cp.data(), (int)cp.size());
        own = r.texture.id > 0 && r.texture.id != GetFontDefault().texture.id && r.glyphCount > 0;
        if (!own) { TraceLog(LOG_WARNING, "UI: font %s missing, using the built-in font", f); return GetFontDefault(); }
        GenTextureMipmaps(&r.texture); SetTextureFilter(r.texture, TEXTURE_FILTER_TRILINEAR); return r;
    };
    title = load("Cinzel.ttf", 120, ownTitle); body = load("BarlowCondensed-Medium.ttf", 72, ownBody);
}
void UIManager::Unload() { if (ownTitle) UnloadFont(title); if (ownBody) UnloadFont(body); if (map.id) UnloadRenderTexture(map); if (navTex.id) UnloadTexture(navTex); map = {}; navTex = {}; gUi = nullptr; }
void UIManager::Begin(int w, int h, bool m, float d) { W = w; H = h; s = std::min(h / 1080.0f, w / 1600.0f); pad = w > h * 1.9f ? w * 0.04f : 0; rowH = 88; mouse = m; dt = d; clock += d; moved = m && !Touch::fingers.empty(); }
void UIManager::Text(Font& f, const char* t, float x, float y, float size, Color c, int al, float sp) {
    size *= s; sp *= s; if (al) { float w = MeasureTextEx(f, t, size, sp).x; x -= al == 1 ? w / 2 : w; }
    DrawTextEx(f, t, {roundf(x), roundf(y)}, size, sp, c);
}
float UIManager::Wrap(Font& f, const std::string& t, float x, float y, float width, float size, Color c, int al, bool draw) {
    std::string line, word; float yy = y; auto flush = [&] { if (draw && !line.empty()) Text(f, line.c_str(), x, yy, size, c, al, 0.6f); yy += size * s * 1.22f; line.clear(); };
    for (size_t i = 0; i <= t.size(); i++) {
        char ch = i < t.size() ? t[i] : ' ';
        if (ch == ' ' || ch == '\n') { std::string tryl = line.empty() ? word : line + " " + word; if (!line.empty() && MeasureTextEx(f, tryl.c_str(), size * s, 0.6f * s).x > width) { flush(); line = word; } else line = tryl; word.clear(); if (ch == '\n') flush(); }
        else word += ch;
    }
    if (!line.empty()) flush();
    return yy - y;
}
bool UIManager::Hover(float x, float y, float w, float h) const { return mouse && Touch::Holding({x, y, w, h}); }
void UIManager::Panel(float x, float y, float w, float h, float a) { DrawRectangleRec({x, y, w, h}, WithAlpha(INK, a)); DrawRectangleRec({x, y, w, 2 * s}, WithAlpha(BRONZE, a)); }
void UIManager::Nav(int n, AudioManager& a) {
    int old = sel; if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN) || IsKeyPressed(KEY_S)) sel++; if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP) || IsKeyPressed(KEY_W)) sel--;
    if (n > 0) sel = (sel % n + n) % n; if (sel != old) a.Play(SFX_UI_MOVE); count = 0;
}
bool UIManager::Item(const char* label, float x, float y, float w, AudioManager& a, bool en, const char* right) {
    int id = count++; float h = rowH * s, ty = y + (rowH - 42) / 2 * s; bool hov = Hover(x, y, w, h); if (hov && moved && sel != id) { sel = id; a.Play(SFX_UI_MOVE); }
    bool on = hov; DrawRectangleRec({x, y, w, h}, WithAlpha(INK, 0.45f)); DrawRectangleRec({x, y + h - 1.5f * s, w, 1.5f * s}, WithAlpha(BRONZE, en ? 0.35f : 0.12f)); if (on) { DrawRectangleGradientH((int)x, (int)y, (int)w, (int)h, WithAlpha(BRONZE, 0.24f), WithAlpha(BRONZE, 0.0f)); DrawRectangleRec({x, y + 9 * s, 3 * s, h - 18 * s}, BRONZE); }
    Color c = !en ? WithAlpha(DIM, 0.45f) : on ? BONE : WithAlpha(BONE, 0.88f); Text(body, label, x + 24 * s, ty, 38, c, 0, 1);
    if (right) Text(body, right, x + w - 24 * s, ty, 36, on ? BRONZE : DIM, 2, 1);
    bool go = mouse && Touch::Tapped({x, y, w, h}); if (go) a.Play(en ? SFX_UI_OK : SFX_DRY, 0.8f);
    return go && en;
}
int UIManager::Adjust(float x, float y, float w) { // the arrows either side of the value; a tap on the name moves on
    Vector2 p; if (!mouse || !Touch::Tapped({x, y, w, rowH * s}) || !Touch::Tap(&p)) return 0; return p.x > x + w * 0.5f && p.x < x + w * 0.76f ? -1 : 1;
}

// ------------------------------------------------------------------ menus
UiAction UIManager::MainMenu(const Profile& p, AudioManager& a) {
    DrawRectangleGradientH(0, 0, (int)(W * 0.62f), H, WithAlpha(INK, 0.9f), WithAlpha(INK, 0));
    float x = 130 * s + pad * 0.6f, y = 64 * s; Text(title, "CARILLON", x, y, 118, BONE, 0, 14); DrawRectangleRec({x + 6 * s, y + 132 * s, 690 * s, 2 * s}, BRONZE);
    Text(body, "Every dusk the bells ring, and the valley forgets who it lost.", x + 6 * s, y + 146 * s, 32, DIM, 0, 1);
    Nav(7, a); y += 222 * s; float w = 560 * s, h = 104 * s; rowH = 92; UiAction r = UiAction::None;
    const char* label = p.snap.valid ? TextFormat("%s", LevelManager::Title(p.snap.mission)) : p.unlocked ? LevelManager::Title(p.unlocked) : nullptr; bool can = p.unlocked > 0;
    if (Item("New Game", x, y, w, a)) r = UiAction::NewGame;
    if (Item("Continue", x, y + h, w, a, can)) r = UiAction::Continue;
    if (can && label) Text(body, label, x + w + 20 * s, y + h + 28 * s, 32, BRONZE, 0, 1);
    if (Item("Mission Select", x, y + 2 * h, w, a, can)) r = UiAction::OpenMissions;
    if (Item("Powers Shop", x, y + 3 * h, w, a, can)) r = UiAction::OpenShop; if (can) Text(body, TextFormat("%d points", p.credits), x + w + 20 * s, y + 3 * h + 28 * s, 32, BRONZE, 0, 1);
    if (Item("Settings", x, y + 4 * h, w, a)) r = UiAction::OpenSettings;
    if (Item("Credits", x, y + 5 * h, w, a)) r = UiAction::OpenCredits;
    if (Item("Exit", x, y + 6 * h, w, a)) r = UiAction::Exit;
    Text(body, "Created by Aryan Qayum", W - 60 * s - pad, H - 118 * s, 36, BONE, 2, 1); Text(body, "Indie developer", W - 60 * s - pad, H - 76 * s, 28, BRONZE, 2, 1);
    return r;
}
UiAction UIManager::MissionSelect(const Profile& p, AudioManager& a, int& m) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.72f)); float x = 90 * s + pad, y = 56 * s; Text(title, "Missions", x, y, 64, BONE, 0, 4); Nav(9, a); y += 116 * s; UiAction r = UiAction::None;
    float w = (W - 2 * x - 40 * s) / 2; rowH = 150;
    for (int i = 1; i <= 8; i++) { bool en = i <= p.unlocked, done = p.completed & (1 << (i - 1)); float xx = x + (i > 4) * (w + 40 * s), yy = y + (i - 1) % 4 * 172 * s; if (Item(TextFormat("%d   %s", i, en ? LevelManager::Title(i) : "Not yet reached"), xx, yy, w, a, en, done ? "Completed" : nullptr)) { m = i; r = UiAction::StartMission; } if (en) Text(body, LevelManager::Place(i), xx + 62 * s, yy + 102 * s, 28, DIM, 0, 0.6f); }
    rowH = 100; if (Item("Back", x, H - 156 * s, 430 * s, a) || Touch::Back()) r = UiAction::Back;
    return r;
}
UiAction UIManager::SettingsMenu(Settings& c, AudioManager& a, bool) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.8f)); float x = 90 * s + pad, y = 56 * s, w = (W - 2 * x - 40 * s) / 2, h = 132 * s; Text(title, "Settings", x, y, 60, BONE, 0, 4); y += 120 * s; Nav(12, a); rowH = 112; UiAction r = UiAction::None; float d; int row = 0;
    auto adj = [&](const char* n, const char* v) { float xx = x + (row > 4) * (w + 40 * s), yy = y + row % 5 * h, mid = yy + rowH * 0.5f * s, u = 12 * s; row++; Item(n, xx, yy, w, a); Text(body, v, xx + w * 0.77f, yy + (rowH - 42) / 2 * s, 36, BRONZE, 1, 1); float l = xx + w * 0.61f, rr = xx + w * 0.94f; DrawTriangle({l - u, mid}, {l + u * 0.6f, mid + u}, {l + u * 0.6f, mid - u}, BONE); DrawTriangle({rr + u, mid}, {rr - u * 0.6f, mid - u}, {rr - u * 0.6f, mid + u}, BONE); return (float)Adjust(xx, yy, w); };
    static const char* ql[] = {"Very low", "Low", "Medium", "High", "Ultra"}; static const char* as[] = {"Off", "Normal", "Strong"}; auto onoff = [](bool b) { return b ? "On" : "Off"; };
    auto pct = [](float v) { return TextFormat("%d%%", (int)roundf(v * 100)); };
    if ((d = adj("Graphics quality", ql[c.quality]))) { c.quality = (c.quality + (int)d + 5) % 5; r = UiAction::SettingsChanged; }
    if ((d = adj("Field of view", TextFormat("%d", (int)c.fov)))) { c.fov = std::clamp(c.fov + d * 5, 60.0f, 110.0f); r = UiAction::SettingsChanged; }
    if ((d = adj("Difficulty", kDifficulty[c.difficulty].name))) { c.difficulty = (c.difficulty + (int)d + 4) % 4; r = UiAction::SettingsChanged; }
    if ((d = adj("Look sensitivity", TextFormat("%.1f", c.sensitivity)))) { c.sensitivity = std::clamp(c.sensitivity + d * 0.1f, 0.1f, 4.0f); r = UiAction::SettingsChanged; }
    if ((d = adj("Invert vertical look", onoff(c.invertY)))) { c.invertY = !c.invertY; r = UiAction::SettingsChanged; }
    if ((d = adj("Aim assist", as[c.aimAssist]))) { c.aimAssist = (c.aimAssist + (int)d + 3) % 3; r = UiAction::SettingsChanged; }
    if ((d = adj("Master volume", pct(c.master)))) { c.master = Sat(c.master + d * 0.05f); r = UiAction::SettingsChanged; }
    if ((d = adj("Music volume", pct(c.music)))) { c.music = Sat(c.music + d * 0.05f); r = UiAction::SettingsChanged; }
    if ((d = adj("Effects volume", pct(c.sfx)))) { c.sfx = Sat(c.sfx + d * 0.05f); r = UiAction::SettingsChanged; }
    if ((d = adj("Subtitles", onoff(c.subtitles)))) { c.subtitles = !c.subtitles; r = UiAction::SettingsChanged; }
    rowH = 100; bool back = Item("Back", x, H - 156 * s, 430 * s, a);
    if (Item("Move the touch controls", x + 470 * s, H - 156 * s, 560 * s, a)) r = UiAction::OpenControls;
    if (back || Touch::Back()) r = UiAction::Back;
    return r;
}
UiAction UIManager::Pause(AudioManager& a, bool canSave, const char* note, int diff, int points) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.66f)); float x = 130 * s + pad, y = 84 * s; Text(title, "Paused", x, y, 72, BONE, 0, 5); Nav(7, a); y += 130 * s; float h = 110 * s, w = 680 * s; rowH = 96; UiAction r = UiAction::None;
    if (Item("Resume", x, y, w, a)) r = UiAction::Resume; if (Item("Restart Checkpoint", x, y + h, w, a)) r = UiAction::Restart; if (Item("Save Game", x, y + 2 * h, w, a, canSave, nullptr)) r = UiAction::SaveGame; if (Item("Powers Shop", x, y + 3 * h, w, a, true, TextFormat("%d points", points))) r = UiAction::OpenShop;
    if (Item("Difficulty", x, y + 4 * h, w, a, true, kDifficulty[std::clamp(diff, 0, 3)].name)) r = UiAction::Difficulty; if (Item("Settings", x, y + 5 * h, w, a)) r = UiAction::OpenSettings; if (Item("Main Menu", x, y + 6 * h, w, a)) r = UiAction::MainMenu;
    if (note && *note) Text(body, note, x + w + 40 * s, y + 2.28f * h, 34, BRONZE, 0, 1); else if (!canSave) Text(body, "You cannot save during a fight.", x + w + 40 * s, y + 2.28f * h, 32, DIM, 0, 1);
    if (Touch::Back()) r = UiAction::Resume;
    return r;
}
UiAction UIManager::Shop(AudioManager& a, int& points, int* owned) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.84f)); float x = 90 * s + pad, y = 48 * s, w = W - 2 * x; Text(title, "Powers", x, y, 64, BONE, 0, 4); Text(body, TextFormat("%d points", points), x + w, y + 14 * s, 48, BRONZE, 2, 1); y += 112 * s; Nav(PW_COUNT + 1, a); rowH = 104; UiAction r = UiAction::None;
    for (int i = 0; i < PW_COUNT; i++) {
        float yy = y + i * 118 * s; bool full = owned[i] >= kMaxPower, can = !full && points >= kPowers[i].cost;
        if (Item(kPowers[i].name, x, yy, w, a, can, full ? "Full" : TextFormat("%d points", kPowers[i].cost))) { points -= kPowers[i].cost; owned[i]++; a.Play(SFX_PICKUP, 0.8f); r = UiAction::Upgrade; }
        Text(body, kPowers[i].text, x + 330 * s, yy + 34 * s, 31, DIM, 0, 0.6f); Text(body, TextFormat("You have %d", owned[i]), x + w - 230 * s, yy + 34 * s, 31, owned[i] ? BONE : WithAlpha(DIM, 0.6f), 2, 0.6f);
    }
    if (Item("Back", x, H - 128 * s, 430 * s, a) || Touch::Back()) r = UiAction::Back; Text(body, "Tap a power to buy it. Use it in a mission with the lightning button.", x + 470 * s, H - 94 * s, 30, DIM, 0, 0.6f);
    return r;
}
int UIManager::ChooseDifficulty(AudioManager& a, int cur) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.8f)); float x = 130 * s + pad, y = 90 * s, w = W - 2 * x; Text(title, "Choose the difficulty", x, y, 64, BONE, 0, 4); y += 150 * s; Nav(5, a); rowH = 124; int r = -1;
    for (int i = 0; i < 4; i++) { float yy = y + i * 144 * s; if (Item(kDifficulty[i].name, x, yy, w, a, true, i == cur ? "Current" : nullptr)) r = i; Text(body, kDifficulty[i].text, x + 330 * s, yy + 42 * s, 34, DIM, 0, 0.6f); }
    rowH = 100; if (Item("Back", x, H - 156 * s, 430 * s, a) || Touch::Back()) r = -2; Text(body, "You can change it at any time in the pause menu.", x + 470 * s, H - 124 * s, 30, DIM, 0, 0.6f);
    return r;
}
bool UIManager::Confirm(AudioManager& a, const char* q, bool& yes) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.7f)); rowH = 100; float w = 860 * s, h = 400 * s, x = (W - w) / 2, y = (H - h) / 2; Panel(x, y, w, h, 0.96f); Wrap(body, q, x + 40 * s, y + 34 * s, w - 80 * s, 32, BONE); Nav(2, a); yes = false;
    if (Item("Cancel", x + 20 * s, y + 146 * s, w - 40 * s, a) || Touch::Back()) return true; if (Item("Start over", x + 20 * s, y + 268 * s, w - 40 * s, a)) { yes = true; return true; } return false;
}
UiAction UIManager::Debrief(Profile& p, AudioManager& a, const World& w, int m, int nn, int total, int& up) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.82f)); float x = 110 * s + pad, y = 40 * s, dw = 1160 * s; rowH = 82; Text(body, TextFormat("Mission %d complete", m), x + 4 * s, y, 30, BRONZE, 0, 1); Text(title, LevelManager::Title(m), x, y + 34 * s, 64, BONE, 0, 4); y += 128 * s;
    int acc = w.shotsFired ? w.shotsHit * 100 / w.shotsFired : 0; Text(body, TextFormat("Time  %d:%02d", (int)w.time / 60, (int)w.time % 60), x + 4 * s, y, 30, BONE, 0, 1); Text(body, TextFormat("Accuracy  %d%%", acc), x + 230 * s, y, 30, BONE, 0, 1); Text(body, TextFormat("Name tags  %d of %d", nn, total), x + 480 * s, y, 30, BONE, 0, 1);
    y += 52 * s; Text(body, TextFormat("Upgrade points: %d", p.points), x + 4 * s, y, 34, p.points ? BRONZE : DIM, 0, 1); y += 60 * s; Nav(UP_COUNT + 2, a); UiAction r = UiAction::None;
    for (int i = 0; i < UP_COUNT; i++) { float yy = y + i * 96 * s; if (Item(kUpgrades[i].name, x, yy, dw, a, p.points > 0 && p.upgrades[i] < 3)) { up = i; r = UiAction::Upgrade; } Text(body, kUpgrades[i].text, x + 330 * s, yy + 24 * s, 30, DIM, 0, 0.6f); for (int k = 0; k < 3; k++) { Rectangle q{x + (1020 + k * 42) * s, yy + 34 * s, 30 * s, 14 * s}; if (k < p.upgrades[i]) DrawRectangleRec(q, BRONZE); else DrawRectangleLinesEx(q, 1.5f * s, WithAlpha(DIM, 0.6f)); } }
    Text(body, TextFormat("%d points for powers", p.credits), W - 60 * s - pad, 50 * s, 36, BRONZE, 2, 1); if (Item("Powers Shop", x + 650 * s, y + ((int)UP_COUNT * 96 + 14) * s, 510 * s, a)) r = UiAction::OpenShop;
    if (Item(m < 8 ? "Next mission" : "Main menu", x, y + ((int)UP_COUNT * 96 + 14) * s, 620 * s, a)) r = UiAction::NextMission;
    return r;
}
UiAction UIManager::Credits(AudioManager& a, float) {
    DrawRectangleRec({0, 0, (float)W, (float)H}, WithAlpha(INK, 0.84f)); float x = 110 * s + pad, y = 50 * s; rowH = 100; Text(title, "Credits", x, y, 64, BONE, 0, 4); y += 130 * s;
    const char* c[][2] = {{"Created by", "Aryan Qayum, indie developer"}, {"Photo-scanned surfaces and props", "Poly Haven and its artists (CC0): every name is in the README"}, {"Characters, vehicles, animation", "Generated in code"}, {"Weapons", "Generated in code; Kestrel 9 and Long Merrow from Poly Haven scans"}, {"Music, voices, effects", "Synthesised in code"}, {"Engine library", "raylib 5.5 by Ramon Santamaria and contributors (zlib licence)"}, {"Typefaces", "Cinzel, The Cinzel Project Authors (SIL OFL 1.1)"}, {"", "Barlow Condensed, The Barlow Project Authors (SIL OFL 1.1)"}};
    for (auto& l : c) { Text(body, l[0], x + 4 * s, y, 34, BRONZE, 0, 1); Text(body, l[1], x + 440 * s, y, 34, BONE, 0, 1); y += 56 * s; }
    Text(body, "For everyone whose name was read aloud.", x + 4 * s, y + 24 * s, 30, DIM, 0, 1); Nav(1, a);
    return Item("Back", x, H - 156 * s, 430 * s, a) || Touch::Back() ? UiAction::Back : UiAction::None;
}
void UIManager::Loading(int m, float t) {
    ClearBackground(INK); { float w = 420 * s, u = 0.5f + 0.5f * sinf(t * 2.2f), bx = 134 * s + pad, by = H - 70 * s; DrawRectangleRec({bx, by, w, 2 * s}, WithAlpha(DIM, 0.4f)); DrawRectangleRec({bx + u * (w - 70 * s), by - 1.5f * s, 70 * s, 5 * s}, BRONZE); } float x = 130 * s + pad, y = H * 0.38f;
    if (m <= 0) { Text(title, "CARILLON", x, y, 90, BONE, 0, 10); Text(body, "A game by Aryan Qayum", x + 4 * s, y + 116 * s, 32, BRONZE, 0, 1); Text(body, "Casting the bells...", x + 4 * s, y + 166 * s, 28, DIM, 0, 1); return; }
    static const char* tip[8] = {"Sappers count from ten. It keeps the hands steady.", "The deep tunnels are the only quiet place in Orsholt.", "Every bell carries the name of the town it was cast for. None carries a person's.", "Ilke writes the names each morning, before she forgets why.", "Provosts look to their officer. Without one, they look for the door.", "The Choir does not retreat. There is nobody left inside to be afraid.", "4,112 people were on the bridge.", "Somebody had to remember why."};
    Text(body, TextFormat("Mission %d", m), x + 4 * s, y, 32, BRONZE, 0, 1); Text(title, LevelManager::Title(m), x, y + 38 * s, 84, BONE, 0, 6); Text(body, LevelManager::Place(m), x + 4 * s, y + 144 * s, 32, DIM, 0, 1); Text(body, tip[m - 1], x + 4 * s, H - 130 * s, 30, DIM, 0, 1);
}

// ------------------------------------------------------------------ overlays
void UIManager::Fade(float a, Color c) { if (a > 0) DrawRectangle(0, 0, W, H, WithAlpha(c, a)); }
void UIManager::TitleCard(const char* sm, const char* big, float a) { Text(body, sm, W / 2.0f, H * 0.40f, 34, WithAlpha(BRONZE, a), 1, 3); Text(title, big, W / 2.0f, H * 0.44f, 92, WithAlpha(BONE, a), 1, 8); }
void UIManager::Cinematic(const char* t, float a, float bars, bool skip) {
    float b = H * 0.11f * bars; DrawRectangleRec({0, 0, (float)W, b}, BLACK); DrawRectangleRec({0, H - b, (float)W, b + 1}, BLACK);
    if (t && *t) { float w = 1100 * s, h = Wrap(body, t, 0, 0, w, 36, BONE, 1, false), y = H - H * 0.11f - h - 34 * s; Wrap(body, t, W / 2.0f + 2 * s, y + 2 * s, w, 36, WithAlpha(BLACK, a * 0.8f), 1); Wrap(body, t, W / 2.0f, y, w, 36, WithAlpha(BONE, a), 1); }
    if (skip) Text(body, "Tap to skip", W - 40 * s - pad, H - 56 * s, 30, WithAlpha(DIM, 0.8f), 2, 0.6f);
}
void UIManager::Death(float t, const char* why) { float a = Smooth((t - 0.6f) / 1.2f); Fade(a * 0.72f, {30, 4, 2, 255}); Text(title, "Forgotten", W / 2.0f, H * 0.4f, 96, WithAlpha(BONE, a), 1, 8); Text(body, why, W / 2.0f, H * 0.53f, 32, WithAlpha(DIM, a), 1, 1); if (t > 1.6f) Text(body, "Tap to return to the last checkpoint", W / 2.0f, H * 0.62f, 30, BRONZE, 1, 1); }
void UIManager::Note(const Interactable& n) {
    Fade(0.55f, INK); float w = 780 * s, tw = w - 130 * s, h = Wrap(body, n.text, 0, 0, tw, 32, INK, 0, false) + 210 * s, x = (W - w) / 2, y = (H - h) / 2; DrawRectangleRec({x + 8 * s, y + 10 * s, w, h}, {0, 0, 0, 120}); DrawRectangleRec({x, y, w, h}, {222, 211, 182, 255}); DrawRectangleRec({x + 40 * s, y + 104 * s, w - 80 * s, 1.5f * s}, {120, 90, 60, 160});
    Text(title, n.title.c_str(), x + 60 * s, y + 44 * s, 40, {52, 40, 32, 255}, 0, 1); Wrap(body, n.text, x + 64 * s, y + 128 * s, tw, 32, {58, 48, 40, 255}); Text(body, "Tap to close", x + w - 44 * s, y + h - 50 * s, 28, {130, 104, 80, 255}, 2, 0.6f);
}
void UIManager::NameToast(const Interactable& n, float t) { float a = Smooth(t * 2) * Smooth((7 - t) * 1.2f), w = 520 * s, h = Wrap(body, n.text, 0, 0, w - 56 * s, 27, BONE, 0, false) + 92 * s, x = 40 * s + pad, y = H * 0.27f; Panel(x, y, w, h, 0.88f * a); Text(title, n.title.c_str(), x + 28 * s, y + 20 * s, 34, WithAlpha(BRONZE, a), 0, 1); Wrap(body, n.text, x + 28 * s, y + 66 * s, w - 56 * s, 27, WithAlpha(BONE, a)); }
void UIManager::Toast(const char* t, float a) { Text(body, t, 44 * s + pad, H * 0.30f, 32, WithAlpha(BRONZE, a), 0, 1); }
