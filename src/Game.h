// Game.h - owns every system and switches between menus, missions and cinematics.
#pragma once
#include "Autopilot.h"
#include "LevelManager.h"
#include "Renderer.h"
#include "SaveSystem.h"
#include "TextureFactory.h"
#include "Touch.h"
#include "UIManager.h"

struct LaunchOptions { int testMission = 0, mission = 0, frames = 0, quality = -1, difficulty = 1, w = 0, h = 0; bool bot = false, bench = false, tour = false, validate = false, restore = false, mortal = false, weapons = false; std::string shots, uiDir; float shotEvery = 0, maxTime = 900; };

class Game {
public:
    explicit Game(const LaunchOptions& o) : opt(o), world(audio, fx, weapons) {}
    int Run();
private:
    enum class State { Menu, Missions, Settings, Credits, Confirm, Intro, Play, Reading, Paused, Outro, Debrief, Ending, Shop, Difficulty, Layout };
    LaunchOptions opt; Settings cfg; Profile profile;
    TextureFactory textures; Renderer renderer; Particles fx; AudioManager audio; WeaponLibrary weapons; UIManager ui; World world; Autopilot bot;
    State state = State::Menu, settingsBack = State::Menu, shopBack = State::Menu; bool quit = false; float stateT = 0, fade = 1, fadeFlash = 0, toastT = 0, nameT = -1, saveNoteT = 0, clock = 0; std::string toast, saveNote; int nameItem = -1, reading = -1, newNames = 0, totalNames = 0; Snapshot checkpoint; bool wantCursor = true; std::vector<Shot> shots;
    RenderTexture2D target{}; bool offscreen = false; bool wheelOn = false, wheelOpened = false; float wheelT = 0; Vector2 wheelAim{}; int wheelCat = -1, wheelPick = -1;

    bool Boot(bool hidden); void Shutdown(); void ApplySettings(); void Go(State s); void Cursor(bool visible);
    void LoadMission(int m, const Snapshot* from, bool intro); void LoadMenu(); void BeginPlay(const Snapshot* from);
    void Retry(); int retries = 0, retryAt = -1; // back to the checkpoint after dying, with the retry assist
    void SaveCheckpoint(const char* note); void FinishMission(); void Carry();
    void Frame(float dt); void UpdatePlay(float dt); void DrawWorld(bool first, float dt); void DrawUi(float dt);
    void Commit(); // copies points and powers from the running mission to the profile
    void UpdatePowers(Input& in, float dt); bool powerOn = false; float powerT = 0, snapT = 0; bool wasAim = false;
    Input ReadInput(float dt); void AimAssist(Input& in, float dt); void OnFocus(bool on); void KeepPace(); void LoadingFrame();
    Controls pad; bool loading = false, resumed = false; int loadingMission = 0; double slowSum = 0; int slowN = 0; double paceBefore = 0, paceStart = 0; bool paceFixed = false, halfRate = false; int paceStep = 0, slowRuns = 0, startSave = 0; float startAdapt = 1; void PaceReset(bool all); void SetHalfRate(bool on); static int GuessQuality(); friend void Pump(bool);
    void UpdateWheel(Input& in, float dt); std::vector<Shot> EndingShots(int choice) const;
    int RunTest(); int RunTour(); int RunBench(); int RunWeapons(); void Screenshot(const std::string& name); void RenderOffscreen(bool first, bool hud);
};
