#include "WorkshopLayer.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(WorkshopMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto spr = CCSprite::createWithSpriteFrameName("workshopBtn.png"_spr);
        // Match the size of the round buttons along the bottom
        limitNodeSize(spr, { 46.f, 46.f }, 1.f, .1f);

        auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto) {
            CCDirector::get()->pushScene(CCTransitionFade::create(.5f, WorkshopLayer::scene()));
        });
        btn->setID("texture-workshop-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            // Another mod moved things around, put it somewhere sensible
            auto fallback = CCMenu::create();
            fallback->setID("texture-workshop-menu"_spr);
            fallback->setPosition({ CCDirector::get()->getWinSize().width - 40.f, 90.f });
            fallback->addChild(btn);
            this->addChild(fallback);
        }
        return true;
    }
};
