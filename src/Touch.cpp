#include "Touch.h"
#include "UIManager.h"

Font& SignFont(); // the interface font, UIManager.cpp
namespace {
struct Event { int action, id; float x, y; };
std::vector<Event> queue; bool backQueued = false, backNow = false;
}
std::function<void(bool)> gOnFocus;
std::vector<Finger> Touch::fingers;
extern "C" {
// Called from raylib/platforms/rcore_android.c, on the game thread.
void CarillonTouchEvent(int action, int id, float x, float y) { queue.push_back({action, id, x, y}); }
void CarillonBack(void) { backQueued = true; }
void CarillonFocus(int f) { if (!f) queue.push_back({3, 0, 0, 0}); if (gOnFocus) gOnFocus(f != 0); }
}
void Touch::Frame(float dt) {
    std::erase_if(fingers, [](const Finger& f) { return !f.down; });
    for (auto& f : fingers) { f.pressed = f.released = false; f.delta = {}; f.age += dt; }
    for (auto& e : queue) {
        if (e.action == 0) { Finger f; f.id = e.id; f.start = f.pos = {e.x, e.y}; fingers.push_back(f); continue; }
        for (auto& f : fingers) if (f.down && (f.id == e.id || e.action == 3)) {
            if (e.action == 3) { f.down = false; continue; }
            f.delta.x += e.x - f.pos.x; f.delta.y += e.y - f.pos.y; f.pos = {e.x, e.y}; if (e.action == 2) { f.down = false; f.released = true; }
        }
    }
    queue.clear(); backNow = backQueued; backQueued = false;
}
void Touch::NewScreen() { for (auto& f : fingers) { f.stale = true; f.role = -1; } backNow = false; }
bool Touch::Back() { return backNow || IsKeyPressed(KEY_ESCAPE); }
bool Touch::Tap(Vector2* at) { for (auto& f : fingers) if (f.released && !f.stale) { if (at) *at = f.pos; return true; } return false; }
bool Touch::Tapped(Rectangle r) { for (auto& f : fingers) if (f.released && !f.stale && CheckCollisionPointRec(f.start, r) && CheckCollisionPointRec(f.pos, r)) return true; return false; }
bool Touch::Holding(Rectangle r) { for (auto& f : fingers) if ((f.down || f.released) && !f.stale && CheckCollisionPointRec(f.start, r) && CheckCollisionPointRec(f.pos, r)) return true; return false; }

// ------------------------------------------------------------------ on-screen controls
static_assert(TouchLayout::N == Controls::WEAPON + 1);
void Controls::Layout(int w, int h, float scale, float pad, const TouchLayout& t) {
    W = w; H = h; s = scale; float R = w - pad, B = (float)h;
    auto at = [&](Id i, float x, float y, float r) { b[i].c = {R - x * s, B - y * s}; b[i].r = r * s; };
    at(FIRE, 225, 300, 94); at(AIM, 85, 455, 66); at(JUMP, 82, 175, 64); at(CROUCH, 225, 105, 58); at(RELOAD, 372, 160, 56); at(GRENADE, 400, 318, 54); at(KNIFE, 345, 455, 52); at(TORCH, 212, 512, 44); at(USE, 520, 445, 66); at(POWER, 345, 588, 54);
    b[PAUSE].c = {R - 405 * s, 66 * s}; b[PAUSE].r = 42 * s; rest = {pad + 225 * s, B - 235 * s}; stickR = 125 * s;
    b[FIRE2].c = {pad + 112 * s, B - 500 * s}; b[FIRE2].r = 74 * s; b[FIRE2].show = t.fire2;
    for (int i = 0; i < TouchLayout::N; i++) { // the player's own places and sizes, always kept on the screen
        const auto& p = t.at[i]; Vector2& c = i < WEAPON ? b[i].c : rest; float& r = i < WEAPON ? b[i].r : stickR; r *= p.size; if (p.moved) c = {p.x * W, p.y * H};
        c.x = std::clamp(c.x, r, std::max(r, W - r)); c.y = std::clamp(c.y, r, std::max(r, H - r));
    }
}
void Controls::Reset() { crouch = aim = sprint = stick = false; weaponHeld = -1; for (auto& x : b) x.held = x.hit = false; }
Input Controls::Read(float dt, Rectangle prompt, Rectangle panel, float k) {
    Input in; openWheel = false; b[USE].show = prompt.width > 0; for (auto& x : b) x.held = x.hit = false; bool stickNow = false;
    for (auto& f : Touch::fingers) {
        if (f.stale) continue;
        if (f.pressed) {
            float best = 1.18f; for (int i = 0; i < WEAPON; i++) { if (!b[i].show) continue; float d = Vector2Distance(f.start, b[i].c) / b[i].r; if (d < best) { best = d; f.role = i; } }
            if (f.role < 0 && b[USE].show && CheckCollisionPointRec(f.start, prompt)) f.role = USE;
            if (f.role < 0 && CheckCollisionPointRec(f.start, panel)) { f.role = WEAPON; weaponHeld = 0; }
            bool side = rest.x < W * 0.5f ? f.start.x < W * 0.42f : f.start.x > W * 0.58f; // the stick appears under the thumb on its side of the screen
            if (f.role < 0 && (side || Vector2Distance(f.start, rest) < stickR * 1.25f)) { bool taken = false; for (auto& g : Touch::fingers) taken |= &g != &f && g.down && g.role == STICK; if (!taken) { f.role = STICK; float m = stickR * 0.8f; stickAt = {std::clamp(f.start.x, m, W - m), std::clamp(f.start.y, std::min(H * 0.3f, rest.y), H - m)}; } }
            if (f.role < 0) f.role = LOOK;
            if (f.role < COUNT) b[f.role].hit = true;
        }
        if (f.role >= 0 && f.role < COUNT) b[f.role].held = f.down || f.pressed;
        if (f.role == LOOK || f.role == FIRE || f.role == FIRE2 || f.role == AIM) { in.look.x += f.delta.x / s * k; in.look.y += f.delta.y / s * k * 0.8f; } // aiming goes on while a thumb holds the trigger
        if (f.role == WEAPON) { // tap: weapon wheel, hold: look at the weapon
            float was = weaponHeld; weaponHeld += dt; if (was < 0.5f && weaponHeld >= 0.5f) in.inspect = true; if (f.released && weaponHeld < 0.5f) openWheel = true;
        }
        if (f.role == STICK && f.down) {
            stickNow = true; Vector2 v = Vector2Scale(Vector2Subtract(f.pos, stickAt), 1 / stickR); float l = Vector2Length(v); sprint = v.y < -1.25f && fabsf(v.x) < -v.y * 0.8f; if (l > 1) v = Vector2Scale(v, 1 / l); knob = v;
            if (l > 0.14f) { float m = Sat((std::min(l, 1.0f) - 0.14f) / 0.7f) / std::min(l, 1.0f); in.move = {v.x * m, -v.y * m}; }
        }
    }
    stick = stickNow; if (!stick) { sprint = false; knob = {}; }
    if (b[CROUCH].hit) crouch = !crouch; if (b[AIM].hit) aim = !aim; if (b[JUMP].hit) crouch = false;
    const bool fire = b[FIRE].held || b[FIRE2].held; if (fire) sprint = false; // nobody can shoot while running, so the trigger wins
    if (sprint) { crouch = false; aim = false; }
    in.jump = b[JUMP].hit; in.crouch = crouch; in.sprint = sprint; in.fire = fire; in.firePressed = b[FIRE].hit || b[FIRE2].hit; in.aim = aim; in.reload = b[RELOAD].hit; in.use = b[USE].held; in.usePressed = b[USE].hit; in.grenade = b[GRENADE].hit; in.melee = b[KNIFE].hit; in.torch = b[TORCH].hit;
    b[CROUCH].on = crouch; b[AIM].on = aim; return in;
}
void Controls::Draw(bool labels, bool grenades, bool powers) const {
    const Color ink{11, 14, 18, 255}, bone{232, 224, 208, 255}, bronze{214, 152, 74, 255}; Font& font = SignFont();
    { // stick
        Vector2 c = stick ? stickAt : rest; float a = stick ? 0.75f : 0.4f, R = stickR, z = stickR / 125; DrawCircleV(c, R, WithAlpha(ink, 0.22f)); DrawRing(c, R - 3 * s, R, 0, 360, 64, WithAlpha(bone, a * 0.7f));
        DrawTriangle({c.x, c.y - R - 34 * s}, {c.x - 15 * s, c.y - R - 14 * s}, {c.x + 15 * s, c.y - R - 14 * s}, WithAlpha(sprint ? bronze : bone, sprint ? 1 : a * 0.6f)); // push past the rim to run
        Vector2 k{c.x + knob.x * R * 0.62f, c.y + knob.y * R * 0.62f}; DrawCircleV(k, 52 * z, WithAlpha(ink, 0.4f)); DrawCircleV(k, 48 * z, WithAlpha(sprint ? bronze : bone, a * 0.75f));
    }
    static const char* name[] = {"FIRE", "AIM", "JUMP", "CROUCH", "RELOAD", "GRENADE", "KNIFE", "LIGHT", "USE", "", "POWERS", "FIRE 2"};
    for (int i = 0; i < WEAPON; i++) {
        const Button& q = b[i]; if ((!q.show && !editing) || q.r <= 0) continue; bool act = q.held || q.on; float x = q.c.x, y = q.c.y, u = q.r / 60, dim = i == GRENADE && !grenades ? 0.35f : i == POWER && !powers ? 0.6f : i == FIRE2 && !q.show ? 0.3f : 1.0f; Color c = WithAlpha(act ? ink : i == USE ? bronze : bone, 0.92f * dim), bg = act ? WithAlpha(bronze, 0.8f) : WithAlpha(ink, 0.42f * dim);
        DrawCircleV(q.c, q.r, bg); DrawRing(q.c, q.r - 2.5f * s, q.r, 0, 360, 48, WithAlpha(i == FIRE || i == FIRE2 || i == USE || i == POWER ? bronze : bone, (act ? 1.0f : 0.55f) * dim));
        auto line = [&](float x0, float y0, float x1, float y1, float w) { DrawLineEx({x + x0 * u, y + y0 * u}, {x + x1 * u, y + y1 * u}, w * u, c); };
        auto tri = [&](float ax, float ay, float bx, float by, float cx, float cy) { DrawTriangle({x + ax * u, y + ay * u}, {x + bx * u, y + by * u}, {x + cx * u, y + cy * u}, c); }; // counter-clockwise on screen
        auto box = [&](float ax, float ay, float w, float h) { DrawRectangleRec({x + ax * u, y + ay * u, w * u, h * u}, c); };
        switch (i) {
        case FIRE: case FIRE2: box(-8, -8, 16, 27); DrawCircleSector({x, y - 8 * u}, 8 * u, 180, 360, 16, c); tri(0, -26, -7, -11, 7, -11); box(-10, 21, 20, 5); break;
        case AIM: DrawRing(q.c, 17 * u, 21 * u, 0, 360, 32, c); line(-31, 0, -11, 0, 4); line(11, 0, 31, 0, 4); line(0, -31, 0, -11, 4); line(0, 11, 0, 31, 4); DrawCircleV(q.c, 3 * u, c); break;
        case JUMP: line(-22, 4, 0, -18, 7); line(22, 4, 0, -18, 7); line(-22, 24, 0, 2, 7); line(22, 24, 0, 2, 7); break;
        case CROUCH: line(-22, -10, 0, 12, 7); line(22, -10, 0, 12, 7); box(-24, 20, 48, 6); break;
        case RELOAD: DrawRing(q.c, 17 * u, 23 * u, -50, 220, 32, c); tri(24, -28, 4, -20, 22, -8); break;
        case GRENADE: DrawEllipse((int)x, (int)(y + 6 * u), 15 * u, 19 * u, c); box(-6, -22, 12, 9); DrawRing({x + 13 * u, y - 17 * u}, 5 * u, 8 * u, 0, 360, 16, c); break;
        case KNIFE: line(-20, 20, -8, 8, 10); line(-14, 2, -2, 14, 5); tri(24, -26, -8, -2, 2, 8); break;
        case TORCH: box(-24, -6, 22, 12); tri(-2, -6, -2, 6, 8, 11); tri(-2, -6, 8, 11, 8, -11); line(14, -9, 27, -16, 4); line(15, 0, 29, 0, 4); line(14, 9, 27, 16, 4); break;
        case POWER: tri(7, -30, -17, 5, 3, 5); tri(-7, 30, 17, -5, -3, -5); break; // a lightning bolt
        case PAUSE: box(-15, -18, 10, 36); box(5, -18, 10, 36); break;
        }
        float size = i == USE ? 40 * s : 21 * s; if (i == USE || ((labels || i == POWER) && *name[i])) { Vector2 m = MeasureTextEx(font, name[i], size, s); Vector2 p{x - m.x / 2, i == USE ? y - m.y / 2 : y + q.r + 1 * s}; if (i != USE) DrawTextEx(font, name[i], {p.x + 1.5f * s, p.y + 1.5f * s}, size, s, WithAlpha(BLACK, 0.8f)); DrawTextEx(font, name[i], p, size, s, i == USE ? c : bone); }
    }
}

// ------------------------------------------------------------------ the layout editor
Controls::EditResult Controls::Edit(TouchLayout& t) {
    static const char* title[] = {"Fire", "Aim", "Jump", "Crouch", "Reload", "Grenade", "Knife", "Light", "Use", "Pause", "Powers", "Second fire", "Movement stick"};
    const Color ink{11, 14, 18, 255}, bone{232, 224, 208, 255}, dimc{150, 146, 136, 255}, bronze{214, 152, 74, 255}, alert{222, 74, 52, 255}; Font& font = SignFont(); EditResult res = EditResult::None;
    b[USE].show = true; auto centre = [&](int i) { return i < WEAPON ? b[i].c : rest; }; auto radius = [&](int i) { return i < WEAPON ? b[i].r : stickR; };
    // The tool bar goes where it covers no control. It stays put while a finger is down.
    const float bw = 124 * s, gap = 10 * s, w = 5 * bw + 6 * gap, h = 214 * s; auto hits = [&](Rectangle r) { int n = 0; for (int i = 0; i < TouchLayout::N; i++) n += CheckCollisionCircleRec(centre(i), radius(i), r); return n; };
    if (barAt.x < 0 || Touch::fingers.empty()) {
        int best = 99; const Vector2 now = barAt; auto attempt = [&](Vector2 p) { p.x = std::clamp(p.x, 0.0f, W - w); p.y = std::clamp(p.y, 0.0f, H - h); int n = hits({p.x, p.y, w, h}); if (n < best) { best = n; barAt = p; } };
        if (now.x >= 0) attempt(now); for (float y : {0.36f, 0.2f, 0.55f, 0.04f, 0.75f}) for (float x : {0.5f, 0.35f, 0.65f}) attempt({W * x - w / 2, H * y});
    }
    const Rectangle bar{barAt.x, barAt.y, w, h}; auto cell = [&](int i) { return Rectangle{bar.x + gap + i * (bw + gap), bar.y + h - 100 * s, bw, 90 * s}; };
    bool dragging = false;
    for (auto& f : Touch::fingers) {
        if (f.stale) continue;
        if (f.pressed && !CheckCollisionPointRec(f.start, bar) && std::none_of(Touch::fingers.begin(), Touch::fingers.end(), [&](const Finger& g) { return &g != &f && g.role >= 0; })) {
            float best = 1.3f; for (int i = 0; i < TouchLayout::N; i++) { float d = Vector2Distance(f.start, centre(i)) / radius(i); if (d < best) { best = d; f.role = i; } }
            if (f.role >= 0) { picked = f.role; grab = Vector2Subtract(centre(picked), f.start); }
        }
        if (f.role < 0) continue;
        dragging = f.down; auto& p = t.at[f.role]; float r = radius(f.role);
        if (p.moved || Vector2Distance(f.pos, f.start) > 6 * s) { // a tap only selects
            Vector2 c{std::clamp(f.pos.x + grab.x, r, std::max(r, W - r)), std::clamp(f.pos.y + grab.y, r, std::max(r, H - r))}; p.moved = true; p.x = c.x / W; p.y = c.y / H; (f.role < WEAPON ? b[f.role].c : rest) = c;
        }
        if (f.released) { res = EditResult::Changed; f.role = -1; }
    }
    auto& p = t.at[picked];
    if (Touch::Tapped(cell(0)) && p.size > 0.61f) { p.size = std::max(0.6f, p.size - 0.1f); res = EditResult::Changed; }
    if (Touch::Tapped(cell(1)) && p.size < 1.79f) { p.size = std::min(1.8f, p.size + 0.1f); res = EditResult::Changed; }
    if (Touch::Tapped(cell(2))) { t.fire2 = !t.fire2; res = EditResult::Changed; }
    if (Touch::Tapped(cell(3))) { t = TouchLayout{}; res = EditResult::Changed; }
    if (Touch::Tapped(cell(4)) || Touch::Back()) res = EditResult::Done;

    auto text = [&](const char* q, float x, float y, float size, Color c, bool mid) { size *= s; if (mid) x -= MeasureTextEx(font, q, size, s).x / 2; DrawTextEx(font, q, {x, y}, size, s, c); };
    DrawRectangle(0, 0, W, H, WithAlpha(ink, 0.45f));
    { Rectangle g{W / 2.0f - 250 * s, H - 154 * s, 480 * s, 150 * s}; DrawRectangleRounded(g, 0.12f, 6, WithAlpha(ink, 0.5f)); text("Weapon panel", g.x + g.width / 2, g.y + 58 * s, 30, dimc, true); } // fixed, shown so that nothing is put on top of it
    editing = true; Draw(true, true, true); editing = false;
    for (int i = 0; i < TouchLayout::N; i++) for (int j = 0; j < i; j++) if (Vector2Distance(centre(i), centre(j)) < (radius(i) + radius(j)) * 0.92f) for (int k : {i, j}) DrawRing(centre(k), radius(k), radius(k) + 5 * s, 0, 360, 48, alert);
    DrawRing(centre(picked), radius(picked) + 7 * s, radius(picked) + 12 * s, 0, 360, 64, bronze);
    const float a = dragging ? 0.35f : 1; DrawRectangleRec(bar, WithAlpha(ink, 0.88f * a)); DrawRectangleRec({bar.x, bar.y, w, 2 * s}, WithAlpha(bronze, a));
    text(TextFormat("%s   %d%%", title[picked], (int)roundf(t.at[picked].size * 100)), bar.x + 18 * s, bar.y + 12 * s, 40, WithAlpha(bone, a), false); text("Drag any control to move it. Red rings overlap.", bar.x + 18 * s, bar.y + 62 * s, 28, WithAlpha(dimc, a), false);
    const char* label[] = {"Smaller", "Bigger", t.fire2 ? "Fire 2: On" : "Fire 2: Off", "Reset all", "Done"};
    for (int i = 0; i < 5; i++) { Rectangle r = cell(i); bool on = Touch::Holding(r); DrawRectangleRec(r, WithAlpha(on || i == 4 ? bronze : bone, (on ? 0.7f : i == 4 ? 0.4f : 0.13f) * a)); text(label[i], r.x + r.width / 2, r.y + 29 * s, 30, WithAlpha(bone, a), true); }
    return res;
}
