#pragma once

#include "Api.hpp"
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/file.hpp>

/// Lets anyone submit a pack for review. Admin uploads are published right away.
class SubmitPopup : public geode::Popup {
public:
    /// Called with `true` when the pack went live immediately
    using DoneCallback = geode::Function<void(bool published)>;

    static SubmitPopup* create(DoneCallback onDone);

protected:
    DoneCallback m_onDone;
    std::optional<asp::fs::Path> m_file;
    bool m_isAdmin = false;

    geode::TextInput* m_nameInput = nullptr;
    geode::TextInput* m_descInput = nullptr;
    cocos2d::CCLabelBMFont* m_fileLabel = nullptr;
    CCMenuItemSpriteExtra* m_submitBtn = nullptr;

    geode::async::TaskHolder<geode::utils::file::PickResult> m_pickTask;
    geode::async::TaskHolder<geode::Result<bool>> m_submitTask;

    bool init(DoneCallback onDone);
    void setBusy(bool busy);

    void onPickFile();
    void onSubmit();
};
