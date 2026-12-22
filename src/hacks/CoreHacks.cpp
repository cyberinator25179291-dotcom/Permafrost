#include "../Permafrost.hpp"
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelPage.hpp>
#include <Geode/modify/CCTextInputNode.hpp>
#include <Geode/modify/SliderTouchLogic.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/DrawGridLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/fmod/fmod.hpp>
#include <cmath>
#include <algorithm>

using namespace geode::prelude;

// ═══════════════════════════════════════════════════════════════════════════
// Speedhack + Audio Pitch + FPS Counter
// ═══════════════════════════════════════════════════════════════════════════

class $modify(PermafrostScheduler, CCScheduler) {
    void update(float dt) {
        // Track real FPS
        auto& st = pf::state();
        st.fpsAccum += dt;
        st.fpsFrames++;
        if (st.fpsAccum >= 0.25f) {
            st.currentFPS = st.fpsFrames / st.fpsAccum;
            st.fpsAccum = 0.f;
            st.fpsFrames = 0;
        }

        // Frame Stepper pauses gameplay dt unless user tapped +1 Frame
        if (pf::cfg().frameStepper && PlayLayer::get() != nullptr) {
            auto pl = PlayLayer::get();
            bool inActiveRun = pl && !pl->m_isPaused;
            if (inActiveRun) {
                if (st.stepperAllowTick) {
                    st.stepperAllowTick = false;
                    CCScheduler::update(1.f / 60.f);
                } else {
                    // Only tick UI/overlay without advancing game world
                    CCScheduler::update(0.f);
                }
                return;
            }
        }

        float mult = pf::cfg().speedhackEnabled ? std::clamp(pf::cfg().speedhackValue, 0.05f, 10.0f) : 1.0f;

        if (auto fmod = FMODAudioEngine::sharedEngine()) {
            if (fmod->m_backgroundMusicChannel) {
                float targetPitch = (pf::cfg().speedhackEnabled && pf::cfg().speedhackAudio) ? mult : 1.0f;
                fmod->m_backgroundMusicChannel->setPitch(targetPitch);
            }
        }

        CCScheduler::update(dt * mult);
    }
};

// ═══════════════════════════════════════════════════════════════════════════
// Global Bypasses: Unlock All, Practice Music, Fast Menu, Main Levels,
// Verify Hack, Copy Hack, Char Limit, Slider Limit, Safe Mode
// ═══════════════════════════════════════════════════════════════════════════

class $modify(PermafrostGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (pf::cfg().unlockAllIcons) return true;
        return GameManager::isIconUnlocked(id, type);
    }

    bool isColorUnlocked(int id, UnlockType type) {
        if (pf::cfg().unlockAllIcons) return true;
        return GameManager::isColorUnlocked(id, type);
    }

    bool getGameVariable(char const* key) {
        if (pf::cfg().fastMenu && key && std::string_view(key) == "0168") {
            return true;
        }
        return GameManager::getGameVariable(key);
    }
};

class $modify(PermafrostGameStatsManager, GameStatsManager) {
    bool isItemUnlocked(UnlockType type, int id) {
        if (pf::cfg().practiceMusicSync && type == UnlockType::GJItem && id == 17) {
            return true;
        }
        if (pf::cfg().unlockAllIcons) {
            return true;
        }
        return GameStatsManager::isItemUnlocked(type, id);
    }
};

class $modify(PermafrostGameLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (pf::isSafeModeActive()) {
            return;
        }
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};

class $modify(PermafrostEditLevelLayer, EditLevelLayer) {
    bool init(GJGameLevel* level) {
        if (pf::cfg().verifyHack && level) {
            level->m_isVerified = true;
            level->m_isVerifiedRaw = true;
        }
        return EditLevelLayer::init(level);
    }

    void onShare(CCObject* sender) {
        if (pf::cfg().verifyHack && m_level) {
            m_level->m_isVerified = true;
            m_level->m_isVerifiedRaw = true;
        }
        EditLevelLayer::onShare(sender);
    }
};

class $modify(PermafrostLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (pf::cfg().copyHack && level) {
            level->m_password = 1;
        }
        return LevelInfoLayer::init(level, challenge);
    }
};

class $modify(PermafrostLevelPage, LevelPage) {
    void updateDynamicPage(GJGameLevel* level) {
        if (pf::cfg().mainLevelsBypass && level && level->m_requiredCoins > 0) {
            level->m_requiredCoins = 0;
        }
        LevelPage::updateDynamicPage(level);
    }
};

class $modify(PermafrostTextInputNode, CCTextInputNode) {
    void updateLabel(std::string text) {
        if (pf::cfg().charLimitBypass) {
            m_maxLabelLength = 99999;
        }
        CCTextInputNode::updateLabel(text);
    }
};

class $modify(PermafrostSliderTouchLogic, SliderTouchLogic) {
    void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
        if (!pf::cfg().sliderLimitBypass) {
            SliderTouchLogic::ccTouchMoved(touch, event);
            return;
        }
        // Allow free slider movement without clamping
        auto pos = this->convertTouchToNodeSpace(touch);
        if (m_thumb && m_length > 0.f) {
            float val = (pos.x + m_length / 2.f) / m_length;
            m_thumb->setValue(val);
            if (m_slider) {
                m_slider->updateBar();
            }
        }
    }
};

// ═══════════════════════════════════════════════════════════════════════════
// Player, Level & Visual Hacks
// ═══════════════════════════════════════════════════════════════════════════

class $modify(PermafrostHardStreak, HardStreak) {
    void updateStroke(float dt) {
        auto const& c = pf::cfg();
        if (c.noWaveTrail) {
            this->setVisible(false);
            return;
        }
        this->setVisible(true);

        bool origSolid = m_isSolid;
        ccBlendFunc origBlend = this->getBlendFunc();
        float origSize = m_waveSize;
        float origPulse = m_pulseSize;

        if (c.solidWaveTrail) {
            m_isSolid = true;
            this->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        }
        if (std::fabs(c.waveTrailSize - 1.0f) > 0.01f) {
            m_waveSize = origSize * c.waveTrailSize;
        }
        if (c.noWavePulse) {
            m_pulseSize = 1.25f;
        }

        HardStreak::updateStroke(dt);

        m_waveSize = origSize;
        m_pulseSize = origPulse;
        if (!c.solidWaveTrail) {
            m_isSolid = origSolid;
            this->setBlendFunc(origBlend);
        }
    }
};

class $modify(PermafrostPlayerObject, PlayerObject) {
    void update(float dt) override {
        auto const& c = pf::cfg();

        if (c.freezePlayer && PlayLayer::get() != nullptr) {
            return;
        }

        if (c.jumpHack) {
            m_isOnGround = true;
        }

        PlayerObject::update(dt);

        if (c.noRegularTrail && m_regularTrail) {
            m_regularTrail->setVisible(false);
        } else if (c.alwaysShowTrail && m_regularTrail) {
            m_regularTrail->setVisible(true);
            m_regularTrail->resumeStroke();
        }

        if (c.noGlow && m_iconGlow) {
            m_iconGlow->setVisible(false);
        }

        if (c.noDashFire && m_dashFireSprite) {
            m_dashFireSprite->setVisible(false);
        }

        if (c.noParticles) {
            if (m_playerGroundParticles) m_playerGroundParticles->setVisible(false);
            if (m_trailingParticles) m_trailingParticles->setVisible(false);
            if (m_vehicleGroundParticles) m_vehicleGroundParticles->setVisible(false);
            if (m_landParticles0) m_landParticles0->setVisible(false);
            if (m_landParticles1) m_landParticles1->setVisible(false);
        }

        if (c.noRobotSpiderFire) {
            if (m_robotSprite && m_robotSprite->m_glowSprite) m_robotSprite->m_glowSprite->setVisible(false);
            if (m_spiderSprite && m_spiderSprite->m_glowSprite) m_spiderSprite->m_glowSprite->setVisible(false);
        }
    }

    void playDeathEffect() {
        if (pf::cfg().noDeathEffect) return;
        PlayerObject::playDeathEffect();
    }

    void playSpawnEffect() {
        if (pf::cfg().noRespawnFlash) return;
        PlayerObject::playSpawnEffect();
    }

    void deactivateStreak(bool stop) {
        if (pf::cfg().alwaysShowTrail) return;
        PlayerObject::deactivateStreak(stop);
    }
};

class $modify(PermafrostBaseGameLayer, GJBaseGameLayer) {
    void toggleFlipped(bool flip, bool noEffects) {
        if (pf::cfg().noMirror) return;
        GJBaseGameLayer::toggleFlipped(flip, noEffects);
    }

    void shakeCamera(float duration, float strength, float interval) {
        if (pf::cfg().noCameraShake) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};

class $modify(PermafrostPlayLayerCore, PlayLayer) {
    struct Fields {
        CCLayerColor* m_noclipTintLayer = nullptr;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (pf::cfg().forcePlatformer && level) {
            level->m_levelLength = 5; // platformer indicator
        }
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }

        auto& st = pf::state();
        st.totalFrames = 0;
        st.hitFrames = 0;
        st.noclipDeaths = 0;
        st.diedThisFrame = false;
        st.playerDead = false;
        st.lastDeathObj = nullptr;
        st.noclipTintAlpha = 0.f;
        st.sessionAttempts = 0;
        st.bestRunFrom = 0.f;
        st.bestRunTo = 0.f;
        st.runStartPercent = 0.f;

        if (pf::cfg().autoPractice && !m_isPracticeMode) {
            this->togglePracticeMode(true);
        }

        // Noclip red screen tint overlay
        auto tint = CCLayerColor::create({255, 25, 45, 0});
        tint->setZOrder(999);
        this->addChild(tint);
        m_fields->m_noclipTintLayer = tint;

        return true;
    }

    void addObject(GameObject* obj) {
        PlayLayer::addObject(obj);
        if (!obj) return;

        if (pf::cfg().layoutMode) {
            if (obj->m_objectType == GameObjectType::Decoration) {
                obj->setVisible(false);
                obj->m_isHide = true;
            }
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        // Never block RobTop's internal anticheat test spike at init
        if (obj == m_anticheatSpike) {
            PlayLayer::destroyPlayer(player, obj);
            return;
        }

        auto& st = pf::state();
        st.lastDeathObj = obj;

        if (pf::cfg().noclip) {
            if (!st.diedThisFrame) {
                st.noclipDeaths++;
            }
            st.diedThisFrame = true;
            st.hitFrames++;
            st.noclipTintAlpha = 115.f;

            if (pf::cfg().noclipDeathLimit > 0 && st.noclipDeaths >= pf::cfg().noclipDeathLimit) {
                st.playerDead = true;
                PlayLayer::destroyPlayer(player, obj);
            }
            return;
        }

        st.playerDead = true;
        PlayLayer::destroyPlayer(player, obj);

        if (pf::cfg().instantRespawn) {
            this->resetLevel();
        }
    }

    void resetLevel() {
        auto& st = pf::state();
        st.totalFrames = 0;
        st.hitFrames = 0;
        st.noclipDeaths = 0;
        st.diedThisFrame = false;
        st.playerDead = false;
        st.lastDeathObj = nullptr;
        st.noclipTintAlpha = 0.f;
        st.sessionAttempts++;
        st.hitboxTrail.clear();

        PlayLayer::resetLevel();

        st.runStartPercent = this->getCurrentPercent();

        if (pf::cfg().hideAttempts && m_attemptLabel) {
            m_attemptLabel->setVisible(false);
        }
        if (pf::cfg().hideTestmode) {
            if (auto testLbl = this->getChildByID("testmode-label")) {
                testLbl->setVisible(false);
            }
        }
    }

    void levelComplete() {
        if (pf::isSafeModeActive()) {
            // Reset cleanly instead of saving completion
            Notification::create("Permafrost Safe Mode blocked completion", NotificationIcon::Warning)->show();
            this->resetLevel();
            return;
        }
        PlayLayer::levelComplete();
    }

    void showNewBest(bool newReward, int orbs, int diamonds, bool demonKey, bool noRetry, bool noTitle) {
        if (pf::isSafeModeActive()) return;
        PlayLayer::showNewBest(newReward, orbs, diamonds, demonKey, noRetry, noTitle);
    }

    void updateProgressbar() {
        PlayLayer::updateProgressbar();
        if (pf::cfg().accuratePercent && m_percentageLabel) {
            int dec = std::clamp(pf::cfg().percentDecimals, 0, 4);
            float pct = std::clamp(this->getCurrentPercent(), 0.f, 100.f);
            m_percentageLabel->setString(fmt::format("{:.{}f}%", pct, dec).c_str());
        }
        if (pf::cfg().hidePlayUI) {
            if (m_progressBar) m_progressBar->setVisible(false);
            if (m_percentageLabel) m_percentageLabel->setVisible(false);
        }
    }

    void postUpdate(float dt) override {
        PlayLayer::postUpdate(dt);

        auto& st = pf::state();
        auto const& c = pf::cfg();

        // Noclip frame & tint decay
        st.totalFrames++;
        st.diedThisFrame = false;
        if (m_fields->m_noclipTintLayer) {
            if (c.noclip && c.noclipTint && st.noclipTintAlpha > 0.5f) {
                m_fields->m_noclipTintLayer->setOpacity(static_cast<GLubyte>(std::clamp(st.noclipTintAlpha, 0.f, 140.f)));
                st.noclipTintAlpha = std::max(0.f, st.noclipTintAlpha - dt * 320.f);
            } else {
                m_fields->m_noclipTintLayer->setOpacity(0);
            }
        }

        // Track best run
        float curPct = this->getCurrentPercent();
        if (curPct - st.runStartPercent > st.bestRunTo - st.bestRunFrom) {
            st.bestRunFrom = st.runStartPercent;
            st.bestRunTo = curPct;
        }

        // Auto Kill at %
        if (c.autoKillEnabled && !st.playerDead && curPct >= c.autoKillPercent) {
            if (m_player1) {
                PlayLayer::destroyPlayer(m_player1, nullptr);
            }
        }

        // Auto Clicker
        if (c.autoClicker && !st.playerDead && !m_isPaused) {
            float period = 1.f / std::max(1, c.autoClickerCPS);
            st.autoClickAccum += dt;
            if (st.autoClickAccum >= period * 0.5f) {
                st.autoClickAccum = 0.f;
                st.autoClickDown = !st.autoClickDown;
                this->handleButton(st.autoClickDown, 1, true);
            }
        }

        // Hide Checkpoints
        if (c.hideCheckpoints && m_checkpointArray) {
            for (auto cp : CCArrayExt<CheckpointObject*>(m_checkpointArray)) {
                if (cp && cp->m_physicalCheckpointObject) {
                    cp->m_physicalCheckpointObject->setVisible(false);
                }
            }
        }

        // Menu action requests
        if (st.requestKillPlayer) {
            st.requestKillPlayer = false;
            if (m_player1) PlayLayer::destroyPlayer(m_player1, nullptr);
        }
        if (st.requestInstantComplete) {
            st.requestInstantComplete = false;
            this->levelComplete();
        }
    }
};

// ═══════════════════════════════════════════════════════════════════════════
// Creator Hacks: Hide Grid, Editor Wave Trail
// ═══════════════════════════════════════════════════════════════════════════

class $modify(PermafrostDrawGridLayer, DrawGridLayer) {
    void draw() override {
        if (pf::cfg().hideEditorGrid) return;
        DrawGridLayer::draw();
    }
};

class $modify(PermafrostLevelEditorLayer, LevelEditorLayer) {
    void postUpdate(float dt) override {
        LevelEditorLayer::postUpdate(dt);
        if (pf::cfg().editorWaveTrail && m_player1 && m_player1->m_isDart && m_player1->m_waveTrail) {
            m_player1->m_waveTrail->setVisible(true);
        }
    }
};
