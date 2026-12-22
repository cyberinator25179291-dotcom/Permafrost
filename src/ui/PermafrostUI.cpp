#include "PermafrostUI.hpp"
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>

namespace pf {

static PermafrostPopup* g_openPopup = nullptr;
static PermafrostFloatingBtn* g_floatingBtn = nullptr;

static std::string toLowerCopy(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

static std::string formatFloat(float v, float step) {
    if (step < 0.1f) return fmt::format("{:.2f}", v);
    if (step < 1.0f) return fmt::format("{:.1f}", v);
    return fmt::format("{:.0f}", v);
}

// ═══════════════════════════════════════════════════════════════════════════
// PermafrostPopup
// ═══════════════════════════════════════════════════════════════════════════

PermafrostPopup* PermafrostPopup::create() {
    auto ret = new PermafrostPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool PermafrostPopup::init() {
    if (!Popup::init(450.f, 285.f, "square02_001.png")) {
        return false;
    }

    g_openPopup = this;
    this->setID("permafrost-popup"_spr);

    auto const& th = currentTheme();
    if (m_bgSprite) {
        m_bgSprite->setColor(th.bg);
        m_bgSprite->setOpacity(242);
    }

    auto size = m_mainLayer->getContentSize();

    // Accent header strip
    auto headerBg = NineSlice::create("square02_001.png");
    headerBg->setContentSize({size.width - 14.f, 34.f});
    headerBg->setPosition({size.width / 2.f, size.height - 22.f});
    headerBg->setColor(th.panel);
    headerBg->setOpacity(235);
    m_mainLayer->addChild(headerBg);

    auto titleLbl = CCLabelBMFont::create("PERMAFROST", "goldFont.fnt");
    titleLbl->setScale(0.62f);
    titleLbl->setColor(th.accent);
    titleLbl->setAnchorPoint({0.f, 0.5f});
    titleLbl->setPosition({26.f, size.height - 22.f});
    m_mainLayer->addChild(titleLbl, 2);

    auto verLbl = CCLabelBMFont::create("v1.0", "chatFont.fnt");
    verLbl->setScale(0.62f);
    verLbl->setColor(th.text);
    verLbl->setOpacity(170);
    verLbl->setAnchorPoint({0.f, 0.5f});
    verLbl->setPosition({132.f, size.height - 23.f});
    m_mainLayer->addChild(verLbl, 2);

    // Live cheat status badge
    m_statusLabel = CCLabelBMFont::create("LEGIT", "bigFont.fnt");
    m_statusLabel->setScale(0.32f);
    m_statusLabel->setAnchorPoint({0.5f, 0.5f});
    m_statusLabel->setPosition({205.f, size.height - 22.f});
    m_mainLayer->addChild(m_statusLabel, 2);
    updateStatusBadge();

    // Search input (Geode v6 TextInput)
    auto search = TextInput::create(165.f, "Search 85+ mods...", "chatFont.fnt");
    search->setPosition({size.width - 96.f, size.height - 22.f});
    search->setScale(0.82f);
    search->setCallback([this](std::string const& text) {
        m_searchQuery = toLowerCopy(text);
        this->rebuildList();
    });
    m_mainLayer->addChild(search, 3);

    // Left category rail background
    auto tabBg = NineSlice::create("square02_001.png");
    tabBg->setContentSize({96.f, size.height - 52.f});
    tabBg->setPosition({55.f, (size.height - 42.f) / 2.f + 4.f});
    tabBg->setColor(th.panel);
    tabBg->setOpacity(200);
    m_mainLayer->addChild(tabBg);

    m_tabMenu = CCMenu::create();
    m_tabMenu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_tabMenu, 2);

    // Right module panel background
    m_panelBg = NineSlice::create("square02_001.png");
    m_panelBg->setContentSize({size.width - 118.f, size.height - 52.f});
    m_panelBg->setPosition({108.f + (size.width - 118.f) / 2.f, (size.height - 42.f) / 2.f + 4.f});
    m_panelBg->setColor(th.panel);
    m_panelBg->setOpacity(175);
    m_mainLayer->addChild(m_panelBg);

    // Scrollable module list
    CCSize scrollSize{size.width - 126.f, size.height - 60.f};
    m_listScroll = ScrollLayer::create(scrollSize);
    m_listScroll->setPosition({112.f, 12.f});
    m_mainLayer->addChild(m_listScroll, 2);

    rebuildTabs();
    rebuildList();
    return true;
}

void PermafrostPopup::updateStatusBadge() {
    if (!m_statusLabel) return;
    if (isCheating()) {
        if (isSafeModeActive()) {
            m_statusLabel->setString("SAFE");
            m_statusLabel->setColor({255, 220, 75});
        } else {
            m_statusLabel->setString("CHEAT");
            m_statusLabel->setColor({255, 90, 90});
        }
    } else if (cfg().safeMode) {
        m_statusLabel->setString("SAFE");
        m_statusLabel->setColor({255, 220, 75});
    } else {
        m_statusLabel->setString("LEGIT");
        m_statusLabel->setColor({95, 245, 145});
    }
}

void PermafrostPopup::rebuildTabs() {
    if (!m_tabMenu) return;
    m_tabMenu->removeAllChildren();

    auto const& th = currentTheme();
    auto size = m_mainLayer->getContentSize();
    float startY = size.height - 56.f;
    float rowH = 24.5f;

    for (int i = 0; i < static_cast<int>(Category::Count); ++i) {
        Category cat = static_cast<Category>(i);
        bool selected = (cat == m_activeCategory);

        auto bg = NineSlice::create("square02_001.png");
        bg->setContentSize({86.f, 21.f});
        bg->setColor(selected ? th.accent : th.bg);
        bg->setOpacity(selected ? 210 : 155);

        auto lbl = CCLabelBMFont::create(categoryName(cat), "bigFont.fnt");
        lbl->setScale(0.32f);
        lbl->setColor(selected ? ccColor3B{12, 18, 28} : th.text);
        lbl->setPosition(bg->getContentSize() / 2.f);
        bg->addChild(lbl);

        auto btn = CCMenuItemExt::createSpriteExtra(bg, [this, cat](CCMenuItemSpriteExtra*) {
            m_activeCategory = cat;
            this->rebuildTabs();
            this->rebuildList();
        });
        btn->setPosition({55.f, startY - i * rowH});
        m_tabMenu->addChild(btn);
    }
}

void PermafrostPopup::rebuildList() {
    if (!m_listScroll) return;
    auto content = m_listScroll->m_contentLayer;
    content->removeAllChildren();

    auto const& th = currentTheme();
    float width = m_listScroll->getContentWidth();
    float rowH = 28.f;
    float gap = 3.f;

    std::vector<HackDef const*> visible;
    for (auto const& h : hacks()) {
        if (!m_searchQuery.empty()) {
            if (toLowerCopy(h.name).find(m_searchQuery) == std::string::npos &&
                toLowerCopy(h.desc).find(m_searchQuery) == std::string::npos) {
                continue;
            }
        } else if (h.category != m_activeCategory) {
            continue;
        }
        visible.push_back(&h);
    }

    float totalH = std::max(m_listScroll->getContentHeight(), visible.size() * (rowH + gap) + 8.f);
    content->setContentSize({width, totalH});

    float y = totalH - rowH / 2.f - 4.f;
    for (auto const* h : visible) {
        auto row = CCNode::create();
        row->setContentSize({width - 4.f, rowH});
        row->setAnchorPoint({0.5f, 0.5f});
        row->setPosition({width / 2.f, y});

        auto rowBg = NineSlice::create("square02_001.png");
        rowBg->setContentSize(row->getContentSize());
        rowBg->setPosition(row->getContentSize() / 2.f);
        rowBg->setColor(th.bg);
        rowBg->setOpacity(145);
        row->addChild(rowBg);

        auto rowMenu = CCMenu::create();
        rowMenu->setPosition({0.f, 0.f});
        row->addChild(rowMenu, 2);

        // Hack title
        auto nameLbl = CCLabelBMFont::create(h->name.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({0.f, 0.5f});
        nameLbl->limitLabelWidth(155.f, 0.34f, 0.18f);
        nameLbl->setPosition({8.f, rowH / 2.f});
        nameLbl->setColor(h->isCheat ? ccColor3B{255, 200, 140} : th.text);
        row->addChild(nameLbl, 1);

        // Info (?) button
        auto infoSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        infoSpr->setScale(0.45f);
        std::string titleCopy = h->name;
        std::string descCopy = h->desc;
        auto infoBtn = CCMenuItemExt::createSpriteExtra(infoSpr, [titleCopy, descCopy](CCMenuItemSpriteExtra*) {
            FLAlertLayer::create(titleCopy.c_str(), descCopy, "OK")->show();
        });
        infoBtn->setPosition({172.f, rowH / 2.f});
        rowMenu->addChild(infoBtn);

        float rightX = row->getContentWidth() - 10.f;

        if (h->kind == ControlKind::Toggle && h->boolPtr) {
            bool* ptr = h->boolPtr;
            auto tog = CCMenuItemExt::createTogglerWithStandardSprites(0.6f, [this, ptr](CCMenuItemToggler* sender) {
                *ptr = !sender->isToggled();
                saveConfig();
                updateStatusBadge();
                refreshFloatingButton();
            });
            tog->toggle(*ptr);
            tog->setPosition({rightX - 10.f, rowH / 2.f});
            rowMenu->addChild(tog);
        } else if (h->kind == ControlKind::Float && h->floatPtr) {
            float* ptr = h->floatPtr;
            float mn = h->minVal, mx = h->maxVal, st = h->step;

            auto valLbl = CCLabelBMFont::create(formatFloat(*ptr, st).c_str(), "bigFont.fnt");
            valLbl->setScale(0.32f);
            valLbl->setColor(th.accent);
            valLbl->setPosition({rightX - 42.f, rowH / 2.f});
            row->addChild(valLbl, 1);

            auto mkBtn = [&](const char* txt, float delta, float posX) {
                auto b = ButtonSprite::create(txt, 18, true, "bigFont.fnt", "GJ_button_04.png", 18.f, 0.45f);
                b->setScale(0.75f);
                auto item = CCMenuItemExt::createSpriteExtra(b, [this, ptr, mn, mx, st, delta, valLbl](CCMenuItemSpriteExtra*) {
                    *ptr = std::clamp(*ptr + delta, mn, mx);
                    valLbl->setString(formatFloat(*ptr, st).c_str());
                    saveConfig();
                    updateStatusBadge();
                    refreshFloatingButton();
                });
                item->setPosition({posX, rowH / 2.f});
                rowMenu->addChild(item);
            };
            mkBtn("-", -st, rightX - 78.f);
            mkBtn("+", st, rightX - 8.f);
        } else if (h->kind == ControlKind::Int && h->intPtr) {
            int* ptr = h->intPtr;
            int mn = static_cast<int>(h->minVal), mx = static_cast<int>(h->maxVal), st = static_cast<int>(h->step);

            auto valLbl = CCLabelBMFont::create(std::to_string(*ptr).c_str(), "bigFont.fnt");
            valLbl->setScale(0.32f);
            valLbl->setColor(th.accent);
            valLbl->setPosition({rightX - 42.f, rowH / 2.f});
            row->addChild(valLbl, 1);

            auto mkBtn = [&](const char* txt, int delta, float posX) {
                auto b = ButtonSprite::create(txt, 18, true, "bigFont.fnt", "GJ_button_04.png", 18.f, 0.45f);
                b->setScale(0.75f);
                auto item = CCMenuItemExt::createSpriteExtra(b, [this, ptr, mn, mx, delta, valLbl](CCMenuItemSpriteExtra*) {
                    *ptr = std::clamp(*ptr + delta, mn, mx);
                    valLbl->setString(std::to_string(*ptr).c_str());
                    saveConfig();
                    updateStatusBadge();
                    refreshFloatingButton();
                });
                item->setPosition({posX, rowH / 2.f});
                rowMenu->addChild(item);
            };
            mkBtn("-", -st, rightX - 78.f);
            mkBtn("+", st, rightX - 8.f);
        } else if (h->kind == ControlKind::Choice && h->intPtr && !h->choices.empty()) {
            int* ptr = h->intPtr;
            auto choices = h->choices;
            std::string idCopy = h->id;
            int idx = std::clamp(*ptr, 0, static_cast<int>(choices.size()) - 1);

            auto valLbl = CCLabelBMFont::create(choices[idx].c_str(), "bigFont.fnt");
            valLbl->limitLabelWidth(64.f, 0.28f, 0.16f);
            valLbl->setColor(th.accent);
            valLbl->setPosition({rightX - 48.f, rowH / 2.f});
            row->addChild(valLbl, 1);

            auto mkArrow = [&](const char* txt, int dir, float posX) {
                auto b = ButtonSprite::create(txt, 16, true, "bigFont.fnt", "GJ_button_04.png", 18.f, 0.42f);
                b->setScale(0.72f);
                auto item = CCMenuItemExt::createSpriteExtra(b, [this, ptr, choices, dir, valLbl, idCopy](CCMenuItemSpriteExtra*) {
                    int n = static_cast<int>(choices.size());
                    *ptr = (*ptr + dir + n) % n;
                    valLbl->setString(choices[*ptr].c_str());
                    valLbl->limitLabelWidth(64.f, 0.28f, 0.16f);
                    saveConfig();
                    updateStatusBadge();
                    refreshFloatingButton();
                    if (idCopy == "theme") {
                        auto const& nt = currentTheme();
                        if (m_bgSprite) m_bgSprite->setColor(nt.bg);
                        if (m_panelBg) m_panelBg->setColor(nt.panel);
                        this->rebuildTabs();
                        this->rebuildList();
                    }
                });
                item->setPosition({posX, rowH / 2.f});
                rowMenu->addChild(item);
            };
            mkArrow("<", -1, rightX - 92.f);
            mkArrow(">", 1, rightX - 6.f);
        } else if (h->kind == ControlKind::Action && h->action) {
            auto fn = h->action;
            auto b = ButtonSprite::create("Run", 42, true, "bigFont.fnt", "GJ_button_01.png", 20.f, 0.45f);
            b->setScale(0.75f);
            auto item = CCMenuItemExt::createSpriteExtra(b, [this, fn](CCMenuItemSpriteExtra*) {
                fn();
                this->rebuildList();
                updateStatusBadge();
            });
            item->setPosition({rightX - 24.f, rowH / 2.f});
            rowMenu->addChild(item);
        }

        content->addChild(row);
        y -= (rowH + gap);
    }

    m_listScroll->scrollToTop();
}

void PermafrostPopup::onClose(CCObject* sender) {
    saveConfig();
    if (g_openPopup == this) g_openPopup = nullptr;
    Popup::onClose(sender);
}

void openPermafrostMenu() {
    if (g_openPopup) return;
    if (auto p = PermafrostPopup::create()) {
        p->show();
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Draggable Floating Mobile Permafrost Button
// ═══════════════════════════════════════════════════════════════════════════

PermafrostFloatingBtn* PermafrostFloatingBtn::create() {
    auto ret = new PermafrostFloatingBtn();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool PermafrostFloatingBtn::init() {
    if (!CCLayer::init()) return false;

    this->setID("permafrost-floating-btn"_spr);
    this->setZOrder(99999);

    m_btnNode = CCNode::create();
    m_btnNode->setContentSize({38.f, 38.f});
    m_btnNode->setAnchorPoint({0.5f, 0.5f});

    m_circle = CCDrawNode::create();
    m_circle->setPosition({19.f, 19.f});
    m_btnNode->addChild(m_circle);

    m_iconLbl = CCLabelBMFont::create("PF", "goldFont.fnt");
    m_iconLbl->setScale(0.55f);
    m_iconLbl->setPosition({19.f, 19.f});
    m_btnNode->addChild(m_iconLbl, 2);

    this->addChild(m_btnNode);
    applyVisualSettings();

    this->setTouchMode(kCCTouchesOneByOne);
    this->setTouchEnabled(true);
    this->scheduleUpdate();

    return true;
}

void PermafrostFloatingBtn::applyVisualSettings() {
    if (!m_btnNode || !m_circle || !m_iconLbl) return;
    auto win = CCDirector::get()->getWinSize();
    float x = std::clamp(cfg().floatingBtnX, 20.f, std::max(40.f, win.width - 20.f));
    float y = std::clamp(cfg().floatingBtnY, 20.f, std::max(40.f, win.height - 20.f));
    m_btnNode->setPosition({x, y});
    m_btnNode->setScale(cfg().floatingBtnScale);

    auto const& th = currentTheme();
    float alpha = cfg().floatingBtnOpacity / 255.f;
    m_circle->clear();
    m_circle->drawCircle(
        {0, 0}, 18.f,
        {th.bg.r / 255.f, th.bg.g / 255.f, th.bg.b / 255.f, alpha * 0.9f},
        1.8f,
        {th.accent.r / 255.f, th.accent.g / 255.f, th.accent.b / 255.f, alpha},
        24
    );
    m_iconLbl->setColor(th.accent);
    m_iconLbl->setOpacity(static_cast<GLubyte>(cfg().floatingBtnOpacity));
}

void PermafrostFloatingBtn::update(float) {
    if (!m_btnNode) return;
    bool show = cfg().floatingButton && !g_openPopup;
    if (show && cfg().hideBtnInLevel && PlayLayer::get() != nullptr) show = false;
    if (show && cfg().hideBtnInEditor && LevelEditorLayer::get() != nullptr) show = false;
    m_btnNode->setVisible(show);
}

void PermafrostFloatingBtn::registerWithTouchDispatcher() {
    CCTouchDispatcher::get()->addTargetedDelegate(this, -600, true);
}

bool PermafrostFloatingBtn::ccTouchBegan(CCTouch* touch, CCEvent*) {
    if (!m_btnNode || !m_btnNode->isVisible()) return false;
    auto pt = touch->getLocation();
    float radius = 22.f * cfg().floatingBtnScale;
    if (pt.getDistance(m_btnNode->getPosition()) <= radius) {
        m_dragging = true;
        m_moved = false;
        m_touchStart = pt;
        m_nodeStart = m_btnNode->getPosition();
        return true;
    }
    return false;
}

void PermafrostFloatingBtn::ccTouchMoved(CCTouch* touch, CCEvent*) {
    if (!m_dragging || !m_btnNode) return;
    auto pt = touch->getLocation();
    if (pt.getDistance(m_touchStart) > 8.f) {
        m_moved = true;
    }
    if (m_moved) {
        auto win = CCDirector::get()->getWinSize();
        float nx = std::clamp(m_nodeStart.x + (pt.x - m_touchStart.x), 20.f, win.width - 20.f);
        float ny = std::clamp(m_nodeStart.y + (pt.y - m_touchStart.y), 20.f, win.height - 20.f);
        m_btnNode->setPosition({nx, ny});
    }
}

void PermafrostFloatingBtn::ccTouchEnded(CCTouch*, CCEvent*) {
    if (!m_dragging) return;
    m_dragging = false;
    if (m_moved && m_btnNode) {
        cfg().floatingBtnX = m_btnNode->getPositionX();
        cfg().floatingBtnY = m_btnNode->getPositionY();
        saveConfig();
    } else {
        openPermafrostMenu();
    }
}

void PermafrostFloatingBtn::ccTouchCancelled(CCTouch*, CCEvent*) {
    m_dragging = false;
}

void refreshFloatingButton() {
    if (g_floatingBtn) {
        g_floatingBtn->applyVisualSettings();
    }
}

} // namespace pf

// Re-attach floating button to OverlayManager on texture reload (Geode v6 requirement)
$on_game(TexturesLoaded) {
    pf::initConfig();
    if (auto overlay = OverlayManager::get()) {
        if (auto existing = overlay->getChildByID("permafrost-floating-btn"_spr)) {
            existing->removeFromParent();
        }
        auto btn = pf::PermafrostFloatingBtn::create();
        pf::g_floatingBtn = btn;
        overlay->addChild(btn);
    }
}

// Pause Menu button + Hide Pause Menu + Level Edit + Confirm Exit
class $modify(PermafrostPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        if (pf::cfg().hidePauseMenu) {
            for (auto child : CCArrayExt<CCNode*>(this->getChildren())) {
                child->setVisible(false);
            }
            this->setOpacity(0);
        }

        // Level Edit in Pause Menu for any level
        if (pf::cfg().levelEditInPause) {
            if (auto centerMenu = this->getChildByID("center-button-menu")) {
                if (!centerMenu->getChildByID("edit-button")) {
                    auto spr = CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
                    spr->setScale(0.75f);
                    auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(PauseLayer::onEdit));
                    btn->setID("edit-button");
                    centerMenu->addChild(btn);
                    centerMenu->updateLayout();
                }
            }
        }

        // Permafrost quick-open button in Pause Menu
        if (auto rightMenu = this->getChildByID("right-button-menu")) {
            auto lbl = CCLabelBMFont::create("PF", "goldFont.fnt");
            lbl->setScale(0.55f);
            lbl->setColor(pf::currentTheme().accent);
            auto spr = CircleButtonSprite::create(lbl, CircleBaseColor::DarkAqua, CircleBaseSize::Small);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [](CCMenuItemSpriteExtra*) {
                pf::openPermafrostMenu();
            });
            btn->setID("permafrost-pause-btn"_spr);
            rightMenu->addChild(btn);
            rightMenu->updateLayout();
        }
    }

    void onQuit(CCObject* sender) {
        if (!pf::cfg().confirmExit) {
            PauseLayer::onQuit(sender);
            return;
        }
        geode::createQuickPopup(
            "Confirm Exit",
            "Are you sure you want to exit the level?",
            "Cancel", "Exit",
            [this, sender](auto*, bool btn2) {
                if (btn2) {
                    PauseLayer::onQuit(sender);
                }
            }
        );
    }
};
