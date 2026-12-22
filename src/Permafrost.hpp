#pragma once

#include <Geode/Geode.hpp>
#include <string>
#include <vector>
#include <deque>
#include <functional>

using namespace geode::prelude;

namespace pf {

enum class Category : int {
    Global = 0,
    Player = 1,
    Level = 2,
    Creator = 3,
    Hitboxes = 4,
    StartPos = 5,
    Labels = 6,
    Bot = 7,
    Theme = 8,
    Count = 9
};

const char* categoryName(Category c);

enum class ControlKind {
    Toggle,
    Float,
    Int,
    Choice,
    Action
};

struct HackDef {
    std::string id;
    std::string name;
    std::string desc;
    Category category;
    ControlKind kind;
    bool isCheat = false;

    // Pointers into Config for direct binding
    bool* boolPtr = nullptr;
    float* floatPtr = nullptr;
    int* intPtr = nullptr;

    float minVal = 0.f;
    float maxVal = 1.f;
    float step = 0.1f;
    std::vector<std::string> choices;
    std::function<void()> action;
};

struct ThemePalette {
    std::string name;
    ccColor3B bg;
    ccColor3B panel;
    ccColor3B accent;
    ccColor3B text;
};

struct ReplayInput {
    int frame = 0;
    int button = 1;
    bool down = false;
    bool player1 = true;
};

struct Config {
    // ── Global / Bypass ───────────────────────────────────────────────
    bool speedhackEnabled = false;
    float speedhackValue = 1.0f;
    bool speedhackAudio = true;

    bool safeMode = false;
    bool autoSafeMode = true;
    bool unlockAllIcons = false;
    bool practiceMusicSync = true;
    bool verifyHack = false;
    bool copyHack = false;
    bool mainLevelsBypass = false;
    bool sliderLimitBypass = false;
    bool charLimitBypass = false;
    bool confirmExit = false;
    bool fastMenu = false;
    bool hidePauseMenu = false;
    bool levelEditInPause = false;

    // ── Player ────────────────────────────────────────────────────────
    bool noclip = false;
    bool noclipTint = true;
    bool noclipAccuracy = true;
    int noclipDeathLimit = 0; // 0 = unlimited
    bool instantRespawn = false;
    bool noRespawnFlash = false;
    bool noDeathEffect = false;
    bool jumpHack = false;
    bool autoClicker = false;
    int autoClickerCPS = 10;
    bool freezePlayer = false;
    bool noMirror = false;
    bool forcePlatformer = false;

    bool solidWaveTrail = false;
    bool noWavePulse = false;
    float waveTrailSize = 1.0f;
    bool noWaveTrail = false;
    bool noRegularTrail = false;
    bool alwaysShowTrail = false;
    bool noParticles = false;
    bool noGlow = false;
    bool noRobotSpiderFire = false;
    bool noDashFire = false;
    bool noCameraShake = false;

    // ── Level ─────────────────────────────────────────────────────────
    bool layoutMode = false;
    bool hideAttempts = false;
    bool hideTestmode = false;
    bool hideCheckpoints = false;
    bool accuratePercent = true;
    int percentDecimals = 2;
    bool autoPractice = false;
    bool autoKillEnabled = false;
    float autoKillPercent = 99.0f;
    bool zeroDelayRestart = false;
    bool hidePlayUI = false;
    bool autoClaimCoins = false;

    // ── Creator ───────────────────────────────────────────────────────
    bool objectLimitBypass = false;
    bool scaleHack = false;
    bool freeScrollZoom = false;
    bool smoothEditorTrail = false;
    bool hideEditorGrid = false;
    bool editorWaveTrail = false;

    // ── Hitboxes ──────────────────────────────────────────────────────
    bool showHitboxes = false;
    bool showHitboxesOnDeath = false;
    bool hitboxTrail = false;
    int hitboxTrailLength = 60;
    int hitboxFillOpacity = 45;
    float hitboxBorderWidth = 1.0f;
    bool hitboxShowPlayer = true;
    bool hitboxShowHazards = true;
    bool hitboxShowSolids = true;
    bool hitboxShowPortals = true;
    bool hitboxShowDeathObj = true;

    // ── StartPos ──────────────────────────────────────────────────────
    bool startPosSwitcher = true;
    bool smartStartPos = true;
    bool startPosOverlay = true;
    int startPosOpacity = 180;

    // ── Labels / HUD ──────────────────────────────────────────────────
    bool hudEnabled = true;
    int hudPosition = 0; // 0=Top-Left, 1=Top-Right, 2=Bottom-Left, 3=Bottom-Right
    float hudScale = 0.45f;
    int hudOpacity = 210;
    bool lblCheatIndicator = true;
    bool lblFPS = true;
    bool lblCPS = false;
    bool lblNoclipAcc = true;
    bool lblAttempts = false;
    bool lblBestRun = false;
    bool lblProgress = false;
    bool lblClock = false;
    bool lblBotStatus = true;
    bool lblLevelInfo = false;

    // ── Bot / Frame Stepper / Trajectory ──────────────────────────────
    int replayMode = 0; // 0=Off, 1=Record, 2=Playback
    bool frameStepper = false;
    bool showTrajectory = false;
    int trajectorySteps = 90;

    // ── Menu / Theme ──────────────────────────────────────────────────
    bool floatingButton = true;
    bool hideBtnInLevel = false;
    bool hideBtnInEditor = false;
    int floatingBtnOpacity = 210;
    float floatingBtnScale = 0.85f;
    float floatingBtnX = 36.f;
    float floatingBtnY = 160.f;
    int themeIndex = 0; // 0=Permafrost Ice, 1=Glacier Blue, 2=Aurora Violet, 3=Arctic Mint, 4=Crimson Frost
};

struct RuntimeState {
    // Noclip tracking
    int totalFrames = 0;
    int hitFrames = 0;
    int noclipDeaths = 0;
    bool diedThisFrame = false;
    bool playerDead = false;
    GameObject* lastDeathObj = nullptr;
    float noclipTintAlpha = 0.f;

    // CPS & FPS tracking
    std::deque<double> p1Clicks;
    std::deque<double> p2Clicks;
    int peakCPS = 0;
    float fpsAccum = 0.f;
    int fpsFrames = 0;
    float currentFPS = 60.f;

    // Run tracking
    float runStartPercent = 0.f;
    float bestRunFrom = 0.f;
    float bestRunTo = 0.f;
    int sessionAttempts = 0;

    // StartPos switcher
    std::vector<StartPosObject*> startPositions;
    int currentStartPosIdx = -1; // -1 = normal start

    // Hitbox trail ring buffer
    struct TrailBox {
        CCRect rect;
        bool isP2;
    };
    std::deque<TrailBox> hitboxTrail;

    // Replay bot & frame stepper
    int replayFrame = 0;
    size_t playbackCursor = 0;
    std::vector<ReplayInput> replayInputs;
    std::vector<int> checkpointFrames;
    bool stepperAllowTick = false;

    // Auto clicker accumulator
    float autoClickAccum = 0.f;
    bool autoClickDown = false;

    // Instant complete trigger
    bool requestInstantComplete = false;
    bool requestKillPlayer = false;
    int requestSwitchStartPos = 0; // -1 prev, +1 next
};

Config& cfg();
RuntimeState& state();
std::vector<HackDef> const& hacks();
ThemePalette const& currentTheme();
std::vector<ThemePalette> const& themes();

void initConfig();
void saveConfig();
void resetConfig();

bool isCheating();
bool isSafeModeActive();
std::vector<std::string> getActiveCheatNames();

// Replay persistence
bool saveReplayToFile(std::string const& name);
bool loadReplayFromFile(std::string const& name);
void clearReplay();
std::string activeReplayName();

// UI helpers
void openPermafrostMenu();
void refreshFloatingButton();

} // namespace pf
