// SaveSystem.h - settings, campaign progress and mission snapshots as readable key=value files.
#pragma once
#include "MissionManager.h"
#include "Player.h"
#include "Powers.h"
#include "TouchLayout.h"

struct Settings {
    int width = 1920, height = 1080; bool fullscreen = false, vsync = true, invertY = false, subtitles = true;
    int aimAssist = 1;                    // 0 off, 1 normal, 2 strong
    int quality = 2, difficulty = 1;      // quality: 0 very low, 1 low, 2 medium, 3 high, 4 ultra; difficulty: see kDifficulty
    float sensitivity = 1, fov = 80, master = 0.8f, music = 0.7f, sfx = 0.9f;
    TouchLayout touch;
};
struct Profile {
    int unlocked = 0;                     // highest mission available, 0 = no campaign yet
    int completed = 0;                    // bit per mission
    int credits = 0, powers[PW_COUNT]{1};  // earned points and the powers bought with them; one drone to start with
    int points = 0, namesSpent = 0, ending = 0;  // ending: bit 0 silence, bit 1 ring
    int upgrades[UP_COUNT]{};
    Arsenal::Slot slot[W_COUNT];          // loadout carried into the next mission
    int weapon = 0;
    std::set<int> names;                  // mission * 1000 + item index
    Snapshot snap;
};
class SaveSystem {
public:
    static bool Load(Profile& p);         // falls back to the previous save when the file is damaged
    static bool Save(const Profile& p);
    static void Load(Settings& s);
    static bool Save(const Settings& s);
};
