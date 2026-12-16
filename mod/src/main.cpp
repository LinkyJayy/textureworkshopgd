#include "WorkshopLayer.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/modify/OptionsLayer.hpp>

using namespace geode::prelude;

static constexpr float BUTTON_SIZE = 36.f;

/// Adds the workshop button to the Settings page, right under the vault lock.
class $modify(WorkshopOptionsLayer, OptionsLayer) {
    void customSetup() {
        OptionsLayer::customSetup();

        auto spr = CCSprite::create("workshopBtn.png"_spr);
        limitNodeSize(spr, { BUTTON_SIZE, BUTTON_SIZE }, 1.f, .1f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto) {
            CCDirector::get()->pushScene(CCTransitionFade::create(.5f, WorkshopLayer::scene()));
        });
        btn->setID("texture-workshop-button"_spr);

        // Node IDs come from the Node IDs mod
        auto vaultMenu = m_mainLayer ? m_mainLayer->getChildByID("vault-menu") : nullptr;
        auto vaultBtn = vaultMenu ? vaultMenu->getChildByID("vault-button") : nullptr;

        if (vaultBtn) {
            float gap = (vaultBtn->getScaledContentHeight() + BUTTON_SIZE) / 2.f + 4.f;
            btn->setPosition(vaultBtn->getPosition() - CCPoint { 0.f, gap });
            vaultMenu->addChild(btn);
        } else {
            // Lock not found (another mod moved it), use the spot right under where it normally is
            auto win = CCDirector::get()->getWinSize();
            auto menu = CCMenu::create();
            menu->setID("texture-workshop-menu"_spr);
            menu->setPosition({ win.width - 26.f, win.height - 62.f });
            menu->addChild(btn);
            (m_mainLayer ? static_cast<CCNode*>(m_mainLayer) : static_cast<CCNode*>(this))->addChild(menu, 10);
        }
    }
};
