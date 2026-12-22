#include "Permafrost.hpp"
#include <Geode/utils/file.hpp>
#include <cmath>
#include <algorithm>

namespace pf {

static Config g_cfg;
static RuntimeState g_state;
static std::vector<HackDef> g_hacks;
static bool g_hacksBuilt = false;

static const std::vector<ThemePalette> g_themes = {
    {"Permafrost Ice", {10, 18, 30}, {18, 32, 52}, {90, 225, 255}, {232, 248, 255}},
    {"Glacier Blue",   {10, 14, 28}, {20, 28, 54}, {70, 150, 255}, {230, 240, 255}},
    {"Aurora Violet",  {16, 12, 28}, {30, 22, 52}, {175, 115, 255}, {242, 232, 255}},
    {"Arctic Mint",    {10, 24, 24}, {18, 42, 40}, {75, 245, 200}, {228, 255, 246}},
    {"Crimson Frost",  {24, 10, 16}, {44, 18, 28}, {255, 95, 125}, {255, 232, 238}},
};

const char* categoryName(Category c) {
    switch (c) {
        case Category::Global:   return "Global";
        case Category::Player:   return "Player";
        case Category::Level:    return "Level";
        case Category::Creator:  return "Creator";
        case Category::Hitboxes: return "Hitboxes";
        case Category::StartPos: return "StartPos";
        case Category::Labels:   return "Labels";
        case Category::Bot:      return "Bot";
        case Category::Theme:    return "Theme";
        default:                 return "Other";
    }
}

Config& cfg() { return g_cfg; }
RuntimeState& state() { return g_state; }
std::vector<ThemePalette> const& themes() { return g_themes; }

ThemePalette const& currentTheme() {
    int idx = std::clamp(g_cfg.themeIndex, 0, static_cast<int>(g_themes.size()) - 1);
    return g_themes[idx];
}

static void buildHacks() {
    if (g_hacksBuilt) return;
    g_hacksBuilt = true;

    auto addToggle = [](std::string id, std::string name, std::string desc, Category cat, bool* ptr, bool cheat = false) {
        HackDef h;
        h.id = std::move(id);
        h.name = std::move(name);
        h.desc = std::move(desc);
        h.category = cat;
        h.kind = ControlKind::Toggle;
        h.isCheat = cheat;
        h.boolPtr = ptr;
        g_hacks.push_back(std::move(h));
    };

    auto addFloat = [](std::string id, std::string name, std::string desc, Category cat, float* ptr, float mn, float mx, float step, bool cheat = false) {
        HackDef h;
        h.id = std::move(id);
        h.name = std::move(name);
        h.desc = std::move(desc);
        h.category = cat;
        h.kind = ControlKind::Float;
        h.isCheat = cheat;
        h.floatPtr = ptr;
        h.minVal = mn;
        h.maxVal = mx;
        h.step = step;
        g_hacks.push_back(std::move(h));
    };

    auto addInt = [](std::string id, std::string name, std::string desc, Category cat, int* ptr, int mn, int mx, int step, bool cheat = false) {
        HackDef h;
        h.id = std::move(id);
        h.name = std::move(name);
        h.desc = std::move(desc);
        h.category = cat;
        h.kind = ControlKind::Int;
        h.isCheat = cheat;
        h.intPtr = ptr;
        h.minVal = static_cast<float>(mn);
        h.maxVal = static_cast<float>(mx);
        h.step = static_cast<float>(step);
        g_hacks.push_back(std::move(h));
    };

    auto addChoice = [](std::string id, std::string name, std::string desc, Category cat, int* ptr, std::vector<std::string> choices, bool cheat = false) {
        HackDef h;
        h.id = std::move(id);
        h.name = std::move(name);
        h.desc = std::move(desc);
        h.category = cat;
        h.kind = ControlKind::Choice;
        h.isCheat = cheat;
        h.intPtr = ptr;
        h.choices = std::move(choices);
        g_hacks.push_back(std::move(h));
    };

    auto addAction = [](std::string id, std::string name, std::string desc, Category cat, std::function<void()> fn) {
        HackDef h;
        h.id = std::move(id);
        h.name = std::move(name);
        h.desc = std::move(desc);
        h.category = cat;
        h.kind = ControlKind::Action;
        h.action = std::move(fn);
        g_hacks.push_back(std::move(h));
    };

    // ── Global / Bypass ───────────────────────────────────────────────
    addToggle("speedhack", "Speedhack", "Scale game simulation speed (0.05x to 10.0x).", Category::Global, &g_cfg.speedhackEnabled, true);
    addFloat("speedhack-val", "Speedhack Speed", "Game speed multiplier.", Category::Global, &g_cfg.speedhackValue, 0.05f, 10.0f, 0.05f);
    addToggle("speedhack-audio", "Speedhack Audio Pitch", "Sync background music pitch with speedhack.", Category::Global, &g_cfg.speedhackAudio);
    addToggle("safe-mode", "Safe Mode", "Prevents level completion & progress saving.", Category::Global, &g_cfg.safeMode);
    addToggle("auto-safe-mode", "Auto Safe Mode", "Automatically enables Safe Mode whenever a cheat is active.", Category::Global, &g_cfg.autoSafeMode);
    addToggle("unlock-all", "Unlock All Icons & Colors", "Unlocks every icon, color, and glow in the garage.", Category::Global, &g_cfg.unlockAllIcons);
    addToggle("practice-music", "Practice Music Sync", "Plays the level's actual song in Practice Mode.", Category::Global, &g_cfg.practiceMusicSync);
    addToggle("verify-hack", "Verify Bypass", "Allows uploading unverified levels.", Category::Global, &g_cfg.verifyHack);
    addToggle("copy-hack", "Copy Hack", "Allows copying any online level without a password.", Category::Global, &g_cfg.copyHack);
    addToggle("main-levels", "Main Levels Bypass", "Unlocks locked main RobTop levels (Clubstep, ToE 2, Deadlocked).", Category::Global, &g_cfg.mainLevelsBypass);
    addToggle("slider-limit", "Slider Limit Bypass", "Allows dragging sliders beyond normal bounds.", Category::Global, &g_cfg.sliderLimitBypass);
    addToggle("char-limit", "Character Limit Bypass", "Removes character limits in text inputs.", Category::Global, &g_cfg.charLimitBypass);
    addToggle("confirm-exit", "Confirm Level Exit", "Asks before quitting a level from the Pause Menu.", Category::Global, &g_cfg.confirmExit);
    addToggle("fast-menu", "Fast Menu", "Removes popup open/close bounce animations.", Category::Global, &g_cfg.fastMenu);
    addToggle("hide-pause", "Hide Pause Menu", "Hides pause menu UI elements so you can view the level clearly.", Category::Global, &g_cfg.hidePauseMenu);
    addToggle("level-edit", "Level Edit in Pause", "Enables the Editor button in the Pause Menu for any level.", Category::Global, &g_cfg.levelEditInPause);
    addAction("instant-complete", "Instant Complete Level", "Immediately triggers level completion (respects Safe Mode).", Category::Global, []() {
        g_state.requestInstantComplete = true;
    });

    // ── Player ────────────────────────────────────────────────────────
    addToggle("noclip", "Noclip", "Prevents the player from dying to hazards.", Category::Player, &g_cfg.noclip, true);
    addToggle("noclip-tint", "Noclip Tint on Hit", "Flashes a soft red screen tint when colliding during Noclip.", Category::Player, &g_cfg.noclipTint);
    addToggle("noclip-acc", "Noclip Accuracy Tracking", "Tracks survival accuracy percentage and noclip deaths.", Category::Player, &g_cfg.noclipAccuracy);
    addInt("noclip-limit", "Noclip Death Limit", "Auto-kill if noclip hits exceed this count (0 = off).", Category::Player, &g_cfg.noclipDeathLimit, 0, 100, 1);
    addToggle("instant-respawn", "Instant Respawn", "Skips the death delay and respawns immediately.", Category::Player, &g_cfg.instantRespawn);
    addToggle("no-respawn-flash", "No Respawn Flash", "Removes the white flash circle when respawning.", Category::Player, &g_cfg.noRespawnFlash);
    addToggle("no-death-effect", "No Death Effect", "Removes the explosion effect on player death.", Category::Player, &g_cfg.noDeathEffect);
    addToggle("jump-hack", "Jump Hack", "Allows jumping infinitely in mid-air.", Category::Player, &g_cfg.jumpHack, true);
    addToggle("auto-clicker", "Auto Clicker", "Automatically clicks at the configured CPS.", Category::Player, &g_cfg.autoClicker, true);
    addInt("auto-clicker-cps", "Auto Clicker CPS", "Clicks per second when Auto Clicker is enabled.", Category::Player, &g_cfg.autoClickerCPS, 1, 60, 1);
    addToggle("freeze-player", "Freeze Player", "Freezes player movement in place.", Category::Player, &g_cfg.freezePlayer, true);
    addToggle("no-mirror", "No Mirror Portal", "Disables the horizontal screen flip from mirror portals.", Category::Player, &g_cfg.noMirror, true);
    addToggle("force-plat", "Force Platformer", "Forces Platformer mode controls on classic levels.", Category::Player, &g_cfg.forcePlatformer, true);
    addToggle("solid-wave", "Solid Wave Trail", "Renders wave trail solid without additive white overlap.", Category::Player, &g_cfg.solidWaveTrail);
    addToggle("no-wave-pulse", "No Wave Pulse", "Disables wave trail music beat pulsing.", Category::Player, &g_cfg.noWavePulse);
    addFloat("wave-size", "Wave Trail Size", "Multiplier for wave trail thickness.", Category::Player, &g_cfg.waveTrailSize, 0.2f, 3.0f, 0.1f);
    addToggle("no-wave-trail", "No Wave Trail", "Completely hides the wave trail.", Category::Player, &g_cfg.noWaveTrail);
    addToggle("no-trail", "No Regular Trail", "Hides the standard motion streak trail.", Category::Player, &g_cfg.noRegularTrail);
    addToggle("always-trail", "Always Show Trail", "Keeps the regular trail visible at all times.", Category::Player, &g_cfg.alwaysShowTrail);
    addToggle("no-particles", "No Player Particles", "Disables player drag/ground/ship particles.", Category::Player, &g_cfg.noParticles);
    addToggle("no-glow", "No Icon Glow", "Hides the player icon's glow outline.", Category::Player, &g_cfg.noGlow);
    addToggle("no-robot-fire", "No Robot/Spider Fire", "Hides robot boost and spider dash flames.", Category::Player, &g_cfg.noRobotSpiderFire);
    addToggle("no-dash-fire", "No Dash Fire", "Hides dash orb flame sprites.", Category::Player, &g_cfg.noDashFire);
    addToggle("no-shake", "No Camera Shake", "Disables camera shake triggers.", Category::Player, &g_cfg.noCameraShake);
    addAction("suicide", "Suicide (Kill Player)", "Kills the player immediately.", Category::Player, []() {
        g_state.requestKillPlayer = true;
    });

    // ── Level ─────────────────────────────────────────────────────────
    addToggle("layout-mode", "Layout Mode", "Hides level decorations and sets clean high-contrast gameplay visuals.", Category::Level, &g_cfg.layoutMode, true);
    addToggle("hide-attempts", "Hide Attempts", "Hides the 'Attempt X' text in-level.", Category::Level, &g_cfg.hideAttempts);
    addToggle("hide-testmode", "Hide Testmode", "Hides the 'Testmode' label when starting from a StartPos.", Category::Level, &g_cfg.hideTestmode);
    addToggle("hide-checkpoints", "Hide Checkpoints", "Hides practice mode checkpoint gems.", Category::Level, &g_cfg.hideCheckpoints);
    addToggle("accurate-pct", "Accurate Percentage", "Shows decimal precision on the level progress bar.", Category::Level, &g_cfg.accuratePercent);
    addInt("pct-decimals", "Percentage Decimals", "Number of decimal places for Accurate Percentage.", Category::Level, &g_cfg.percentDecimals, 0, 4, 1);
    addToggle("auto-practice", "Auto Practice Mode", "Automatically enables Practice Mode when entering a level.", Category::Level, &g_cfg.autoPractice);
    addToggle("auto-kill", "Auto Kill at %", "Automatically kills the player upon reaching target percentage.", Category::Level, &g_cfg.autoKillEnabled);
    addFloat("auto-kill-pct", "Auto Kill Target %", "Target percentage for Auto Kill.", Category::Level, &g_cfg.autoKillPercent, 1.0f, 100.0f, 1.0f);
    addToggle("zero-delay-restart", "Zero Delay Restart", "Restarts immediately with minimal transition delay.", Category::Level, &g_cfg.zeroDelayRestart);
    addToggle("hide-play-ui", "Hide In-Game UI", "Hides the progress bar, percentage, and pause button during gameplay.", Category::Level, &g_cfg.hidePlayUI);
    addToggle("auto-coins", "Auto Claim Coins", "Automatically collects coins in the level (cheat).", Category::Level, &g_cfg.autoClaimCoins, true);

    // ── Creator ───────────────────────────────────────────────────────
    addToggle("obj-limit", "Object Limit Bypass", "Bypasses the editor object count limit.", Category::Creator, &g_cfg.objectLimitBypass);
    addToggle("scale-hack", "Scale Hack", "Removes scale limits in the Level Editor.", Category::Creator, &g_cfg.scaleHack);
    addToggle("free-scroll", "Free Scroll & Zoom", "Unlocks editor camera zoom and scroll bounds.", Category::Creator, &g_cfg.freeScrollZoom);
    addToggle("smooth-editor-trail", "Smooth Editor Trail", "Keeps editor playtest trail smooth and continuous.", Category::Creator, &g_cfg.smoothEditorTrail);
    addToggle("hide-grid", "Hide Editor Grid", "Hides the background grid lines in the Level Editor.", Category::Creator, &g_cfg.hideEditorGrid);
    addToggle("editor-wave-trail", "Editor Wave Trail", "Shows the wave trail while playtesting in the editor.", Category::Creator, &g_cfg.editorWaveTrail);

    // ── Hitboxes ──────────────────────────────────────────────────────
    addToggle("show-hitboxes", "Show Hitboxes", "Displays live object and player hitboxes in-level.", Category::Hitboxes, &g_cfg.showHitboxes, true);
    addToggle("hitboxes-on-death", "Show Hitboxes on Death", "Displays hitboxes only after you die (legit practice tool).", Category::Hitboxes, &g_cfg.showHitboxesOnDeath);
    addToggle("hitbox-trail", "Hitbox Trail", "Draws a trail of your player's previous hitboxes.", Category::Hitboxes, &g_cfg.hitboxTrail, true);
    addInt("hitbox-trail-len", "Hitbox Trail Length", "Number of frames stored in Hitbox Trail.", Category::Hitboxes, &g_cfg.hitboxTrailLength, 10, 300, 10);
    addInt("hitbox-fill", "Hitbox Fill Opacity", "Interior fill opacity for hitboxes (0 = outline only).", Category::Hitboxes, &g_cfg.hitboxFillOpacity, 0, 200, 15);
    addFloat("hitbox-border", "Hitbox Border Width", "Stroke thickness of hitbox outlines.", Category::Hitboxes, &g_cfg.hitboxBorderWidth, 0.5f, 3.0f, 0.25f);
    addToggle("hb-player", "Show Player Hitbox", "Draw player outer & inner (damage) hitboxes.", Category::Hitboxes, &g_cfg.hitboxShowPlayer);
    addToggle("hb-hazards", "Show Hazards (Red)", "Draw spikes, saws, and hazard hitboxes.", Category::Hitboxes, &g_cfg.hitboxShowHazards);
    addToggle("hb-solids", "Show Solids (Blue)", "Draw solid block and slope hitboxes.", Category::Hitboxes, &g_cfg.hitboxShowSolids);
    addToggle("hb-portals", "Show Portals/Orbs (Green)", "Draw portals, pads, orbs, and coin hitboxes.", Category::Hitboxes, &g_cfg.hitboxShowPortals);
    addToggle("hb-death-obj", "Highlight Death Object", "Highlights the exact object that killed you in bright yellow.", Category::Hitboxes, &g_cfg.hitboxShowDeathObj);

    // ── StartPos ──────────────────────────────────────────────────────
    addToggle("startpos-switcher", "StartPos Switcher", "Allows switching between all StartPos objects in a level.", Category::StartPos, &g_cfg.startPosSwitcher);
    addToggle("smart-startpos", "Smart StartPos", "Syncs gamemode, speed, size, and dual when switching StartPos.", Category::StartPos, &g_cfg.smartStartPos);
    addToggle("startpos-overlay", "On-Screen Mobile Arrows", "Shows compact < 1/N > StartPos switcher arrows on screen.", Category::StartPos, &g_cfg.startPosOverlay);
    addInt("startpos-opacity", "StartPos Overlay Opacity", "Opacity of the on-screen StartPos arrows.", Category::StartPos, &g_cfg.startPosOpacity, 40, 255, 15);
    addAction("sp-prev", "Previous StartPos", "Switch to the previous StartPos in the current level.", Category::StartPos, []() {
        g_state.requestSwitchStartPos = -1;
    });
    addAction("sp-next", "Next StartPos", "Switch to the next StartPos in the current level.", Category::StartPos, []() {
        g_state.requestSwitchStartPos = 1;
    });

    // ── Labels (HUD) ──────────────────────────────────────────────────
    addToggle("hud-enabled", "Enable HUD Labels", "Master switch for Permafrost on-screen HUD labels.", Category::Labels, &g_cfg.hudEnabled);
    addChoice("hud-pos", "HUD Corner", "Screen corner where HUD labels are anchored.", Category::Labels, &g_cfg.hudPosition,
              {"Top-Left", "Top-Right", "Bottom-Left", "Bottom-Right"});
    addFloat("hud-scale", "HUD Text Scale", "Size of HUD labels.", Category::Labels, &g_cfg.hudScale, 0.25f, 0.9f, 0.05f);
    addInt("hud-opacity", "HUD Opacity", "Transparency of HUD labels.", Category::Labels, &g_cfg.hudOpacity, 40, 255, 15);
    addToggle("lbl-cheat", "Cheat Indicator", "Shows green (legit), yellow (safe mode), or red (cheating) status.", Category::Labels, &g_cfg.lblCheatIndicator);
    addToggle("lbl-fps", "FPS Counter", "Shows live frames per second.", Category::Labels, &g_cfg.lblFPS);
    addToggle("lbl-cps", "CPS Counter", "Shows P1/P2 clicks per second and peak CPS.", Category::Labels, &g_cfg.lblCPS);
    addToggle("lbl-noclip", "Noclip Accuracy", "Shows Noclip accuracy % and hits when Noclip is active.", Category::Labels, &g_cfg.lblNoclipAcc);
    addToggle("lbl-attempts", "Attempts Label", "Shows session and total attempt count.", Category::Labels, &g_cfg.lblAttempts);
    addToggle("lbl-bestrun", "Best Run Label", "Shows your best run (From X% - Y%).", Category::Labels, &g_cfg.lblBestRun);
    addToggle("lbl-progress", "Progress % Label", "Shows accurate percentage in the HUD.", Category::Labels, &g_cfg.lblProgress);
    addToggle("lbl-clock", "Real-Time Clock", "Shows current local time (HH:MM).", Category::Labels, &g_cfg.lblClock);
    addToggle("lbl-bot", "Replay Bot Status", "Shows Record / Playback frame counter when Bot is active.", Category::Labels, &g_cfg.lblBotStatus);
    addToggle("lbl-lvlinfo", "Level Info", "Shows current level name and ID.", Category::Labels, &g_cfg.lblLevelInfo);

    // ── Bot / Frame Stepper / Trajectory ──────────────────────────────
    addChoice("replay-mode", "Replay Bot Mode", "Off, Record inputs (with checkpoint rollback), or Playback saved macro.", Category::Bot, &g_cfg.replayMode,
              {"Off", "Record", "Playback"}, true);
    addToggle("frame-stepper", "Frame Stepper", "Pauses simulation and shows an on-screen +1 Frame step button.", Category::Bot, &g_cfg.frameStepper, true);
    addToggle("show-trajectory", "Show Trajectory", "Draws predicted hold (green) & release (red) paths ahead of the player.", Category::Bot, &g_cfg.showTrajectory, true);
    addInt("traj-steps", "Trajectory Length", "Number of simulation steps predicted ahead.", Category::Bot, &g_cfg.trajectorySteps, 20, 180, 10);
    addAction("replay-save", "Save Replay (.pfr)", "Saves the current recorded macro for this level to disk.", Category::Bot, []() {
        auto name = activeReplayName();
        if (saveReplayToFile(name)) {
            Notification::create(fmt::format("Saved replay '{}' ({} inputs)", name, g_state.replayInputs.size()), NotificationIcon::Success)->show();
        } else {
            Notification::create("Nothing to save or failed to write replay", NotificationIcon::Error)->show();
        }
    });
    addAction("replay-load", "Load Replay (.pfr)", "Loads the saved macro for the current level.", Category::Bot, []() {
        auto name = activeReplayName();
        if (loadReplayFromFile(name)) {
            Notification::create(fmt::format("Loaded replay '{}' ({} inputs)", name, g_state.replayInputs.size()), NotificationIcon::Success)->show();
        } else {
            Notification::create(fmt::format("No saved replay found for '{}'", name), NotificationIcon::Warning)->show();
        }
    });
    addAction("replay-clear", "Clear Replay Buffer", "Clears all recorded inputs from memory.", Category::Bot, []() {
        clearReplay();
        Notification::create("Cleared replay buffer", NotificationIcon::Info)->show();
    });

    // ── Menu / Theme ──────────────────────────────────────────────────
    addChoice("theme", "Permafrost Theme", "Switch the menu accent & frost palette.", Category::Theme, &g_cfg.themeIndex,
              {"Permafrost Ice", "Glacier Blue", "Aurora Violet", "Arctic Mint", "Crimson Frost"});
    addToggle("float-btn", "Floating Menu Button", "Show the draggable Permafrost snowflake button on screen.", Category::Theme, &g_cfg.floatingButton);
    addToggle("hide-btn-level", "Hide Button In-Level", "Automatically hides the floating button while playing a level.", Category::Theme, &g_cfg.hideBtnInLevel);
    addToggle("hide-btn-editor", "Hide Button In-Editor", "Automatically hides the floating button in the Level Editor.", Category::Theme, &g_cfg.hideBtnInEditor);
    addInt("float-opacity", "Button Opacity", "Opacity of the floating Permafrost button.", Category::Theme, &g_cfg.floatingBtnOpacity, 40, 255, 15);
    addFloat("float-scale", "Button Scale", "Size of the floating Permafrost button.", Category::Theme, &g_cfg.floatingBtnScale, 0.5f, 1.4f, 0.05f);
    addAction("reset-all", "Reset All Settings", "Resets every Permafrost setting back to defaults.", Category::Theme, []() {
        resetConfig();
        refreshFloatingButton();
        Notification::create("Permafrost settings reset to defaults", NotificationIcon::Info)->show();
    });
}

std::vector<HackDef> const& hacks() {
    buildHacks();
    return g_hacks;
}

bool isCheating() {
    if (g_cfg.noclip || g_cfg.jumpHack || g_cfg.autoClicker || g_cfg.freezePlayer ||
        g_cfg.noMirror || g_cfg.forcePlatformer || g_cfg.layoutMode || g_cfg.autoClaimCoins ||
        g_cfg.showHitboxes || g_cfg.hitboxTrail || g_cfg.frameStepper || g_cfg.showTrajectory ||
        g_cfg.replayMode == 2) {
        return true;
    }
    if (g_cfg.speedhackEnabled && std::fabs(g_cfg.speedhackValue - 1.0f) > 0.001f) {
        return true;
    }
    return false;
}

bool isSafeModeActive() {
    return g_cfg.safeMode || (g_cfg.autoSafeMode && isCheating());
}

std::vector<std::string> getActiveCheatNames() {
    std::vector<std::string> names;
    for (auto const& h : hacks()) {
        if (!h.isCheat) continue;
        if (h.kind == ControlKind::Toggle && h.boolPtr && *h.boolPtr) {
            names.push_back(h.name);
        } else if (h.id == "replay-mode" && g_cfg.replayMode == 2) {
            names.push_back("Replay Playback");
        }
    }
    return names;
}

void initConfig() {
    buildHacks();
    auto mod = Mod::get();
    for (auto const& h : g_hacks) {
        if (h.kind == ControlKind::Toggle && h.boolPtr) {
            *h.boolPtr = mod->getSavedValue<bool>("pf." + h.id, *h.boolPtr);
        } else if (h.kind == ControlKind::Float && h.floatPtr) {
            *h.floatPtr = mod->getSavedValue<float>("pf." + h.id, *h.floatPtr);
        } else if ((h.kind == ControlKind::Int || h.kind == ControlKind::Choice) && h.intPtr) {
            *h.intPtr = static_cast<int>(mod->getSavedValue<int64_t>("pf." + h.id, *h.intPtr));
        }
    }
    g_cfg.floatingBtnX = mod->getSavedValue<float>("pf.btn-x", g_cfg.floatingBtnX);
    g_cfg.floatingBtnY = mod->getSavedValue<float>("pf.btn-y", g_cfg.floatingBtnY);
}

void saveConfig() {
    buildHacks();
    auto mod = Mod::get();
    for (auto const& h : g_hacks) {
        if (h.kind == ControlKind::Toggle && h.boolPtr) {
            mod->setSavedValue("pf." + h.id, *h.boolPtr);
        } else if (h.kind == ControlKind::Float && h.floatPtr) {
            mod->setSavedValue("pf." + h.id, *h.floatPtr);
        } else if ((h.kind == ControlKind::Int || h.kind == ControlKind::Choice) && h.intPtr) {
            mod->setSavedValue("pf." + h.id, static_cast<int64_t>(*h.intPtr));
        }
    }
    mod->setSavedValue("pf.btn-x", g_cfg.floatingBtnX);
    mod->setSavedValue("pf.btn-y", g_cfg.floatingBtnY);
}

void resetConfig() {
    g_cfg = Config{};
    saveConfig();
}

std::string activeReplayName() {
    if (auto pl = PlayLayer::get(); pl && pl->m_level) {
        std::string safeName;
        for (char c : pl->m_level->m_levelName) {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
                safeName.push_back(c);
            } else if (c == ' ') {
                safeName.push_back('_');
            }
        }
        if (safeName.empty()) safeName = "level";
        return fmt::format("{}_{}", safeName, pl->m_level->m_levelID.value());
    }
    return "default_macro";
}

bool saveReplayToFile(std::string const& name) {
    if (g_state.replayInputs.empty()) return false;

    auto dir = Mod::get()->getSaveDir() / "replays";
    (void)utils::file::createDirectoryAll(dir);
    auto path = dir / (name + ".pfr");

    matjson::Value arr = matjson::Value::array();
    for (auto const& inp : g_state.replayInputs) {
        arr.push(matjson::makeObject({
            {"f", inp.frame},
            {"b", inp.button},
            {"d", inp.down},
            {"p1", inp.player1}
        }));
    }
    matjson::Value root = matjson::makeObject({
        {"format", "permafrost-replay-v1"},
        {"name", name},
        {"inputs", arr}
    });

    return utils::file::writeString(path, root.dump(matjson::NO_INDENTATION)).isOk();
}

bool loadReplayFromFile(std::string const& name) {
    auto path = Mod::get()->getSaveDir() / "replays" / (name + ".pfr");
    auto res = utils::file::readJson(path);
    if (!res) return false;

    auto const& root = res.unwrap();
    if (!root.contains("inputs") || !root["inputs"].isArray()) return false;

    g_state.replayInputs.clear();
    g_state.playbackCursor = 0;
    for (auto const& item : root["inputs"]) {
        ReplayInput inp;
        inp.frame = static_cast<int>(item["f"].asInt().unwrapOr(0));
        inp.button = static_cast<int>(item["b"].asInt().unwrapOr(1));
        inp.down = item["d"].asBool().unwrapOr(false);
        inp.player1 = item["p1"].asBool().unwrapOr(true);
        g_state.replayInputs.push_back(inp);
    }
    return !g_state.replayInputs.empty();
}

void clearReplay() {
    g_state.replayInputs.clear();
    g_state.checkpointFrames.clear();
    g_state.playbackCursor = 0;
    g_state.replayFrame = 0;
}

} // namespace pf
