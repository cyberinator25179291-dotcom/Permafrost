#include "../Permafrost.hpp"
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>

using namespace geode::prelude;

namespace {

double nowSeconds() {
    using clk = std::chrono::steady_clock;
    return std::chrono::duration<double>(clk::now().time_since_epoch()).count();
}

void pruneClicks(std::deque<double>& q, double now) {
    while (!q.empty() && now - q.front() > 1.0) {
        q.pop_front();
    }
}

void drawRectBox(CCDrawNode* draw, CCRect const& r, ccColor4F fill, float borderWidth, ccColor4F border) {
    if (r.size.width <= 0.f || r.size.height <= 0.f) return;
    CCPoint verts[4] = {
        {r.origin.x, r.origin.y},
        {r.origin.x + r.size.width, r.origin.y},
        {r.origin.x + r.size.width, r.origin.y + r.size.height},
        {r.origin.x, r.origin.y + r.size.height}
    };
    draw->drawPolygon(verts, 4, fill, borderWidth, border);
}

bool isHazardType(GameObjectType t) {
    return t == GameObjectType::Hazard;
}

bool isSolidType(GameObjectType t) {
    return t == GameObjectType::Solid || t == GameObjectType::Slope || t == GameObjectType::Breakable;
}

bool isPortalOrOrbType(GameObjectType t) {
    switch (t) {
        case GameObjectType::InverseGravityPortal:
        case GameObjectType::NormalGravityPortal:
        case GameObjectType::ShipPortal:
        case GameObjectType::CubePortal:
        case GameObjectType::YellowJumpPad:
        case GameObjectType::PinkJumpPad:
        case GameObjectType::GravityPad:
        case GameObjectType::YellowJumpRing:
        case GameObjectType::PinkJumpRing:
        case GameObjectType::GravityRing:
        case GameObjectType::InverseMirrorPortal:
        case GameObjectType::NormalMirrorPortal:
        case GameObjectType::BallPortal:
        case GameObjectType::RegularSizePortal:
        case GameObjectType::MiniSizePortal:
        case GameObjectType::UfoPortal:
        case GameObjectType::SecretCoin:
        case GameObjectType::DualPortal:
        case GameObjectType::SoloPortal:
        case GameObjectType::WavePortal:
        case GameObjectType::RobotPortal:
        case GameObjectType::TeleportPortal:
        case GameObjectType::GreenRing:
        case GameObjectType::Collectible:
        case GameObjectType::UserCoin:
        case GameObjectType::DropRing:
        case GameObjectType::SpiderPortal:
        case GameObjectType::RedJumpPad:
        case GameObjectType::RedJumpRing:
        case GameObjectType::CustomRing:
        case GameObjectType::DashRing:
        case GameObjectType::GravityDashRing:
        case GameObjectType::SwingPortal:
        case GameObjectType::GravityTogglePortal:
        case GameObjectType::SpiderOrb:
        case GameObjectType::SpiderPad:
            return true;
        default:
            return false;
    }
}

void drawPredictedTrajectory(CCDrawNode* draw, PlayerObject* p, bool holding, ccColor4F col, int steps) {
    if (!draw || !p || !p->isVisible()) return;

    float x = p->getPositionX();
    float y = p->getPositionY();
    float vx = static_cast<float>(p->m_playerSpeed * 5.77f);
    if (vx < 1.5f) vx = 5.77f;
    float vy = static_cast<float>(p->m_yVelocity);
    float gravDir = p->m_isUpsideDown ? 1.f : -1.f;
    float scale = p->m_vehicleSize > 0.f ? p->m_vehicleSize : 1.f;

    CCPoint prev{x, y};
    float dtStep = 1.f / 60.f;

    for (int i = 0; i < steps; ++i) {
        if (p->m_isDart) {
            // Wave moves at crisp 45 deg (or steep mini wave)
            float slope = (scale < 0.8f) ? 2.0f : 1.0f;
            float dir = holding ? -gravDir : gravDir;
            x += vx;
            y += vx * slope * dir;
        } else if (p->m_isShip || p->m_isSwing) {
            float accel = holding ? (-gravDir * 0.48f) : (gravDir * 0.38f);
            vy = std::clamp(vy + accel, -8.5f, 8.5f);
            x += vx;
            y += vy;
        } else if (p->m_isBird) {
            if (holding && i == 0) {
                vy = -gravDir * 7.5f;
            }
            vy += gravDir * 0.45f;
            vy = std::clamp(vy, -12.f, 12.f);
            x += vx;
            y += vy;
        } else if (p->m_isBall) {
            if (holding && i == 0) {
                gravDir = -gravDir;
            }
            vy += gravDir * 0.6f;
            vy = std::clamp(vy, -12.f, 12.f);
            x += vx;
            y += vy;
        } else {
            // Cube / Robot / Spider jump arc
            if (holding && i == 0 && p->m_isOnGround) {
                vy = -gravDir * 11.18f;
            }
            vy += gravDir * 0.958f;
            vy = std::clamp(vy, -15.f, 15.f);
            x += vx;
            y += vy;
        }

        CCPoint next{x, y};
        if (i % 2 == 0) {
            draw->drawSegment(prev, next, 1.1f, col);
        }
        prev = next;
        (void)dtStep;
    }
}

} // namespace

// ═══════════════════════════════════════════════════════════════════════════
// Replay Bot & CPS Hook on GJBaseGameLayer
// ═══════════════════════════════════════════════════════════════════════════

static bool g_botInjecting = false;

class $modify(PermafrostBotLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        auto& st = pf::state();

        // Track CPS on real button presses
        if (down && button == 1) {
            double now = nowSeconds();
            if (isPlayer1) {
                st.p1Clicks.push_back(now);
                pruneClicks(st.p1Clicks, now);
            } else {
                st.p2Clicks.push_back(now);
                pruneClicks(st.p2Clicks, now);
            }
            int total = static_cast<int>(st.p1Clicks.size() + st.p2Clicks.size());
            if (total > st.peakCPS) st.peakCPS = total;
        }

        // Block manual inputs during Playback unless injected by bot
        if (pf::cfg().replayMode == 2 && !g_botInjecting && PlayLayer::get() != nullptr) {
            return;
        }

        // Record inputs in Record mode
        if (pf::cfg().replayMode == 1 && !g_botInjecting && PlayLayer::get() != nullptr) {
            st.replayInputs.push_back({st.replayFrame, button, down, isPlayer1});
        }

        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& st = pf::state();
        if (PlayLayer::get() != nullptr) {
            if (pf::cfg().replayMode == 2) {
                g_botInjecting = true;
                while (st.playbackCursor < st.replayInputs.size() &&
                       st.replayInputs[st.playbackCursor].frame <= st.replayFrame) {
                    auto const& inp = st.replayInputs[st.playbackCursor++];
                    this->handleButton(inp.down, inp.button, inp.player1);
                }
                g_botInjecting = false;
            }
            if (pf::cfg().replayMode != 0) {
                st.replayFrame++;
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};

// ═══════════════════════════════════════════════════════════════════════════
// Hitboxes, StartPos Switcher, Custom HUD Labels, Frame Stepper, Trajectory
// ═══════════════════════════════════════════════════════════════════════════

class $modify(PermafrostPlayLayerSystems, PlayLayer) {
    struct Fields {
        CCDrawNode* m_hitboxNode = nullptr;
        CCDrawNode* m_trajNode = nullptr;
        CCNode* m_hudNode = nullptr;
        CCLabelBMFont* m_hudLabel = nullptr;
        CCDrawNode* m_cheatDot = nullptr;
        CCMenu* m_startPosMenu = nullptr;
        CCLabelBMFont* m_startPosLbl = nullptr;
        CCMenu* m_stepperMenu = nullptr;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        pf::state().startPositions.clear();
        pf::state().currentStartPosIdx = -1;
        pf::state().checkpointFrames.clear();
        pf::state().replayFrame = 0;
        pf::state().playbackCursor = 0;

        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }

        // World-space overlays (Hitboxes + Show Trajectory)
        if (m_objectLayer) {
            auto hb = CCDrawNode::create();
            hb->setZOrder(9999);
            hb->setID("permafrost-hitboxes"_spr);
            m_objectLayer->addChild(hb);
            m_fields->m_hitboxNode = hb;

            auto traj = CCDrawNode::create();
            traj->setZOrder(9998);
            traj->setID("permafrost-trajectory"_spr);
            m_objectLayer->addChild(traj);
            m_fields->m_trajNode = traj;
        }

        // Screen-space Custom HUD Labels
        auto hud = CCNode::create();
        hud->setZOrder(1000);
        hud->setID("permafrost-hud"_spr);
        this->addChild(hud);
        m_fields->m_hudNode = hud;

        auto dot = CCDrawNode::create();
        hud->addChild(dot);
        m_fields->m_cheatDot = dot;

        auto lbl = CCLabelBMFont::create("", "bigFont.fnt");
        lbl->setAlignment(kCCTextAlignmentLeft);
        hud->addChild(lbl);
        m_fields->m_hudLabel = lbl;

        // On-screen Mobile StartPos Switcher overlay
        auto win = CCDirector::get()->getWinSize();
        auto spMenu = CCMenu::create();
        spMenu->setPosition({win.width / 2.f, 22.f});
        spMenu->setZOrder(1001);
        spMenu->setID("permafrost-startpos-menu"_spr);
        spMenu->setVisible(false);
        this->addChild(spMenu);
        m_fields->m_startPosMenu = spMenu;

        auto prevSpr = ButtonSprite::create("<", 20, true, "bigFont.fnt", "GJ_button_04.png", 20.f, 0.5f);
        prevSpr->setScale(0.75f);
        auto prevBtn = CCMenuItemExt::createSpriteExtra(prevSpr, [this](CCMenuItemSpriteExtra*) {
            this->switchStartPos(-1);
        });
        prevBtn->setPosition({-44.f, 0.f});
        spMenu->addChild(prevBtn);

        auto spLbl = CCLabelBMFont::create("0/0", "bigFont.fnt");
        spLbl->setScale(0.42f);
        spLbl->setPosition({0.f, 0.f});
        spMenu->addChild(spLbl);
        m_fields->m_startPosLbl = spLbl;

        auto nextSpr = ButtonSprite::create(">", 20, true, "bigFont.fnt", "GJ_button_04.png", 20.f, 0.5f);
        nextSpr->setScale(0.75f);
        auto nextBtn = CCMenuItemExt::createSpriteExtra(nextSpr, [this](CCMenuItemSpriteExtra*) {
            this->switchStartPos(1);
        });
        nextBtn->setPosition({44.f, 0.f});
        spMenu->addChild(nextBtn);

        // On-screen Mobile Frame Stepper button (+1 Frame)
        auto stepMenu = CCMenu::create();
        stepMenu->setPosition({win.width - 56.f, 52.f});
        stepMenu->setZOrder(1002);
        stepMenu->setID("permafrost-stepper-menu"_spr);
        stepMenu->setVisible(false);
        this->addChild(stepMenu);
        m_fields->m_stepperMenu = stepMenu;

        auto stepSpr = ButtonSprite::create("+1F", 40, true, "bigFont.fnt", "GJ_button_01.png", 24.f, 0.55f);
        stepSpr->setScale(0.85f);
        auto stepBtn = CCMenuItemExt::createSpriteExtra(stepSpr, [](CCMenuItemSpriteExtra*) {
            pf::state().stepperAllowTick = true;
        });
        stepMenu->addChild(stepBtn);

        return true;
    }

    void addObject(GameObject* obj) {
        PlayLayer::addObject(obj);
        if (auto sp = typeinfo_cast<StartPosObject*>(obj)) {
            pf::state().startPositions.push_back(sp);
        }
    }

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        auto& sps = pf::state().startPositions;
        std::sort(sps.begin(), sps.end(), [](StartPosObject* a, StartPosObject* b) {
            return a->getPositionX() < b->getPositionX();
        });
        pf::state().currentStartPosIdx = -1;
        if (m_startPosObject) {
            for (int i = 0; i < static_cast<int>(sps.size()); ++i) {
                if (sps[i] == m_startPosObject) {
                    pf::state().currentStartPosIdx = i;
                    break;
                }
            }
        }
        updateStartPosUI();
    }

    void updateStartPosUI() {
        auto& sps = pf::state().startPositions;
        bool show = pf::cfg().startPosSwitcher && pf::cfg().startPosOverlay && !sps.empty();
        if (m_fields->m_startPosMenu) {
            m_fields->m_startPosMenu->setVisible(show);
            m_fields->m_startPosMenu->setOpacity(static_cast<GLubyte>(pf::cfg().startPosOpacity));
        }
        if (m_fields->m_startPosLbl) {
            int cur = pf::state().currentStartPosIdx + 1;
            m_fields->m_startPosLbl->setString(fmt::format("{}/{}", cur, sps.size()).c_str());
        }
    }

    void switchStartPos(int delta) {
        auto& sps = pf::state().startPositions;
        if (sps.empty()) return;

        int total = static_cast<int>(sps.size()) + 1; // index -1 is normal start
        int cur = pf::state().currentStartPosIdx + 1; // 0..N
        cur = (cur + delta + total) % total;
        pf::state().currentStartPosIdx = cur - 1;

        if (pf::state().currentStartPosIdx < 0) {
            m_startPosObject = nullptr;
            m_isTestMode = false;
        } else {
            m_startPosObject = sps[pf::state().currentStartPosIdx];
            m_isTestMode = true;
            if (pf::cfg().smartStartPos && m_startPosObject && m_startPosObject->m_startSettings) {
                // Ensure start settings are synced cleanly before reset
                m_startPosObject->m_startSettings->m_isFlipped = m_startPosObject->m_startSettings->m_isFlipped;
            }
        }

        updateStartPosUI();
        this->resetLevel();
    }

    CheckpointObject* createCheckpoint() {
        auto cp = PlayLayer::createCheckpoint();
        if (cp && pf::cfg().replayMode == 1) {
            pf::state().checkpointFrames.push_back(pf::state().replayFrame);
        }
        return cp;
    }

    void loadFromCheckpoint(CheckpointObject* cp) {
        PlayLayer::loadFromCheckpoint(cp);
        auto& st = pf::state();
        if (pf::cfg().replayMode == 1 && !st.checkpointFrames.empty()) {
            int cpFrame = st.checkpointFrames.back();
            st.replayFrame = cpFrame;
            while (!st.replayInputs.empty() && st.replayInputs.back().frame >= cpFrame) {
                st.replayInputs.pop_back();
            }
        }
    }

    void resetLevel() {
        auto& st = pf::state();
        if (!m_isPracticeMode || !m_checkpointArray || m_checkpointArray->count() == 0) {
            st.replayFrame = 0;
            st.playbackCursor = 0;
            st.checkpointFrames.clear();
            if (pf::cfg().replayMode == 1) {
                st.replayInputs.clear();
            }
        }
        PlayLayer::resetLevel();
        updateStartPosUI();
    }

    void drawHitboxesOverlay() {
        auto draw = m_fields->m_hitboxNode;
        if (!draw) return;
        draw->clear();

        auto const& c = pf::cfg();
        auto& st = pf::state();
        bool shouldDraw = c.showHitboxes || (c.showHitboxesOnDeath && st.playerDead);
        if (!shouldDraw && !c.hitboxTrail) return;

        float fillA = c.hitboxFillOpacity / 255.f;
        float bw = c.hitboxBorderWidth;

        // Record & draw Hitbox Trail
        if (c.hitboxTrail) {
            if (m_player1 && !st.playerDead) {
                st.hitboxTrail.push_back({m_player1->getObjectRect(), false});
            }
            if (m_gameState.m_isDualMode && m_player2 && !st.playerDead) {
                st.hitboxTrail.push_back({m_player2->getObjectRect(), true});
            }
            while (static_cast<int>(st.hitboxTrail.size()) > c.hitboxTrailLength) {
                st.hitboxTrail.pop_front();
            }
            int idx = 0;
            int n = std::max(1, static_cast<int>(st.hitboxTrail.size()));
            for (auto const& tb : st.hitboxTrail) {
                float frac = static_cast<float>(++idx) / n;
                ccColor4F col = tb.isP2
                    ? ccColor4F{1.f, 0.35f, 0.65f, 0.7f * frac}
                    : ccColor4F{0.35f, 0.9f, 1.f, 0.7f * frac};
                drawRectBox(draw, tb.rect, {col.r, col.g, col.b, fillA * 0.4f * frac}, bw * 0.75f, col);
            }
        }

        if (!shouldDraw) return;

        // Draw active nearby level objects (fast, only visible/active objects)
        if (m_player1) {
            float px = m_player1->getPositionX();
            int count = std::min<int>(m_activeObjectsCount, static_cast<int>(m_activeObjects.size()));
            for (int i = 0; i < count; ++i) {
                auto obj = m_activeObjects[i];
                if (!obj || obj->m_isDecoration) continue;
                if (std::fabs(obj->getPositionX() - px) > 480.f) continue;

                auto rect = obj->getObjectRect();
                if (rect.size.width <= 0.f || rect.size.height <= 0.f) continue;

                if (c.hitboxShowDeathObj && obj == st.lastDeathObj) {
                    drawRectBox(draw, rect, {1.f, 0.95f, 0.1f, fillA * 1.8f}, bw * 1.8f, {1.f, 1.f, 0.2f, 1.f});
                } else if (c.hitboxShowHazards && isHazardType(obj->m_objectType)) {
                    drawRectBox(draw, rect, {1.f, 0.12f, 0.18f, fillA}, bw, {1.f, 0.2f, 0.25f, 0.95f});
                } else if (c.hitboxShowSolids && isSolidType(obj->m_objectType)) {
                    drawRectBox(draw, rect, {0.15f, 0.45f, 1.f, fillA}, bw, {0.25f, 0.65f, 1.f, 0.9f});
                } else if (c.hitboxShowPortals && isPortalOrOrbType(obj->m_objectType)) {
                    drawRectBox(draw, rect, {0.15f, 0.95f, 0.35f, fillA}, bw, {0.25f, 1.f, 0.45f, 0.9f});
                }
            }
        }

        // Draw Player Hitboxes (Outer cyan + inner red damage box)
        if (c.hitboxShowPlayer) {
            auto drawPlayerBox = [&](PlayerObject* p) {
                if (!p || !p->isVisible()) return;
                auto outer = p->getObjectRect();
                drawRectBox(draw, outer, {0.2f, 0.9f, 1.f, fillA}, bw, {0.35f, 0.95f, 1.f, 1.f});
                auto inner = p->getObjectRect(0.25f, 0.25f);
                drawRectBox(draw, inner, {1.f, 0.15f, 0.15f, fillA * 1.4f}, bw, {1.f, 0.25f, 0.25f, 1.f});
            };
            drawPlayerBox(m_player1);
            if (m_gameState.m_isDualMode) drawPlayerBox(m_player2);
        }
    }

    void drawTrajectoryOverlay() {
        auto draw = m_fields->m_trajNode;
        if (!draw) return;
        draw->clear();

        if (!pf::cfg().showTrajectory || pf::state().playerDead) return;

        int steps = std::clamp(pf::cfg().trajectorySteps, 20, 180);
        drawPredictedTrajectory(draw, m_player1, true,  {0.25f, 1.f, 0.45f, 0.85f}, steps);
        drawPredictedTrajectory(draw, m_player1, false, {1.f, 0.3f, 0.35f, 0.85f}, steps);
        if (m_gameState.m_isDualMode && m_player2) {
            drawPredictedTrajectory(draw, m_player2, true,  {0.25f, 0.85f, 1.f, 0.75f}, steps);
            drawPredictedTrajectory(draw, m_player2, false, {1.f, 0.65f, 0.25f, 0.75f}, steps);
        }
    }

    void updateHudLabels() {
        auto hud = m_fields->m_hudNode;
        auto lbl = m_fields->m_hudLabel;
        auto dot = m_fields->m_cheatDot;
        if (!hud || !lbl || !dot) return;

        auto const& c = pf::cfg();
        auto& st = pf::state();

        if (!c.hudEnabled) {
            hud->setVisible(false);
            return;
        }
        hud->setVisible(true);

        std::string text;
        auto addLine = [&](std::string const& s) {
            if (!text.empty()) text += "\n";
            text += s;
        };

        if (c.lblFPS) {
            addLine(fmt::format("FPS: {:.0f}", st.currentFPS));
        }
        if (c.lblCPS) {
            double now = nowSeconds();
            pruneClicks(st.p1Clicks, now);
            pruneClicks(st.p2Clicks, now);
            int curCps = static_cast<int>(st.p1Clicks.size() + st.p2Clicks.size());
            addLine(fmt::format("CPS: {}/{}", curCps, st.peakCPS));
        }
        if (c.lblNoclipAcc && c.noclip) {
            float acc = st.totalFrames > 0
                ? 100.f * (1.f - static_cast<float>(st.hitFrames) / static_cast<float>(st.totalFrames))
                : 100.f;
            addLine(fmt::format("Acc: {:.2f}% ({} hits)", std::clamp(acc, 0.f, 100.f), st.noclipDeaths));
        }
        if (c.lblProgress) {
            int dec = std::clamp(c.percentDecimals, 0, 4);
            addLine(fmt::format("{:.{}f}%", std::clamp(this->getCurrentPercent(), 0.f, 100.f), dec));
        }
        if (c.lblAttempts) {
            addLine(fmt::format("Att: {} (Total {})", st.sessionAttempts, m_level ? m_level->m_attempts.value() : 0));
        }
        if (c.lblBestRun) {
            addLine(fmt::format("Best: {:.0f}% - {:.0f}%", st.bestRunFrom, st.bestRunTo));
        }
        if (c.lblClock) {
            std::time_t t = std::time(nullptr);
            std::tm tmBuf{};
            localtime_r(&t, &tmBuf);
            addLine(fmt::format("{:02d}:{:02d}", tmBuf.tm_hour, tmBuf.tm_min));
        }
        if (c.lblBotStatus && c.replayMode != 0) {
            addLine(fmt::format("Bot: {} F:{}", c.replayMode == 1 ? "REC" : "PLAY", st.replayFrame));
        }
        if (c.lblLevelInfo && m_level) {
            addLine(fmt::format("{} ({})", m_level->m_levelName, m_level->m_levelID.value()));
        }

        auto win = CCDirector::get()->getWinSize();
        bool right = (c.hudPosition == 1 || c.hudPosition == 3);
        bool bottom = (c.hudPosition == 2 || c.hudPosition == 3);

        lbl->setString(text.c_str());
        lbl->setScale(c.hudScale);
        lbl->setOpacity(static_cast<GLubyte>(c.hudOpacity));
        lbl->setAlignment(right ? kCCTextAlignmentRight : kCCTextAlignmentLeft);
        lbl->setAnchorPoint({right ? 1.f : 0.f, bottom ? 0.f : 1.f});

        float padX = 8.f;
        float padY = 8.f;
        float dotOffset = c.lblCheatIndicator ? 12.f : 0.f;
        float lx = right ? (win.width - padX - dotOffset) : (padX + dotOffset);
        float ly = bottom ? padY : (win.height - padY);
        lbl->setPosition({lx, ly});

        // Cheat Indicator Dot
        dot->clear();
        if (c.lblCheatIndicator) {
            ccColor4F col{0.25f, 0.95f, 0.45f, c.hudOpacity / 255.f}; // Green = Legit
            if (pf::isCheating()) {
                col = pf::isSafeModeActive()
                    ? ccColor4F{1.f, 0.85f, 0.25f, c.hudOpacity / 255.f}  // Yellow = Safe Mode
                    : ccColor4F{1.f, 0.25f, 0.25f, c.hudOpacity / 255.f}; // Red = Cheating
            } else if (c.safeMode) {
                col = ccColor4F{1.f, 0.85f, 0.25f, c.hudOpacity / 255.f};
            }
            float dx = right ? (win.width - padX - 4.f) : (padX + 4.f);
            float dy = bottom ? (padY + 6.f) : (win.height - padY - 6.f);
            dot->drawDot({dx, dy}, 3.8f, col);
        }
    }

    void postUpdate(float dt) override {
        PlayLayer::postUpdate(dt);

        // Handle StartPos switch request from Permafrost menu
        if (pf::state().requestSwitchStartPos != 0) {
            int dir = pf::state().requestSwitchStartPos;
            pf::state().requestSwitchStartPos = 0;
            this->switchStartPos(dir);
        }

        if (m_fields->m_stepperMenu) {
            m_fields->m_stepperMenu->setVisible(pf::cfg().frameStepper && !m_isPaused);
        }

        drawHitboxesOverlay();
        drawTrajectoryOverlay();
        updateHudLabels();
    }
};
