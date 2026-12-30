// Touch.h - fingers on the screen, the Back button, and the on-screen controls.
#pragma once
#include "Input.h"
#include "TouchLayout.h"
#include <functional>

struct Finger {
    int id = 0; Vector2 start{}, pos{}, delta{}; float age = 0;
    bool down = true, pressed = true, released = false, stale = false; // stale: began on an earlier screen
    int role = -1;                                                     // which control it holds, see Controls
};
namespace Touch {
extern std::vector<Finger> fingers;
void Frame(float dt);                  // once per frame: takes over everything that happened since the last one
void NewScreen();                      // fingers that are still down no longer press anything
bool Back();                           // the Back button or gesture was used
bool Tap(Vector2* at = nullptr);       // a finger was lifted where it touched down
bool Tapped(Rectangle r);              // began and ended inside r
bool Holding(Rectangle r);
}
// Called when the app loses (false) or regains (true) the screen.
extern std::function<void(bool)> gOnFocus;

class Controls {
public:
    enum Id { FIRE, AIM, JUMP, CROUCH, RELOAD, GRENADE, KNIFE, TORCH, USE, PAUSE, POWER, FIRE2, WEAPON, COUNT, STICK, LOOK };
    struct Button { Vector2 c{}; float r = 0; bool held = false, hit = false, on = false, show = true; };
    Button b[COUNT];
    bool openWheel = false;            // this frame: the weapon panel was tapped
    void Layout(int w, int h, float scale, float pad, const TouchLayout& t);
    // prompt: where the "use" text is drawn, or empty. panel: the weapon panel.
    Input Read(float dt, Rectangle prompt, Rectangle panel, float lookScale);
    void Draw(bool labels, bool grenades, bool powers) const;
    enum class EditResult { None, Changed, Done };
    EditResult Edit(TouchLayout& t);   // the screen where controls are dragged into place; draws itself. Call Layout first
    void Reset();                      // new life: nothing toggled
private:
    float s = 1; int W = 0, H = 0; float stickR = 125; Vector2 stickAt{}, knob{}, rest{}; bool stick = false, sprint = false, crouch = false, aim = false; float weaponHeld = -1;
    bool editing = false; int picked = FIRE2; Vector2 grab{}, barAt{-1, -1};
};
