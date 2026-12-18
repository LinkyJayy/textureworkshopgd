#include "PackCell.hpp"
#include "PackInfoPopup.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>

using namespace geode::prelude;
using namespace workshop;

void downloadPack(async::TaskHolder<Result<asp::fs::Path>>& task, Pack const& pack, Function<void(bool ok)> done) {
    if (!packsDir()) {
        FLAlertLayer::create("Texture Loader missing", "Texture Pack Workshop needs the <cy>Texture Loader</c> mod to install packs.", "OK")->show();
        if (done) done(false);
        return;
    }

    task.spawn(download(pack), [name = pack.name, done = std::move(done)](Result<asp::fs::Path> result) mutable {
        if (result) {
            Notification::create(fmt::format("Downloaded {}! Apply it in Texture Packs.", name), NotificationIcon::Success)->show();
        } else {
            FLAlertLayer::create("Download failed", result.unwrapErr(), "OK")->show();
        }
        if (done) done(result.isOk());
    });
}

CCNode* createPackIcon(Pack const& pack, float size) {
    constexpr float BORDER = 2.f;

    auto node = CCNode::create();
    node->setContentSize({ size, size });
    node->setAnchorPoint({ .5f, .5f });

    // White frame like in the mockup
    auto frame = CCLayerColor::create({ 255, 255, 255, 255 }, size, size);
    node->addChild(frame);
    auto inner = CCLayerColor::create({ 0, 0, 0, 255 }, size - BORDER * 2, size - BORDER * 2);
    inner->setPosition({ BORDER, BORDER });
    node->addChild(inner);

    float iconSize = size - BORDER * 2;
    if (pack.hasIcon) {
        auto icon = LazySprite::create({ iconSize, iconSize }, true);
        icon->setAutoResize(true);
        icon->loadFromUrl(iconUrl(pack.id));
        icon->setPosition({ size / 2, size / 2 });
        icon->setID("icon");
        node->addChild(icon);
    } else {
        auto icon = CCSprite::create("workshopBtn.png"_spr);
        limitNodeSize(icon, { iconSize - 6.f, iconSize - 6.f }, 1.f, .1f);
        icon->setPosition({ size / 2, size / 2 });
        icon->setID("icon");
        node->addChild(icon);
    }
    return node;
}

PackCell* PackCell::create(Pack pack, float width, Mode mode, bool isAdmin, RefreshCallback onRefresh) {
    auto ret = new PackCell();
    if (ret->init(std::move(pack), width, mode, isAdmin, std::move(onRefresh))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PackCell::init(Pack pack, float width, Mode mode, bool isAdmin, RefreshCallback onRefresh) {
    if (!CCNode::init()) return false;

    m_pack = std::move(pack);
    m_mode = mode;
    m_isAdmin = isAdmin;
    m_onRefresh = std::move(onRefresh);

    this->setContentSize({ width, HEIGHT });
    this->setAnchorPoint({ .5f, .5f });
    this->setID(fmt::format("pack-cell-{}", m_pack.id));

    constexpr float ICON_SIZE = 56.f;
    auto icon = createPackIcon(m_pack, ICON_SIZE);
    icon->setPosition({ 8.f + ICON_SIZE / 2, HEIGHT / 2 });
    icon->setID("icon");
    this->addChild(icon);

    const float textX = ICON_SIZE + 18.f;
    const float rightSpace = mode == Mode::Browse ? 50.f : 140.f;
    const float textWidth = width - textX - rightSpace;

    auto name = CCLabelBMFont::create(m_pack.name.c_str(), "bigFont.fnt");
    name->setAnchorPoint({ 0.f, .5f });
    name->limitLabelWidth(textWidth - 22.f, .5f, .1f);
    name->setPosition({ textX, HEIGHT - 17.f });
    name->setID("name-label");
    this->addChild(name);

    auto author = CCLabelBMFont::create(fmt::format("By {}", m_pack.author).c_str(), "goldFont.fnt");
    author->setAnchorPoint({ 0.f, .5f });
    author->limitLabelWidth(textWidth, .6f, .1f);
    author->setPosition({ textX, HEIGHT / 2 });
    author->setID("author-label");
    this->addChild(author);

    // Downloads, likes and size spread along the bottom row
    auto stats = CCNode::create();
    stats->setID("stats");
    stats->setPosition({ textX, 10.f });
    this->addChild(stats);

    auto addStat = [&](char const* frame, std::string const& text, float x) -> CCLabelBMFont* {
        auto statIcon = CCSprite::createWithSpriteFrameName(frame);
        statIcon->setScale(.5f);
        statIcon->setPosition({ x + 5.f, 0.f });
        stats->addChild(statIcon);

        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->setScale(.4f);
        label->setAnchorPoint({ 0.f, .5f });
        label->setPosition({ x + 15.f, 0.f });
        stats->addChild(label);
        return label;
    };
    float statGap = std::max(60.f, (textWidth - 40.f) / 2.f);
    m_downloadsLabel = addStat("GJ_downloadsIcon_001.png", formatCount(m_pack.downloads), 0.f);
    m_likesLabel = addStat("GJ_likesIcon_001.png", formatCount(m_pack.likes), statGap);

    auto sizeLabel = CCLabelBMFont::create(formatSize(m_pack.fileSize).c_str(), "goldFont.fnt");
    sizeLabel->setScale(.5f);
    sizeLabel->setOpacity(200);
    sizeLabel->setAnchorPoint({ 0.f, .5f });
    sizeLabel->setPosition({ statGap * 2.f, 0.f });
    stats->addChild(sizeLabel);

    // Buttons
    m_menu = CCMenu::create();
    m_menu->setID("button-menu");
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({ 0.f, 0.f });
    m_menu->setPosition({ 0.f, 0.f });
    m_menu->setContentSize({ width, HEIGHT });
    this->addChild(m_menu);

    auto infoSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
    infoSpr->setScale(.6f);
    auto infoBtn = CCMenuItemExt::createSpriteExtra(infoSpr, [this](auto) { this->onInfo(); });
    infoBtn->setID("info-button");
    infoBtn->setPosition({ textX + name->getScaledContentWidth() + 11.f, HEIGHT - 17.f });
    m_menu->addChild(infoBtn);

    auto downloadSpr = CCSprite::create("downloadBtn.png"_spr);
    limitNodeSize(downloadSpr, { 40.f, 40.f }, 1.f, .1f);
    m_downloadBtn = CCMenuItemExt::createSpriteExtra(downloadSpr, [this](auto) { this->onDownload(); });
    m_downloadBtn->setID("download-button");
    m_menu->addChild(m_downloadBtn);

    // Small tick when the pack is already in the packs folder
    m_installedMark = CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
    m_installedMark->setScale(.45f);
    m_installedMark->setPosition({ m_downloadBtn->getContentWidth() - 4.f, 6.f });
    m_installedMark->setID("installed-mark");
    m_downloadBtn->addChild(m_installedMark, 5);

    if (mode == Mode::Browse) {
        m_downloadBtn->setPosition({ width - 28.f, HEIGHT / 2 });
    } else {
        m_downloadBtn->setPosition({ width - 115.f, HEIGHT / 2 });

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

    this->updateDownloadButton();
    return true;
}

void PackCell::updateDownloadButton(bool busy) {
    m_downloadBtn->setEnabled(!busy);
    if (auto spr = typeinfo_cast<CCSprite*>(m_downloadBtn->getNormalImage())) {
        spr->setColor(busy ? ccColor3B { 120, 120, 120 } : ccColor3B { 255, 255, 255 });
    }
    m_installedMark->setVisible(!busy && isInstalled(m_pack));
}

void PackCell::updatePack(Pack const& pack) {
    m_pack = pack;
    m_downloadsLabel->setString(formatCount(m_pack.downloads).c_str());
    m_likesLabel->setString(formatCount(m_pack.likes).c_str());
    this->updateDownloadButton(m_downloadTask.isPending());
}

void PackCell::onDownload() {
    this->updateDownloadButton(true);
    downloadPack(m_downloadTask, m_pack, [this](bool ok) {
        if (ok && m_mode == Mode::Browse) {
            m_pack.downloads += 1;
            m_downloadsLabel->setString(formatCount(m_pack.downloads).c_str());
        }
        this->updateDownloadButton(false);
    });
}

void PackCell::onInfo() {
    auto weak = WeakRef(this);
    PackInfoPopup::create(
        m_pack,
        m_mode == Mode::Browse,
        m_isAdmin && m_mode == Mode::Browse,
        [weak](Pack const& pack) {
            if (auto self = weak.lock()) self->updatePack(pack);
        },
        [weak] {
            if (auto self = weak.lock()) {
                auto refresh = std::move(self->m_onRefresh);
                if (refresh) refresh();
            }
        }
    )->show();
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
