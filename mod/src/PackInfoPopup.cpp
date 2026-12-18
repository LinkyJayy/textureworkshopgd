#include "PackInfoPopup.hpp"
#include "PackCell.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/ui/MDTextArea.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>

using namespace geode::prelude;
using namespace workshop;

static constexpr float WIDTH = 360.f;
static constexpr float HEIGHT = 250.f;

PackInfoPopup* PackInfoPopup::create(Pack pack, bool browse, bool isAdmin, ChangedCallback onChanged, RemovedCallback onRemoved) {
    auto ret = new PackInfoPopup();
    if (ret->init(std::move(pack), browse, isAdmin, std::move(onChanged), std::move(onRemoved))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PackInfoPopup::init(Pack pack, bool browse, bool isAdmin, ChangedCallback onChanged, RemovedCallback onRemoved) {
    if (!Popup::init(WIDTH, HEIGHT)) return false;

    m_pack = std::move(pack);
    m_onChanged = std::move(onChanged);
    m_onRemoved = std::move(onRemoved);
    this->setID("PackInfoPopup"_spr);

    this->setTitle(m_pack.name);
    if (m_title) limitNodeWidth(m_title, WIDTH - 70.f, m_title->getScale(), .2f);

    constexpr float ICON_SIZE = 60.f;
    auto icon = createPackIcon(m_pack, ICON_SIZE);
    icon->setPosition({ 25.f + ICON_SIZE / 2, HEIGHT - 75.f });
    icon->setID("icon");
    m_mainLayer->addChild(icon);

    const float textX = 25.f + ICON_SIZE + 14.f;

    auto author = CCLabelBMFont::create(fmt::format("By {}", m_pack.author).c_str(), "goldFont.fnt");
    author->setAnchorPoint({ 0.f, .5f });
    author->limitLabelWidth(WIDTH - textX - 20.f, .65f, .1f);
    author->setPosition({ textX, HEIGHT - 57.f });
    author->setID("author-label");
    m_mainLayer->addChild(author);

    auto addStat = [&](char const* frame, std::string const& text, float x) -> CCLabelBMFont* {
        auto statIcon = CCSprite::createWithSpriteFrameName(frame);
        statIcon->setScale(.55f);
        statIcon->setPosition({ x + 6.f, HEIGHT - 87.f });
        m_mainLayer->addChild(statIcon);

        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->setScale(.4f);
        label->setAnchorPoint({ 0.f, .5f });
        label->setPosition({ x + 16.f, HEIGHT - 87.f });
        m_mainLayer->addChild(label);
        return label;
    };
    m_downloadsLabel = addStat("GJ_downloadsIcon_001.png", "", textX);
    m_likesLabel = addStat("GJ_likesIcon_001.png", "", textX + 75.f);

    auto sizeLabel = CCLabelBMFont::create(formatSize(m_pack.fileSize).c_str(), "goldFont.fnt");
    sizeLabel->setScale(.55f);
    sizeLabel->setAnchorPoint({ 0.f, .5f });
    sizeLabel->setPosition({ textX + 150.f, HEIGHT - 87.f });
    m_mainLayer->addChild(sizeLabel);

    // Description in a dark box
    const CCSize descSize { WIDTH - 40.f, 80.f };
    auto descBG = NineSlice::create("square02b_001.png", { 0, 0, 80, 80 });
    descBG->setColor({ 0, 0, 0 });
    descBG->setOpacity(80);
    descBG->setContentSize(descSize);
    descBG->setPosition({ WIDTH / 2, 92.f });
    descBG->setID("description-background");
    m_mainLayer->addChild(descBG);

    auto descText = m_pack.description.empty() ? std::string("*No description.*") : m_pack.description;
    auto desc = MDTextArea::create(descText, descSize - CCSize { 10.f, 6.f });
    desc->ignoreAnchorPointForPosition(false);
    desc->setAnchorPoint({ .5f, .5f });
    desc->setPosition({ WIDTH / 2, 92.f });
    desc->setID("description");
    m_mainLayer->addChild(desc);

    // Bottom buttons: like, download, (delete)
    if (browse) {
        auto likeSpr = CCSprite::createWithSpriteFrameName("GJ_likeBtn_001.png");
        likeSpr->setScale(.8f);
        m_likeBtn = CCMenuItemExt::createSpriteExtra(likeSpr, [this](auto) { this->onLike(); });
        m_likeBtn->setID("like-button");
        m_likeBtn->setPosition({ WIDTH / 2 - 40.f, 28.f });
        m_buttonMenu->addChild(m_likeBtn);
    }

    auto downloadSpr = CCSprite::create("downloadBtn.png"_spr);
    limitNodeSize(downloadSpr, { 38.f, 38.f }, 1.f, .1f);
    m_downloadBtn = CCMenuItemExt::createSpriteExtra(downloadSpr, [this](auto) { this->onDownload(); });
    m_downloadBtn->setID("download-button");
    m_downloadBtn->setPosition({ browse ? WIDTH / 2 + 40.f : WIDTH / 2, 28.f });
    m_buttonMenu->addChild(m_downloadBtn);

    if (isAdmin) {
        auto delSpr = ButtonSprite::create("Delete", "goldFont.fnt", "GJ_button_06.png", .8f);
        delSpr->setScale(.6f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this](auto) { this->onDelete(); });
        delBtn->setID("delete-button");
        delBtn->setPosition({ WIDTH - 45.f, 25.f });
        m_buttonMenu->addChild(delBtn);
    }

    this->updateStats();
    return true;
}

void PackInfoPopup::updateStats() {
    m_downloadsLabel->setString(formatCount(m_pack.downloads).c_str());
    m_likesLabel->setString(formatCount(m_pack.likes).c_str());
    if (m_likeBtn) {
        // Bright when liked, faded when not
        auto spr = static_cast<CCSprite*>(m_likeBtn->getNormalImage());
        spr->setColor(m_pack.liked ? ccColor3B { 255, 255, 255 } : ccColor3B { 125, 125, 125 });
    }
}

void PackInfoPopup::notifyChanged() {
    if (m_onChanged) m_onChanged(m_pack);
}

void PackInfoPopup::onLike() {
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
        this->updateStats();
        this->notifyChanged();
        if (m_pack.liked) {
            Notification::create(fmt::format("Liked {}", m_pack.name), NotificationIcon::Success)->show();
        }
    });
}

void PackInfoPopup::onDownload() {
    m_downloadBtn->setEnabled(false);
    downloadPack(m_downloadTask, m_pack, [this](bool ok) {
        m_downloadBtn->setEnabled(true);
        if (ok && m_pack.status == "approved") {
            m_pack.downloads += 1;
            this->updateStats();
        }
        this->notifyChanged();
    });
}

void PackInfoPopup::onDelete() {
    Ref<PackInfoPopup> self = this;
    createQuickPopup(
        "Delete pack",
        fmt::format("Permanently delete <cy>{}</c> from the workshop?", m_pack.name),
        "Cancel", "Delete",
        [self](FLAlertLayer*, bool yes) {
            if (!yes || self->m_deleteTask.isPending()) return;
            self->m_deleteTask.spawn(remove(self->m_pack.id), [self](Result<> result) {
                if (!result) {
                    FLAlertLayer::create("Error", result.unwrapErr(), "OK")->show();
                    return;
                }
                Notification::create(fmt::format("Deleted {}", self->m_pack.name), NotificationIcon::Success)->show();
                auto onRemoved = std::move(self->m_onRemoved);
                self->onClose(nullptr);
                if (onRemoved) onRemoved();
            });
        }
    );
}
