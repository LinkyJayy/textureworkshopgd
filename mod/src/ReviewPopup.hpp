#pragma once

#include "Api.hpp"
#include <Geode/ui/LoadingSpinner.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>

/// Admin-only list of submissions waiting for approval.
class ReviewPopup : public geode::Popup {
public:
    /// Called when the popup closes after something was approved
    using ChangedCallback = geode::Function<void()>;

    static ReviewPopup* create(ChangedCallback onChanged);

protected:
    ChangedCallback m_onChanged;
    bool m_changed = false;

    geode::ScrollLayer* m_list = nullptr;
    geode::LoadingSpinner* m_spinner = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;

    geode::async::TaskHolder<geode::Result<std::vector<workshop::Pack>>> m_task;

    bool init(ChangedCallback onChanged);
    void reload();
    void onClose(cocos2d::CCObject* sender) override;
};
