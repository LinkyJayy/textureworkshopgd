#include "SubmitPopup.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/ui/Notification.hpp>

using namespace geode::prelude;
using namespace workshop;

SubmitPopup* SubmitPopup::create(DoneCallback onDone) {
    auto ret = new SubmitPopup();
    if (ret->init(std::move(onDone))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool SubmitPopup::init(DoneCallback onDone) {
    if (!Popup::init(360.f, 250.f)) return false;

    m_onDone = std::move(onDone);
    m_isAdmin = probablyAdmin();
    this->setID("SubmitPopup"_spr);
    this->setTitle(m_isAdmin ? "Upload Texture Pack" : "Submit Texture Pack");

    auto size = m_mainLayer->getContentSize();

    auto info = CCLabelBMFont::create(
        m_isAdmin
            ? "As an admin, your upload is published right away."
            : "Submissions appear once Zalith9 approves them.",
        "chatFont.fnt"
    );
    info->setScale(.6f);
    info->setColor({ 200, 230, 255 });
    info->setPosition({ size.width / 2, size.height - 42.f });
    info->setID("info-label");
    m_mainLayer->addChild(info);

    m_nameInput = TextInput::create(280.f, "Pack name");
    m_nameInput->setLabel("Name");
    m_nameInput->setCommonFilter(CommonFilter::Any);
    m_nameInput->setMaxCharCount(48);
    m_nameInput->setPosition({ size.width / 2, size.height - 80.f });
    m_nameInput->setID("name-input");
    m_mainLayer->addChild(m_nameInput);

    m_descInput = TextInput::create(CCSize { 280.f, 44.f }, "Description (optional)", "chatFont.fnt");
    m_descInput->setLabel("Description");
    m_descInput->setCommonFilter(CommonFilter::Text);
    m_descInput->setMultiline(true);
    m_descInput->setMaxCharCount(500);
    m_descInput->setPosition({ size.width / 2, size.height - 135.f });
    m_descInput->setID("description-input");
    m_mainLayer->addChild(m_descInput);

    auto pickSpr = ButtonSprite::create("Choose .zip", "bigFont.fnt", "GJ_button_04.png", .7f);
    pickSpr->setScale(.7f);
    auto pickBtn = CCMenuItemExt::createSpriteExtra(pickSpr, [this](auto) { this->onPickFile(); });
    pickBtn->setPosition({ size.width / 2 - 70.f, 62.f });
    pickBtn->setID("pick-file-button");
    m_buttonMenu->addChild(pickBtn);

    m_fileLabel = CCLabelBMFont::create("No file selected", "chatFont.fnt");
    m_fileLabel->setAnchorPoint({ 0.f, .5f });
    m_fileLabel->setPosition({ size.width / 2 - 15.f, 62.f });
    m_fileLabel->limitLabelWidth(150.f, .6f, .2f);
    m_fileLabel->setColor({ 255, 200, 120 });
    m_fileLabel->setID("file-label");
    m_mainLayer->addChild(m_fileLabel);

    auto submitSpr = ButtonSprite::create(m_isAdmin ? "Publish" : "Submit", "goldFont.fnt", "GJ_button_01.png", .9f);
    m_submitBtn = CCMenuItemExt::createSpriteExtra(submitSpr, [this](auto) { this->onSubmit(); });
    m_submitBtn->setPosition({ size.width / 2, 25.f });
    m_submitBtn->setID("submit-button");
    m_buttonMenu->addChild(m_submitBtn);

    return true;
}

void SubmitPopup::setBusy(bool busy) {
    m_submitBtn->setEnabled(!busy);
    auto label = busy ? "Uploading..." : (m_isAdmin ? "Publish" : "Submit");
    if (auto spr = typeinfo_cast<ButtonSprite*>(m_submitBtn->getNormalImage())) {
        spr->setString(label);
    }
}

void SubmitPopup::onPickFile() {
    file::FilePickOptions options;
    options.filters.push_back({ "Texture pack (.zip)", { "*.zip" } });

    m_pickTask.spawn(file::pick(file::PickMode::OpenFile, std::move(options)), [this](file::PickResult result) {
        if (!result) {
            FLAlertLayer::create("Error", fmt::format("Couldn't open the file picker: {}", result.unwrapErr()), "OK")->show();
            return;
        }
        auto picked = std::move(result).unwrap();
        if (!picked) return; // cancelled

        m_file = std::move(*picked);
        std::string name = "pack.zip";
        if (auto fn = m_file->filename()) name = std::string(fn->string());
        m_fileLabel->setString(name.c_str());
        m_fileLabel->limitLabelWidth(150.f, .6f, .2f);
        m_fileLabel->setColor({ 120, 255, 120 });

        // Fill in the name from the file if it's still empty
        if (m_nameInput->getString().empty()) {
            if (auto stem = m_file->stem()) m_nameInput->setString(std::string(*stem).substr(0, 48));
        }
    });
}

void SubmitPopup::onSubmit() {
    if (m_submitTask.isPending()) return;

    auto name = m_nameInput->getString();
    if (name.size() < 3) {
        FLAlertLayer::create("Missing name", "Give your texture pack a name (at least 3 characters).", "OK")->show();
        return;
    }
    if (!m_file) {
        FLAlertLayer::create("Missing file", "Choose the <cy>.zip</c> file of your texture pack first.", "OK")->show();
        return;
    }

    this->setBusy(true);
    m_submitTask.spawn(submit(name, m_descInput->getString(), *m_file), [this](Result<bool> result) {
        Ref<SubmitPopup> self = this; // closing below would free us mid-callback
        this->setBusy(false);
        if (!result) {
            FLAlertLayer::create("Upload failed", result.unwrapErr(), "OK")->show();
            return;
        }

        bool published = result.unwrap();
        if (published) {
            Notification::create("Texture pack published!", NotificationIcon::Success)->show();
        } else {
            FLAlertLayer::create(
                "Submitted!",
                "Your texture pack was sent for review. It will show up in the workshop once <cg>Zalith9</c> approves it.",
                "OK"
            )->show();
        }

        auto onDone = std::move(m_onDone);
        this->onClose(nullptr);
        if (onDone) onDone(published);
    });
}
