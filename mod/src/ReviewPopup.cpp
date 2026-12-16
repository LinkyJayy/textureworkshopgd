#include "ReviewPopup.hpp"
#include "PackCell.hpp"

#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/SimpleAxisLayout.hpp>

using namespace geode::prelude;
using namespace workshop;

static constexpr float LIST_WIDTH = 380.f;
static constexpr float LIST_HEIGHT = 200.f;

ReviewPopup* ReviewPopup::create(ChangedCallback onChanged) {
    auto ret = new ReviewPopup();
    if (ret->init(std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ReviewPopup::init(ChangedCallback onChanged) {
    if (!Popup::init(420.f, 270.f)) return false;

    m_onChanged = std::move(onChanged);
    this->setID("ReviewPopup"_spr);
    this->setTitle("Pending Submissions");

    auto size = m_mainLayer->getContentSize();
    CCPoint listPos { size.width / 2 - LIST_WIDTH / 2, 18.f };

    auto listBG = NineSlice::create("square02b_001.png", { 0, 0, 80, 80 });
    listBG->setColor({ 0, 0, 0 });
    listBG->setOpacity(90);
    listBG->setAnchorPoint({ 0.f, 0.f });
    listBG->setContentSize({ LIST_WIDTH, LIST_HEIGHT });
    listBG->setPosition(listPos);
    listBG->setID("list-background");
    m_mainLayer->addChild(listBG);

    m_list = ScrollLayer::create({ LIST_WIDTH, LIST_HEIGHT });
    m_list->ignoreAnchorPointForPosition(false);
    m_list->setAnchorPoint({ 0.f, 0.f });
    m_list->setPosition(listPos);
    m_list->m_contentLayer->setLayout(
        SimpleColumnLayout::create()
            ->setMainAxisDirection(AxisDirection::TopToBottom)
            ->setMainAxisAlignment(MainAxisAlignment::Start)
            ->setMainAxisScaling(AxisScaling::Grow)
            ->setGap(0.f)
    );
    m_list->setID("pending-list");
    m_mainLayer->addChild(m_list);

    m_spinner = LoadingSpinner::create(36.f);
    m_spinner->setPosition(listPos + CCPoint { LIST_WIDTH / 2, LIST_HEIGHT / 2 });
    m_mainLayer->addChild(m_spinner, 5);

    m_statusLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_statusLabel->setPosition(listPos + CCPoint { LIST_WIDTH / 2, LIST_HEIGHT / 2 });
    m_mainLayer->addChild(m_statusLabel, 5);

    auto refreshSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
    refreshSpr->setScale(.6f);
    auto refreshBtn = CCMenuItemExt::createSpriteExtra(refreshSpr, [this](auto) { this->reload(); });
    refreshBtn->setPosition({ size.width - 22.f, size.height - 22.f });
    refreshBtn->setID("refresh-button");
    m_buttonMenu->addChild(refreshBtn);

    this->reload();
    return true;
}

void ReviewPopup::reload() {
    m_list->m_contentLayer->removeAllChildren();
    m_list->m_contentLayer->setContentHeight(LIST_HEIGHT);
    m_list->m_contentLayer->updateLayout();
    m_spinner->setVisible(true);
    m_statusLabel->setVisible(false);

    m_task.spawn(fetchPending(), [this](Result<std::vector<Pack>> result) {
        m_spinner->setVisible(false);
        if (!result) {
            m_statusLabel->setString(result.unwrapErr().c_str());
            m_statusLabel->limitLabelWidth(LIST_WIDTH - 30.f, .5f, .2f);
            m_statusLabel->setVisible(true);
            return;
        }

        auto& packs = result.unwrap();
        auto weak = WeakRef(this);
        bool alt = false;
        for (auto const& pack : packs) {
            auto cell = PackCell::create(pack, LIST_WIDTH, PackCell::Mode::Review, true, alt, [weak] {
                if (auto self = weak.lock()) {
                    self->m_changed = true;
                    self->reload();
                }
            });
            m_list->m_contentLayer->addChild(cell);
            alt = !alt;
        }
        m_list->m_contentLayer->setContentHeight(LIST_HEIGHT);
        m_list->m_contentLayer->updateLayout();
        m_list->scrollToTop();

        if (packs.empty()) {
            m_statusLabel->setString("Nothing to review!");
            m_statusLabel->limitLabelWidth(LIST_WIDTH - 30.f, .5f, .2f);
            m_statusLabel->setVisible(true);
        }
    });
}

void ReviewPopup::onClose(CCObject* sender) {
    auto onChanged = std::move(m_onChanged);
    bool changed = m_changed;
    Popup::onClose(sender);
    if (changed && onChanged) onChanged();
}
