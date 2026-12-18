#pragma once

#include "Api.hpp"
#include <Geode/ui/Popup.hpp>

/// Details of one pack: description, stats, like, download (and delete for admins).
class PackInfoPopup : public geode::Popup {
public:
    using ChangedCallback = geode::Function<void(workshop::Pack const&)>;
    using RemovedCallback = geode::Function<void()>;

    /// `browse` is false for packs still waiting for review: those can't be liked yet
    static PackInfoPopup* create(workshop::Pack pack, bool browse, bool isAdmin, ChangedCallback onChanged, RemovedCallback onRemoved);

protected:
    workshop::Pack m_pack;
    ChangedCallback m_onChanged;
    RemovedCallback m_onRemoved;

    CCMenuItemSpriteExtra* m_likeBtn = nullptr;
    CCMenuItemSpriteExtra* m_downloadBtn = nullptr;
    cocos2d::CCLabelBMFont* m_likesLabel = nullptr;
    cocos2d::CCLabelBMFont* m_downloadsLabel = nullptr;

    geode::async::TaskHolder<geode::Result<workshop::LikeResult>> m_likeTask;
    geode::async::TaskHolder<geode::Result<asp::fs::Path>> m_downloadTask;
    geode::async::TaskHolder<geode::Result<>> m_deleteTask;

    bool init(workshop::Pack pack, bool browse, bool isAdmin, ChangedCallback onChanged, RemovedCallback onRemoved);
    void updateStats();
    void notifyChanged();

    void onLike();
    void onDownload();
    void onDelete();
};
