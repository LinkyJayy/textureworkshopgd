#pragma once

#include "Api.hpp"
#include <Geode/ui/LazySprite.hpp>

/// One row in a pack list, styled like the level cells in the online level browser.
class PackCell : public cocos2d::CCNode {
public:
    enum class Mode {
        Browse, // download + like (+ delete for admins)
        Review, // download, approve, deny
    };

    static constexpr float HEIGHT = 64.f;

    /// Called after the pack was approved, denied or deleted, so the owner can reload
    using RefreshCallback = geode::Function<void()>;

    static PackCell* create(workshop::Pack pack, float width, Mode mode, bool isAdmin, bool alt, RefreshCallback onRefresh);

protected:
    workshop::Pack m_pack;
    Mode m_mode;
    RefreshCallback m_onRefresh;

    cocos2d::CCMenu* m_menu = nullptr;
    CCMenuItemSpriteExtra* m_downloadBtn = nullptr;
    CCMenuItemSpriteExtra* m_likeBtn = nullptr;
    cocos2d::CCLabelBMFont* m_downloadsLabel = nullptr;
    cocos2d::CCLabelBMFont* m_likesLabel = nullptr;

    geode::async::TaskHolder<geode::Result<asp::fs::Path>> m_downloadTask;
    geode::async::TaskHolder<geode::Result<workshop::LikeResult>> m_likeTask;
    geode::async::TaskHolder<geode::Result<>> m_adminTask;

    bool init(workshop::Pack pack, float width, Mode mode, bool isAdmin, bool alt, RefreshCallback onRefresh);

    void updateDownloadButton(bool busy = false);
    void updateLikeButton();

    void onDownload();
    void onLike();
    void onInfo();
    void onApprove();
    void onDeny();
    void onDelete();
    void runAdminAction(std::string doneMessage, arc::Future<geode::Result<>> future);
};
