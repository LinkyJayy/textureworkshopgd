#include "WorkshopLayer.hpp"
#include "PackCell.hpp"
#include "ReviewPopup.hpp"
#include "SubmitPopup.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/SimpleAxisLayout.hpp>

using namespace geode::prelude;
using namespace workshop;

// workshopFrame.png is 1300x1017 pixels. These are the areas inside it, in its pixels
// (origin top left), so the list and search bar line up with the art at any scale.
static constexpr float FRAME_PX_H = 1017.f;
static const CCRect FRAME_LIST_PX { 78.f, 242.f, 1150.f, 728.f };   // dark inner box
static const CCRect FRAME_SEARCH_PX { 80.f, 158.f, 1143.f, 45.f };  // orange bar on top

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

    // Background, scaled to cover the whole screen
    auto bg = CCSprite::create("workshopBG.png"_spr);
    float bgScale = std::max(win.width / bg->getContentWidth(), win.height / bg->getContentHeight());
    bg->setScale(bgScale);
    bg->setPosition({ win.width / 2, win.height / 2 });
    bg->setID("background");
    this->addChild(bg, -2);

    // The "Texture Packs Workshop" frame, as big as fits with room for the side buttons
    auto frame = CCSprite::create("workshopFrame.png"_spr);
    float frameScale = std::min(
        (win.height - 6.f) / frame->getContentHeight(),
        (win.width - 110.f) / frame->getContentWidth()
    );
    frame->setScale(frameScale);
    frame->setAnchorPoint({ .5f, 1.f });
    frame->setPosition({ win.width / 2, win.height - 3.f });
    frame->setID("frame");
    this->addChild(frame, -1);

    // Converts a rect in frame pixels to a rect on screen
    CCPoint frameOrigin { win.width / 2 - frame->getScaledContentWidth() / 2, win.height - 3.f - frame->getScaledContentHeight() };
    float px = frame->getScaledContentHeight() / FRAME_PX_H;
    auto toScreen = [&](CCRect const& r) {
        return CCRect {
            frameOrigin.x + r.origin.x * px,
            frameOrigin.y + (FRAME_PX_H - r.origin.y - r.size.height) * px,
            r.size.width * px,
            r.size.height * px,
        };
    };
    auto listRect = toScreen(FRAME_LIST_PX);
    auto searchRect = toScreen(FRAME_SEARCH_PX);
    m_listSize = listRect.size;

    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->setID("main-menu");
    this->addChild(menu, 2);

    auto backBtn = CCMenuItemExt::createSpriteExtraWithFrameName("GJ_arrow_01_001.png", 1.f, [this](auto) { this->onBack(); });
    backBtn->setPosition({ 25.f, win.height - 25.f });
    backBtn->setID("back-button");
    menu->addChild(backBtn);

    // Pack list inside the dark box
    m_list = ScrollLayer::create(m_listSize);
    m_list->ignoreAnchorPointForPosition(false);
    m_list->setAnchorPoint({ 0.f, 0.f });
    m_list->setPosition(listRect.origin);
    m_list->m_contentLayer->setLayout(
        SimpleColumnLayout::create()
            ->setMainAxisDirection(AxisDirection::TopToBottom)
            ->setMainAxisAlignment(MainAxisAlignment::Start)
            ->setMainAxisScaling(AxisScaling::Grow)
            ->setGap(0.f)
    );
    m_list->setID("pack-list");
    this->addChild(m_list);

    CCPoint listCenter { listRect.getMidX(), listRect.getMidY() };
    m_spinner = LoadingSpinner::create(40.f);
    m_spinner->setPosition(listCenter);
    m_spinner->setID("loading-spinner");
    this->addChild(m_spinner, 5);

    m_statusLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_statusLabel->setPosition(listCenter);
    m_statusLabel->setID("status-label");
    this->addChild(m_statusLabel, 5);

    // Search bar sits in the orange bar at the top of the frame
    m_searchInput = TextInput::create(CCSize { searchRect.size.width - searchRect.size.height - 8.f, searchRect.size.height }, "Search texture packs...");
    m_searchInput->hideBG();
    m_searchInput->setFontScale(.45f);
    m_searchInput->setPlaceholderScale(.45f);
    m_searchInput->setCommonFilter(CommonFilter::Any);
    m_searchInput->setMaxCharCount(48);
    m_searchInput->setEnterCallback([this](std::string const&) { this->onSearch(); });
    m_searchInput->setPosition({ searchRect.getMidX() - (searchRect.size.height + 8.f) / 2, searchRect.getMidY() });
    m_searchInput->setID("search-input");
    this->addChild(m_searchInput, 2);

    auto searchSpr = CCSprite::createWithSpriteFrameName("gj_findBtn_001.png");
    limitNodeSize(searchSpr, { searchRect.size.height + 4.f, searchRect.size.height + 4.f }, 1.f, .1f);
    auto searchBtn = CCMenuItemExt::createSpriteExtra(searchSpr, [this](auto) { this->onSearch(); });
    searchBtn->setPosition({ searchRect.getMaxX() - searchRect.size.height / 2 - 2.f, searchRect.getMidY() });
    searchBtn->setID("search-button");
    menu->addChild(searchBtn);

    // "1 to 10 of 42"
    m_pageLabel = CCLabelBMFont::create("", "goldFont.fnt");
    m_pageLabel->setAnchorPoint({ 1.f, 1.f });
    m_pageLabel->setScale(.45f);
    m_pageLabel->setPosition({ win.width - 5.f, win.height - 3.f });
    m_pageLabel->setID("page-label");
    this->addChild(m_pageLabel, 2);

    // Page arrows beside the frame
    m_prevBtn = CCMenuItemExt::createSpriteExtraWithFrameName("GJ_arrow_03_001.png", .8f, [this](auto) { this->onPrevPage(); });
    m_prevBtn->setPosition({ (frameOrigin.x) / 2, listCenter.y });
    m_prevBtn->setID("prev-page-button");
    menu->addChild(m_prevBtn);

    auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
    nextSpr->setScale(.8f);
    nextSpr->setFlipX(true);
    m_nextBtn = CCMenuItemExt::createSpriteExtra(nextSpr, [this](auto) { this->onNextPage(); });
    m_nextBtn->setPosition({ win.width - frameOrigin.x / 2, listCenter.y });
    m_nextBtn->setID("next-page-button");
    menu->addChild(m_nextBtn);

    // Refresh in the bottom left corner, lights up when there's something new
    auto refreshSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
    refreshSpr->setScale(.8f);
    m_refreshBtn = CCMenuItemExt::createSpriteExtra(refreshSpr, [this](auto) { this->onRefresh(); });
    m_refreshBtn->setPosition({ 25.f, 25.f });
    m_refreshBtn->setID("refresh-button");
    menu->addChild(m_refreshBtn);

    m_newBadge = CCSprite::createWithSpriteFrameName("exMark_001.png");
    m_newBadge->setScale(.5f);
    m_newBadge->setPosition({ m_refreshBtn->getContentWidth() - 3.f, m_refreshBtn->getContentHeight() - 3.f });
    m_newBadge->setVisible(false);
    m_newBadge->setID("new-packs-badge");
    m_refreshBtn->addChild(m_newBadge, 5);

    // Submit + admin review in the bottom right corner
    m_sideMenu = CCMenu::create();
    m_sideMenu->setContentSize({ 50.f, 120.f });
    m_sideMenu->setAnchorPoint({ .5f, 0.f });
    m_sideMenu->setPosition({ win.width - 25.f, 6.f });
    m_sideMenu->setLayout(
        SimpleColumnLayout::create()
            ->setMainAxisDirection(AxisDirection::BottomToTop)
            ->setMainAxisAlignment(MainAxisAlignment::Start)
            ->setGap(6.f)
    );
    m_sideMenu->setID("side-menu");
    this->addChild(m_sideMenu, 2);

    auto submitSpr = CCSprite::createWithSpriteFrameName("GJ_newBtn_001.png");
    submitSpr->setScale(.7f);
    auto submitBtn = CCMenuItemExt::createSpriteExtra(submitSpr, [this](auto) { this->onSubmit(); });
    submitBtn->setID("submit-button");
    m_sideMenu->addChild(submitBtn);

    auto reviewSpr = ButtonSprite::create("Review", "goldFont.fnt", "GJ_button_04.png", .8f);
    reviewSpr->setScale(.55f);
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
            if (m_isAdmin) this->reload(); // shows the admin buttons
        });
    }

    float interval = static_cast<float>(Mod::get()->getSettingValue<int64_t>("check-interval"));
    this->schedule(schedule_selector(WorkshopLayer::checkForNewPacks), std::max(10.f, interval));

    this->reload();
    return true;
}

void WorkshopLayer::updateAdminButtons() {
    m_reviewBtn->setVisible(m_isAdmin);
    m_sideMenu->updateLayout();
}

void WorkshopLayer::showMessage(std::string const& text) {
    m_statusLabel->setString(text.c_str());
    m_statusLabel->limitLabelWidth(m_listSize.width - 30.f, .5f, .2f);
    m_statusLabel->setVisible(!text.empty());
}

void WorkshopLayer::reload() {
    m_list->m_contentLayer->removeAllChildren();
    m_list->m_contentLayer->setContentHeight(m_listSize.height);
    m_list->m_contentLayer->updateLayout();
    m_spinner->setVisible(true);
    this->showMessage("");
    m_prevBtn->setVisible(false);
    m_nextBtn->setVisible(false);
    m_pageLabel->setString("");

    m_listTask.spawn(fetchPacks(SortMode::Recent, m_page, m_search), [this](Result<PackPage> result) {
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
    for (auto const& pack : page.packs) {
        auto cell = PackCell::create(pack, m_listSize.width, PackCell::Mode::Browse, m_isAdmin, [weak] {
            if (auto self = weak.lock()) self->reload();
        });
        m_list->m_contentLayer->addChild(cell);
    }
    m_list->m_contentLayer->setContentHeight(m_listSize.height);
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
