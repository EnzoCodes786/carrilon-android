// TouchLayout.h - where the player has put the on-screen controls. Edited in Controls::Edit, stored in settings.ini.
#pragma once
struct TouchLayout {
    static const int N = 13;          // the twelve buttons in the order of Controls::Id, then the stick
    struct Place { bool moved = false; float x = 0, y = 0, size = 1; }; // x, y: centre as a fraction of the screen, used once moved
    Place at[N]; bool fire2 = true;   // fire2: the second trigger is shown
};
inline const char* const kTouchKeys[TouchLayout::N] = {"fire", "aim", "jump", "crouch", "reload", "grenade", "knife", "torch", "use", "pause", "power", "fire2", "stick"};
