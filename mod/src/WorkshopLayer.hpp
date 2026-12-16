#pragma once

#include "Api.hpp"
#include <Geode/ui/LoadingSpinner.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>

/// The "Texture Workshop" browser, laid out like GD's online level browser.
class WorkshopLayer : public cocos2d::CCLayer {
public:
    static WorkshopLayer* create();
    static cocos2d::CCScene* scene();

    /// Reloads the current page (also used after submitting/approving)
    void reload();

protected:
    workshop::SortMode m_sort = workshop::SortMode::Recent;
    int m_page = 0;
    int m_total = 0;
    int m_pageSize = 10;
    std::string m_search;
    int64_t m_loadedLatest = 0;
    bool m_hasNewPacks = false;
    bool m_isAdmin = false;

    geode::ScrollLayer* m_list = nullptr;
    geode::LoadingSpinner* m_spinner = nullptr;
    geode::TextInput* m_searchInput = nullptr;
    cocos2d::CCLabelBMFont* m_pageLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    CCMenuItemSpriteExtra* m_prevBtn = nullptr;
    CCMenuItemSpriteExtra* m_nextBtn = nullptr;
    CCMenuItemSpriteExtra* m_refreshBtn = nullptr;
    cocos2d::CCSprite* m_newBadge = nullptr;
    cocos2d::CCMenu* m_sortMenu = nullptr;
    cocos2d::CCMenu* m_sideMenu = nullptr;
    CCMenuItemSpriteExtra* m_reviewBtn = nullptr;

    geode::async::TaskHolder<geode::Result<workshop::PackPage>> m_listTask;
    geode::async::TaskHolder<geode::Result<int64_t>> m_latestTask;
    geode::async::TaskHolder<geode::Result<workshop::Session>> m_loginTask;

    bool init() override;
    void keyBackClicked() override;

    void buildSortButtons();
    void updateAdminButtons();
    void showMessage(std::string const& text);
    void populate(workshop::PackPage const& page);
    void setNewPacksAvailable(bool value);

    void checkForNewPacks(float dt);

    void onBack();
    void onRefresh();
    void onPrevPage();
    void onNextPage();
    void onSearch();
    void onSort(workshop::SortMode mode);
    void onSubmit();
    void onReview();
};
