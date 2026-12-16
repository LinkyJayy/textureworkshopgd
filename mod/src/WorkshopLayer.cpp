#include "WorkshopLayer.hpp"
#include "PackCell.hpp"
#include "ReviewPopup.hpp"
#include "SubmitPopup.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/binding/GJListLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/SimpleAxisLayout.hpp>

using namespace geode::prelude;
using namespace workshop;

static constexpr float LIST_WIDTH = 356.f;
static constexpr float LIST_HEIGHT = 186.f;
// Leaves room for the sort buttons under the list
static constexpr float LIST_BOTTOM = 58.f;

WorkshopLayer* WorkshopLayer::create() {
    auto ret = new WorkshopLayer();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

CCScene* WorkshopLayer::scene() {
    auto scene = CCScene::create();
    scene->addChild(WorkshopLayer::create());
    return scene;
}

bool WorkshopLayer::init() {
    if (!CCLayer::init()) return false;

    this->setID("WorkshopLayer"_spr);
    this->setKeypadEnabled(true);

    auto win = CCDirector::get()->getWinSize();

    // Blue gradient background + corner art, same as the online level screens
    auto bg = CCSprite::create("GJ_gradientBG.png");
    bg->setAnchorPoint({ 0.f, 0.f });
    bg->setScaleX((win.width + 10.f) / bg->getContentWidth());
    bg->setScaleY((win.height + 10.f) / bg->getContentHeight());
    bg->setPosition({ -5.f, -5.f });
    bg->setColor({ 0, 102, 255 });
    bg->setID("background");
    this->addChild(bg, -2);

    auto cornerLeft = CCSprite::createWithSpriteFrameName("GJ_sideArt_001.png");
    cornerLeft->setAnchorPoint({ 0.f, 0.f });
    cornerLeft->setPosition({ -1.f, -1.f });
    cornerLeft->setID("corner-left");
    this->addChild(cornerLeft, -1);

    auto cornerRight = CCSprite::createWithSpriteFrameName("GJ_sideArt_001.png");
    cornerRight->setAnchorPoint({ 1.f, 0.f });
    cornerRight->setFlipX(true);
    cornerRight->setPosition({ win.width + 1.f, -1.f });
    cornerRight->setID("corner-right");
    this->addChild(cornerRight, -1);

    // Main menu holding all the loose buttons
    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setID("main-menu");
    this->addChild(menu, 2);

    auto backBtn = CCMenuItemExt::createSpriteExtraWithFrameName("GJ_arrow_01_001.png", 1.f, [this](auto) { this->onBack(); });
    backBtn->setPosition({ 25.f, win.height - 25.f });
    backBtn->setID("back-button");
    menu->addChild(backBtn);

    // The brown list, titled like "Online Levels"
    auto listLayer = GJListLayer::create(nullptr, "Texture Workshop", { 191, 114, 62, 255 }, LIST_WIDTH, LIST_HEIGHT, 0);
    listLayer->setPosition({ win.width / 2 - LIST_WIDTH / 2, LIST_BOTTOM });
    listLayer->setID("list-layer");
    this->addChild(listLayer);

    m_list = ScrollLayer::create({ LIST_WIDTH, LIST_HEIGHT });
    m_list->ignoreAnchorPointForPosition(false);
    m_list->setAnchorPoint({ 0.f, 0.f });
    m_list->setPosition({ 0.f, 0.f });
    m_list->m_contentLayer->setLayout(
        SimpleColumnLayout::create()
            ->setMainAxisDirection(AxisDirection::TopToBottom)
            ->setMainAxisAlignment(MainAxisAlignment::Start)
            ->setMainAxisScaling(AxisScaling::Grow)
            ->setGap(0.f)
    );
    m_list->setID("pack-list");
    listLayer->addChild(m_list);

    m_spinner = LoadingSpinner::create(40.f);
    m_spinner->setPosition({ LIST_WIDTH / 2, LIST_HEIGHT / 2 });
    m_spinner->setID("loading-spinner");
    listLayer->addChild(m_spinner, 5);

    m_statusLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_statusLabel->setPosition({ LIST_WIDTH / 2, LIST_HEIGHT / 2 });
    m_statusLabel->setID("status-label");
    listLayer->addChild(m_statusLabel, 5);

    // Search bar, like the one in the level search screen
    m_searchInput = TextInput::create(230.f, "Search texture packs...");
    m_searchInput->setPosition({ win.width / 2 - 15.f, win.height - 25.f });
    m_searchInput->setCommonFilter(CommonFilter::Any);
    m_searchInput->setMaxCharCount(48);
    m_searchInput->setEnterCallback([this](std::string const&) { this->onSearch(); });
    m_searchInput->setID("search-input");
    this->addChild(m_searchInput, 2);

    auto searchSpr = CCSprite::createWithSpriteFrameName("gj_findBtn_001.png");
    searchSpr->setScale(.8f);
    auto searchBtn = CCMenuItemExt::createSpriteExtra(searchSpr, [this](auto) { this->onSearch(); });
    searchBtn->setPosition({ win.width / 2 + 125.f, win.height - 25.f });
    searchBtn->setID("search-button");
    menu->addChild(searchBtn);

    // Sort buttons along the bottom, under the list
    m_sortMenu = CCMenu::create();
    m_sortMenu->setContentSize({ LIST_WIDTH, 24.f });
    m_sortMenu->setPosition({ win.width / 2, 20.f });
    m_sortMenu->setLayout(SimpleRowLayout::create()->setGap(6.f));
    m_sortMenu->setID("sort-menu");
    this->addChild(m_sortMenu, 2);
    this->buildSortButtons();

    // "1 to 10 of 42"
    m_pageLabel = CCLabelBMFont::create("", "goldFont.fnt");
    m_pageLabel->setAnchorPoint({ 1.f, 1.f });
    m_pageLabel->setScale(.5f);
    m_pageLabel->setPosition({ win.width - 7.f, win.height - 3.f });
    m_pageLabel->setID("page-label");
    this->addChild(m_pageLabel, 2);

    // Page arrows on the sides
    m_prevBtn = CCMenuItemExt::createSpriteExtraWithFrameName("GJ_arrow_03_001.png", 1.f, [this](auto) { this->onPrevPage(); });
    m_prevBtn->setPosition({ 24.f, LIST_BOTTOM + LIST_HEIGHT / 2 });
    m_prevBtn->setID("prev-page-button");
    menu->addChild(m_prevBtn);

    auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
    nextSpr->setFlipX(true);
    m_nextBtn = CCMenuItemExt::createSpriteExtra(nextSpr, [this](auto) { this->onNextPage(); });
    m_nextBtn->setPosition({ win.width - 24.f, LIST_BOTTOM + LIST_HEIGHT / 2 });
    m_nextBtn->setID("next-page-button");
    menu->addChild(m_nextBtn);

    // Refresh button in the bottom left corner, lights up when there's something new
    m_refreshBtn = CCMenuItemExt::createSpriteExtraWithFrameName("GJ_updateBtn_001.png", 1.f, [this](auto) { this->onRefresh(); });
    m_refreshBtn->setPosition({ 28.f, 28.f });
    m_refreshBtn->setID("refresh-button");
    menu->addChild(m_refreshBtn);

    m_newBadge = CCSprite::createWithSpriteFrameName("exMark_001.png");
    m_newBadge->setScale(.55f);
    m_newBadge->setPosition({ m_refreshBtn->getContentWidth() - 4.f, m_refreshBtn->getContentHeight() - 4.f });
    m_newBadge->setVisible(false);
    m_newBadge->setID("new-packs-badge");
    m_refreshBtn->addChild(m_newBadge, 5);

    // Submit + admin review on the bottom right
    m_sideMenu = CCMenu::create();
    m_sideMenu->setContentSize({ 50.f, 120.f });
    m_sideMenu->setAnchorPoint({ .5f, 0.f });
    m_sideMenu->setPosition({ win.width - 30.f, 8.f });
    m_sideMenu->setLayout(
        SimpleColumnLayout::create()
            ->setMainAxisDirection(AxisDirection::BottomToTop)
            ->setMainAxisAlignment(MainAxisAlignment::Start)
            ->setGap(6.f)
    );
    m_sideMenu->setID("side-menu");
    this->addChild(m_sideMenu, 2);

    auto submitSpr = CCSprite::createWithSpriteFrameName("GJ_newBtn_001.png");
    submitSpr->setScale(.8f);
    auto submitBtn = CCMenuItemExt::createSpriteExtra(submitSpr, [this](auto) { this->onSubmit(); });
    submitBtn->setID("submit-button");
    m_sideMenu->addChild(submitBtn);

    auto reviewSpr = ButtonSprite::create("Review", "goldFont.fnt", "GJ_button_04.png", .8f);
    reviewSpr->setScale(.6f);
    m_reviewBtn = CCMenuItemExt::createSpriteExtra(reviewSpr, [this](auto) { this->onReview(); });
    m_reviewBtn->setID("review-button");
    m_sideMenu->addChild(m_reviewBtn);

    m_isAdmin = probablyAdmin();
    this->updateAdminButtons();

    // Zalith9 without a session yet: log in quietly so the server can confirm it
    if (m_isAdmin && !cachedSession()) {
        m_loginTask.spawn(login(), [this](Result<Session> result) {
            m_isAdmin = result && result.unwrap().isAdmin;
            this->updateAdminButtons();
            if (m_isAdmin) this->reload(); // shows the delete buttons
        });
    }

    float interval = static_cast<float>(Mod::get()->getSettingValue<int64_t>("check-interval"));
    this->schedule(schedule_selector(WorkshopLayer::checkForNewPacks), std::max(10.f, interval));

    this->reload();
    return true;
}

void WorkshopLayer::buildSortButtons() {
    m_sortMenu->removeAllChildren();

    struct Entry { char const* label; SortMode mode; char const* id; };
    constexpr Entry entries[] = {
        { "Recent", SortMode::Recent, "sort-recent" },
        { "Downloads", SortMode::Downloads, "sort-downloads" },
        { "Likes", SortMode::Likes, "sort-likes" },
        { "A-Z", SortMode::Name, "sort-name" },
    };

    for (auto const& entry : entries) {
        bool selected = entry.mode == m_sort;
        auto spr = ButtonSprite::create(entry.label, "bigFont.fnt", selected ? "GJ_button_01.png" : "GJ_button_04.png", .8f);
        spr->setScale(.5f);
        auto mode = entry.mode;
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, mode](auto) { this->onSort(mode); });
        btn->setID(entry.id);
        m_sortMenu->addChild(btn);
    }
    m_sortMenu->updateLayout();
}

void WorkshopLayer::updateAdminButtons() {
    m_reviewBtn->setVisible(m_isAdmin);
    m_sideMenu->updateLayout();
}

void WorkshopLayer::showMessage(std::string const& text) {
    m_statusLabel->setString(text.c_str());
    m_statusLabel->limitLabelWidth(LIST_WIDTH - 30.f, .5f, .2f);
    m_statusLabel->setVisible(!text.empty());
}

void WorkshopLayer::reload() {
    m_list->m_contentLayer->removeAllChildren();
    m_list->m_contentLayer->setContentHeight(LIST_HEIGHT);
    m_list->m_contentLayer->updateLayout();
    m_spinner->setVisible(true);
    this->showMessage("");
    m_prevBtn->setVisible(false);
    m_nextBtn->setVisible(false);
    m_pageLabel->setString("");

    m_listTask.spawn(fetchPacks(m_sort, m_page, m_search), [this](Result<PackPage> result) {
        m_spinner->setVisible(false);
        if (!result) {
            this->showMessage(result.unwrapErr());
            return;
        }
        this->populate(result.unwrap());
    });
}

void WorkshopLayer::populate(PackPage const& page) {
    m_total = page.total;
    m_pageSize = page.pageSize;
    m_page = page.page;
    m_loadedLatest = std::max(m_loadedLatest, page.latestPublishedAt);
    this->setNewPacksAvailable(false);

    auto weak = WeakRef(this);
    bool alt = false;
    for (auto const& pack : page.packs) {
        auto cell = PackCell::create(pack, LIST_WIDTH, PackCell::Mode::Browse, m_isAdmin, alt, [weak] {
            if (auto self = weak.lock()) self->reload();
        });
        m_list->m_contentLayer->addChild(cell);
        alt = !alt;
    }
    m_list->m_contentLayer->setContentHeight(LIST_HEIGHT);
    m_list->m_contentLayer->updateLayout();
    m_list->scrollToTop();

    if (page.packs.empty()) {
        this->showMessage(m_search.empty() ? "No texture packs yet!" : "No texture packs found");
        m_pageLabel->setString("");
    } else {
        int first = m_page * m_pageSize + 1;
        int last = first + static_cast<int>(page.packs.size()) - 1;
        m_pageLabel->setString(fmt::format("{} to {} of {}", first, last, m_total).c_str());
    }

    m_prevBtn->setVisible(m_page > 0);
    m_nextBtn->setVisible((m_page + 1) * m_pageSize < m_total);
}

void WorkshopLayer::setNewPacksAvailable(bool value) {
    m_hasNewPacks = value;
    m_newBadge->setVisible(value);
    m_refreshBtn->stopActionByTag(77);
    if (value) {
        auto pulse = CCRepeatForever::create(CCSequence::create(
            CCEaseSineInOut::create(CCScaleTo::create(.5f, 1.15f)),
            CCEaseSineInOut::create(CCScaleTo::create(.5f, 1.f)),
            nullptr
        ));
        pulse->setTag(77);
        m_refreshBtn->runAction(pulse);
    } else {
        m_refreshBtn->setScale(1.f);
    }
}

void WorkshopLayer::checkForNewPacks(float) {
    if (m_hasNewPacks || m_latestTask.isPending() || m_listTask.isPending()) return;

    m_latestTask.spawn(fetchLatest(), [this](Result<int64_t> result) {
        if (!result) return; // just try again next time
        if (result.unwrap() > m_loadedLatest) {
            this->setNewPacksAvailable(true);
            Notification::create("New texture pack available! Press refresh.", NotificationIcon::Info)->show();
        }
    });
}

void WorkshopLayer::keyBackClicked() {
    this->onBack();
}

void WorkshopLayer::onBack() {
    CCDirector::get()->popSceneWithTransition(.5f, kPopTransitionFade);
}

void WorkshopLayer::onRefresh() {
    m_page = 0;
    this->reload();
}

void WorkshopLayer::onPrevPage() {
    if (m_page <= 0) return;
    m_page--;
    this->reload();
}

void WorkshopLayer::onNextPage() {
    if ((m_page + 1) * m_pageSize >= m_total) return;
    m_page++;
    this->reload();
}

void WorkshopLayer::onSearch() {
    m_search = m_searchInput->getString();
    m_page = 0;
    this->reload();
}

void WorkshopLayer::onSort(SortMode mode) {
    if (mode == m_sort) return;
    m_sort = mode;
    m_page = 0;
    this->buildSortButtons();
    this->reload();
}

void WorkshopLayer::onSubmit() {
    auto weak = WeakRef(this);
    SubmitPopup::create([weak](bool published) {
        // Admin uploads go live immediately, show them
        if (!published) return;
        if (auto self = weak.lock()) self->onRefresh();
    })->show();
}

void WorkshopLayer::onReview() {
    auto weak = WeakRef(this);
    ReviewPopup::create([weak] {
        if (auto self = weak.lock()) self->reload();
    })->show();
}
