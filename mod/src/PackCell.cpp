#include "PackCell.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>

using namespace geode::prelude;
using namespace workshop;

PackCell* PackCell::create(Pack pack, float width, Mode mode, bool isAdmin, bool alt, RefreshCallback onRefresh) {
    auto ret = new PackCell();
    if (ret->init(std::move(pack), width, mode, isAdmin, alt, std::move(onRefresh))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PackCell::init(Pack pack, float width, Mode mode, bool isAdmin, bool alt, RefreshCallback onRefresh) {
    if (!CCNode::init()) return false;

    m_pack = std::move(pack);
    m_mode = mode;
    m_onRefresh = std::move(onRefresh);

    this->setContentSize({ width, HEIGHT });
    this->setAnchorPoint({ .5f, .5f });
    this->setID(fmt::format("pack-cell-{}", m_pack.id));

    // Same brown stripes as the online level list
    auto bg = CCLayerColor::create(alt ? ccColor4B { 161, 88, 44, 255 } : ccColor4B { 194, 114, 62, 255 }, width, HEIGHT);
    bg->setID("background");
    this->addChild(bg);

    // Icon (pack.png from the zip, or the workshop icon)
    constexpr float ICON_SIZE = 46.f;
    if (m_pack.hasIcon) {
        auto icon = LazySprite::create({ ICON_SIZE, ICON_SIZE }, true);
        icon->setAutoResize(true);
        icon->loadFromUrl(iconUrl(m_pack.id));
        icon->setPosition({ 32.f, HEIGHT / 2 });
        icon->setID("icon");
        this->addChild(icon);
    } else {
        auto icon = CCSprite::createWithSpriteFrameName("workshopBtn.png"_spr);
        limitNodeSize(icon, { ICON_SIZE, ICON_SIZE }, 1.f, .1f);
        icon->setPosition({ 32.f, HEIGHT / 2 });
        icon->setID("icon");
        this->addChild(icon);
    }

    const float textX = 62.f;
    const float rightSpace = mode == Mode::Browse ? 130.f : 150.f;

    auto name = CCLabelBMFont::create(m_pack.name.c_str(), "bigFont.fnt");
    name->setAnchorPoint({ 0.f, .5f });
    name->limitLabelWidth(width - textX - rightSpace - 20.f, .55f, .1f);
    name->setPosition({ textX, HEIGHT - 18.f });
    name->setID("name-label");
    this->addChild(name);

    auto author = CCLabelBMFont::create(fmt::format("By {}", m_pack.author).c_str(), "goldFont.fnt");
    author->setAnchorPoint({ 0.f, .5f });
    author->limitLabelWidth(width - textX - rightSpace, .5f, .1f);
    author->setPosition({ textX, HEIGHT / 2 - 1.f });
    author->setID("author-label");
    this->addChild(author);

    // Stats row
    auto stats = CCNode::create();
    stats->setID("stats");
    stats->setAnchorPoint({ 0.f, .5f });
    stats->setPosition({ textX, 13.f });
    stats->setContentSize({ 200.f, 14.f });
    this->addChild(stats);

    auto addStat = [&](char const* frame, std::string const& text, float x) -> CCLabelBMFont* {
        auto icon = CCSprite::createWithSpriteFrameName(frame);
        icon->setScale(.45f);
        icon->setPosition({ x + 5.f, 7.f });
        stats->addChild(icon);

        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->setScale(.35f);
        label->setAnchorPoint({ 0.f, .5f });
        label->setPosition({ x + 13.f, 7.f });
        stats->addChild(label);
        return label;
    };
    m_downloadsLabel = addStat("GJ_downloadsIcon_001.png", formatCount(m_pack.downloads), 0.f);
    m_likesLabel = addStat("GJ_likesIcon_001.png", formatCount(m_pack.likes), 60.f);

    auto sizeLabel = CCLabelBMFont::create(formatSize(m_pack.fileSize).c_str(), "bigFont.fnt");
    sizeLabel->setScale(.3f);
    sizeLabel->setOpacity(170);
    sizeLabel->setAnchorPoint({ 0.f, .5f });
    sizeLabel->setPosition({ 120.f, 7.f });
    stats->addChild(sizeLabel);

    // Buttons
    m_menu = CCMenu::create();
    m_menu->setID("button-menu");
    m_menu->setPosition({ 0.f, 0.f });
    m_menu->setContentSize({ width, HEIGHT });
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({ 0.f, 0.f });
    this->addChild(m_menu);

    auto infoSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
    infoSpr->setScale(.55f);
    auto infoBtn = CCMenuItemExt::createSpriteExtra(infoSpr, [this](auto) { this->onInfo(); });
    infoBtn->setID("info-button");
    infoBtn->setPosition({ textX + name->getScaledContentWidth() + 10.f, HEIGHT - 18.f });
    m_menu->addChild(infoBtn);

    if (mode == Mode::Browse) {
        m_downloadBtn = CCMenuItemExt::createSpriteExtra(CCNode::create(), [this](auto) { this->onDownload(); });
        m_downloadBtn->setID("download-button");
        m_downloadBtn->setPosition({ width - 42.f, HEIGHT / 2 });
        m_menu->addChild(m_downloadBtn);
        this->updateDownloadButton();

        m_likeBtn = CCMenuItemExt::createSpriteExtra(CCSprite::createWithSpriteFrameName("GJ_likeBtn_001.png"), [this](auto) { this->onLike(); });
        m_likeBtn->setID("like-button");
        m_likeBtn->setPosition({ width - 100.f, HEIGHT / 2 });
        m_menu->addChild(m_likeBtn);
        this->updateLikeButton();

        if (isAdmin) {
            auto delSpr = CCSprite::createWithSpriteFrameName("GJ_deleteIcon_001.png");
            delSpr->setScale(.5f);
            auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this](auto) { this->onDelete(); });
            delBtn->setID("delete-button");
            delBtn->setPosition({ width - 9.f, HEIGHT - 9.f });
            m_menu->addChild(delBtn);
        }
    } else {
        m_downloadBtn = CCMenuItemExt::createSpriteExtra(CCNode::create(), [this](auto) { this->onDownload(); });
        m_downloadBtn->setID("download-button");
        m_downloadBtn->setPosition({ width - 120.f, HEIGHT / 2 });
        m_menu->addChild(m_downloadBtn);
        this->updateDownloadButton();

        auto approveSpr = ButtonSprite::create("Approve", "bigFont.fnt", "GJ_button_01.png", .7f);
        approveSpr->setScale(.55f);
        auto approveBtn = CCMenuItemExt::createSpriteExtra(approveSpr, [this](auto) { this->onApprove(); });
        approveBtn->setID("approve-button");
        approveBtn->setPosition({ width - 45.f, HEIGHT / 2 + 13.f });
        m_menu->addChild(approveBtn);

        auto denySpr = ButtonSprite::create("Deny", "bigFont.fnt", "GJ_button_06.png", .7f);
        denySpr->setScale(.55f);
        auto denyBtn = CCMenuItemExt::createSpriteExtra(denySpr, [this](auto) { this->onDeny(); });
        denyBtn->setID("deny-button");
        denyBtn->setPosition({ width - 45.f, HEIGHT / 2 - 13.f });
        m_menu->addChild(denyBtn);
    }

    return true;
}

void PackCell::updateDownloadButton(bool busy) {
    if (!m_downloadBtn) return;

    bool installed = isInstalled(m_pack);
    char const* text = busy ? "..." : (m_mode == Mode::Review ? "Test" : (installed ? "Got" : "Get"));
    char const* bg = installed && !busy ? "GJ_button_02.png" : "GJ_button_01.png";

    auto spr = ButtonSprite::create(text, 40, true, "bigFont.fnt", bg, 30.f, .7f);
    spr->setScale(.75f);
    m_downloadBtn->setNormalImage(spr);
    m_downloadBtn->setContentSize(spr->getScaledContentSize());
    spr->setPosition(spr->getScaledContentSize() / 2);
    m_downloadBtn->setEnabled(!busy);
}

void PackCell::updateLikeButton() {
    if (!m_likeBtn) return;
    auto spr = static_cast<CCSprite*>(m_likeBtn->getNormalImage());
    spr->setScale(.6f);
    // Bright when liked, faded when not
    spr->setColor(m_pack.liked ? ccColor3B { 255, 255, 255 } : ccColor3B { 120, 120, 120 });
    m_likeBtn->setContentSize(spr->getScaledContentSize());
    spr->setPosition(spr->getScaledContentSize() / 2);
    m_likesLabel->setString(formatCount(m_pack.likes).c_str());
}

void PackCell::onInfo() {
    auto desc = m_pack.description.empty() ? std::string("<cg>No description.</c>") : m_pack.description;
    auto text = fmt::format(
        "{}\n\n<cy>By:</c> {}\n<cy>Size:</c> {}\n<cy>Downloads:</c> {}\n<cy>Likes:</c> {}",
        desc, m_pack.author, formatSize(m_pack.fileSize), m_pack.downloads, m_pack.likes
    );
    FLAlertLayer::create(nullptr, m_pack.name.c_str(), text, "OK", nullptr, 360.f)->show();
}

void PackCell::onDownload() {
    if (!packsDir()) {
        FLAlertLayer::create("Texture Loader missing", "Texture Pack Workshop needs the <cy>Texture Loader</c> mod to install packs.", "OK")->show();
        return;
    }

    this->updateDownloadButton(true);
    m_downloadTask.spawn(download(m_pack), [this](Result<asp::fs::Path> result) {
        if (result) {
            if (m_mode == Mode::Browse) {
                m_pack.downloads += 1;
                m_downloadsLabel->setString(formatCount(m_pack.downloads).c_str());
            }
            Notification::create(
                fmt::format("Downloaded {}! Apply it in Texture Packs.", m_pack.name),
                NotificationIcon::Success
            )->show();
        } else {
            FLAlertLayer::create("Download failed", result.unwrapErr(), "OK")->show();
        }
        this->updateDownloadButton(false);
    });
}

void PackCell::onLike() {
    if (m_likeTask.isPending()) return;
    m_likeBtn->setEnabled(false);
    m_likeTask.spawn(toggleLike(m_pack.id), [this](Result<LikeResult> result) {
        m_likeBtn->setEnabled(true);
        if (!result) {
            FLAlertLayer::create("Couldn't like", result.unwrapErr(), "OK")->show();
            return;
        }
        m_pack.liked = result.unwrap().liked;
        m_pack.likes = result.unwrap().likes;
        this->updateLikeButton();
    });
}

void PackCell::runAdminAction(std::string doneMessage, arc::Future<Result<>> future) {
    if (m_adminTask.isPending()) return;
    m_menu->setEnabled(false);
    m_adminTask.spawn(std::move(future), [this, doneMessage = std::move(doneMessage)](Result<> result) {
        m_menu->setEnabled(true);
        if (!result) {
            FLAlertLayer::create("Error", result.unwrapErr(), "OK")->show();
            return;
        }
        Notification::create(doneMessage, NotificationIcon::Success)->show();
        // Run it next frame: the refresh rebuilds the list, which destroys this cell
        queueInMainThread([refresh = std::move(m_onRefresh)]() mutable {
            if (refresh) refresh();
        });
    });
}

void PackCell::onApprove() {
    this->runAdminAction(fmt::format("Approved {}", m_pack.name), approve(m_pack.id));
}

void PackCell::onDeny() {
    Ref<PackCell> self = this;
    createQuickPopup(
        "Deny pack",
        fmt::format("Deny <cy>{}</c> by <cg>{}</c>? The upload will be deleted.", m_pack.name, m_pack.author),
        "Cancel", "Deny",
        [self](FLAlertLayer*, bool yes) {
            if (yes) self->runAdminAction(fmt::format("Denied {}", self->m_pack.name), deny(self->m_pack.id));
        }
    );
}

void PackCell::onDelete() {
    Ref<PackCell> self = this;
    createQuickPopup(
        "Delete pack",
        fmt::format("Permanently delete <cy>{}</c> from the workshop?", m_pack.name),
        "Cancel", "Delete",
        [self](FLAlertLayer*, bool yes) {
            if (yes) self->runAdminAction(fmt::format("Deleted {}", self->m_pack.name), remove(self->m_pack.id));
        }
    );
}
