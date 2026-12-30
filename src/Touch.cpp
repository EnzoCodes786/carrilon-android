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
static const float kStickR = 125;
void Controls::Layout(int w, int h, float scale, float pad) {
    W = w; H = h; s = scale; float R = w - pad, B = (float)h;
    auto at = [&](Id i, float x, float y, float r) { b[i].c = {R - x * s, B - y * s}; b[i].r = r * s; };
    at(FIRE, 225, 300, 94); at(AIM, 85, 455, 66); at(JUMP, 82, 175, 64); at(CROUCH, 225, 105, 58); at(RELOAD, 372, 160, 56); at(GRENADE, 400, 318, 54); at(KNIFE, 345, 455, 52); at(TORCH, 212, 512, 44); at(USE, 520, 445, 66); at(POWER, 345, 588, 54);
    b[PAUSE].c = {R - 405 * s, 66 * s}; b[PAUSE].r = 42 * s; rest = {pad + 225 * s, B - 235 * s};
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
            if (f.role < 0 && f.start.x < W * 0.42f) { bool taken = false; for (auto& g : Touch::fingers) taken |= &g != &f && g.down && g.role == STICK; if (!taken) { f.role = STICK; stickAt = {std::max(f.start.x, kStickR * 0.8f * s), std::clamp(f.start.y, H * 0.3f, H - kStickR * 0.8f * s)}; } }
            if (f.role < 0) f.role = LOOK;
            if (f.role < COUNT) b[f.role].hit = true;
        }
        if (f.role >= 0 && f.role < COUNT) b[f.role].held = f.down || f.pressed;
        if (f.role == LOOK || f.role == FIRE || f.role == AIM) { in.look.x += f.delta.x / s * k; in.look.y += f.delta.y / s * k * 0.8f; } // aiming goes on while a thumb holds the trigger
        if (f.role == WEAPON) { // tap: weapon wheel, hold: look at the weapon
            float was = weaponHeld; weaponHeld += dt; if (was < 0.5f && weaponHeld >= 0.5f) in.inspect = true; if (f.released && weaponHeld < 0.5f) openWheel = true;
        }
        if (f.role == STICK && f.down) {
            stickNow = true; Vector2 v = Vector2Scale(Vector2Subtract(f.pos, stickAt), 1 / (kStickR * s)); float l = Vector2Length(v); sprint = v.y < -1.25f && fabsf(v.x) < -v.y * 0.8f; if (l > 1) v = Vector2Scale(v, 1 / l); knob = v;
            if (l > 0.14f) { float m = Sat((std::min(l, 1.0f) - 0.14f) / 0.7f) / std::min(l, 1.0f); in.move = {v.x * m, -v.y * m}; }
        }
    }
    stick = stickNow; if (!stick) { sprint = false; knob = {}; }
    if (b[CROUCH].hit) crouch = !crouch; if (b[AIM].hit) aim = !aim; if (b[JUMP].hit) crouch = false;
    if (b[FIRE].held) sprint = false; // nobody can shoot while running, so the trigger wins
    if (sprint) { crouch = false; aim = false; }
    in.jump = b[JUMP].hit; in.crouch = crouch; in.sprint = sprint; in.fire = b[FIRE].held; in.firePressed = b[FIRE].hit; in.aim = aim; in.reload = b[RELOAD].hit; in.use = b[USE].held; in.usePressed = b[USE].hit; in.grenade = b[GRENADE].hit; in.melee = b[KNIFE].hit; in.torch = b[TORCH].hit;
    b[CROUCH].on = crouch; b[AIM].on = aim; return in;
}
void Controls::Draw(bool labels, bool grenades, bool powers) const {
    const Color ink{11, 14, 18, 255}, bone{232, 224, 208, 255}, bronze{214, 152, 74, 255}; Font& font = SignFont();
    { // stick
        Vector2 c = stick ? stickAt : rest; float a = stick ? 0.75f : 0.4f, R = kStickR * s; DrawCircleV(c, R, WithAlpha(ink, 0.22f)); DrawRing(c, R - 3 * s, R, 0, 360, 64, WithAlpha(bone, a * 0.7f));
        DrawTriangle({c.x, c.y - R - 34 * s}, {c.x - 15 * s, c.y - R - 14 * s}, {c.x + 15 * s, c.y - R - 14 * s}, WithAlpha(sprint ? bronze : bone, sprint ? 1 : a * 0.6f)); // push past the rim to run
        Vector2 k{c.x + knob.x * R * 0.62f, c.y + knob.y * R * 0.62f}; DrawCircleV(k, 52 * s, WithAlpha(ink, 0.4f)); DrawCircleV(k, 48 * s, WithAlpha(sprint ? bronze : bone, a * 0.75f));
    }
    static const char* name[] = {"FIRE", "AIM", "JUMP", "CROUCH", "RELOAD", "GRENADE", "KNIFE", "LIGHT", "USE", "", "POWERS"};
    for (int i = 0; i < WEAPON; i++) {
        const Button& q = b[i]; if (!q.show || q.r <= 0) continue; bool act = q.held || q.on; float x = q.c.x, y = q.c.y, u = q.r / 60, dim = i == GRENADE && !grenades ? 0.35f : i == POWER && !powers ? 0.6f : 1.0f; Color c = WithAlpha(act ? ink : i == USE ? bronze : bone, 0.92f * dim), bg = act ? WithAlpha(bronze, 0.8f) : WithAlpha(ink, 0.42f * dim);
        DrawCircleV(q.c, q.r, bg); DrawRing(q.c, q.r - 2.5f * s, q.r, 0, 360, 48, WithAlpha(i == FIRE || i == USE || i == POWER ? bronze : bone, (act ? 1.0f : 0.55f) * dim));
        auto line = [&](float x0, float y0, float x1, float y1, float w) { DrawLineEx({x + x0 * u, y + y0 * u}, {x + x1 * u, y + y1 * u}, w * u, c); };
        auto tri = [&](float ax, float ay, float bx, float by, float cx, float cy) { DrawTriangle({x + ax * u, y + ay * u}, {x + bx * u, y + by * u}, {x + cx * u, y + cy * u}, c); }; // counter-clockwise on screen
        auto box = [&](float ax, float ay, float w, float h) { DrawRectangleRec({x + ax * u, y + ay * u, w * u, h * u}, c); };
        switch (i) {
        case FIRE: box(-8, -8, 16, 27); DrawCircleSector({x, y - 8 * u}, 8 * u, 180, 360, 16, c); tri(0, -26, -7, -11, 7, -11); box(-10, 21, 20, 5); break;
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
