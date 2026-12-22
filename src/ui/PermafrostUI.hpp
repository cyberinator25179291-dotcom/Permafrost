#pragma once

#include "../Permafrost.hpp"

namespace pf {

class PermafrostPopup : public geode::Popup {
protected:
    Category m_activeCategory = Category::Global;
    std::string m_searchQuery;
    geode::ScrollLayer* m_listScroll = nullptr;
    CCMenu* m_tabMenu = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;
    geode::NineSlice* m_panelBg = nullptr;

    bool init() override;
    void rebuildTabs();
    void rebuildList();
    void updateStatusBadge();
    void onClose(CCObject* sender) override;

public:
    static PermafrostPopup* create();
};

class PermafrostFloatingBtn : public CCLayer {
protected:
    CCNode* m_btnNode = nullptr;
    CCDrawNode* m_circle = nullptr;
    CCLabelBMFont* m_iconLbl = nullptr;
    bool m_dragging = false;
    bool m_moved = false;
    CCPoint m_touchStart{0, 0};
    CCPoint m_nodeStart{0, 0};

    bool init() override;
    void update(float dt) override;
    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override;
    void ccTouchMoved(CCTouch* touch, CCEvent* event) override;
    void ccTouchEnded(CCTouch* touch, CCEvent* event) override;
    void ccTouchCancelled(CCTouch* touch, CCEvent* event) override;
    void registerWithTouchDispatcher() override;

public:
    void applyVisualSettings();
    static PermafrostFloatingBtn* create();
};

} // namespace pf
