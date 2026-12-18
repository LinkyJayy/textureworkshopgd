#pragma once

#include "Api.hpp"
#include <Geode/ui/LazySprite.hpp>

/// Downloads a pack, showing a notification or an error. `done` gets whether it worked.
void downloadPack(
    geode::async::TaskHolder<geode::Result<asp::fs::Path>>& task,
    workshop::Pack const& pack,
    geode::Function<void(bool ok)> done
);

/// The pack's icon (pack.png from its zip, or the workshop icon), fitted in a white frame.
cocos2d::CCNode* createPackIcon(workshop::Pack const& pack, float size);

/// One row in a pack list.
class PackCell : public cocos2d::CCNode {
public:
    enum class Mode {
        Browse, // download + info (like/delete live on the info page)
        Review, // test download, approve, deny
    };

    static constexpr float HEIGHT = 76.f;

    /// Called after the pack was approved, denied or deleted, so the owner can reload
    using RefreshCallback = geode::Function<void()>;

    static PackCell* create(workshop::Pack pack, float width, Mode mode, bool isAdmin, RefreshCallback onRefresh);

    /// Shows new counts after the info page liked/downloaded the pack
    void updatePack(workshop::Pack const& pack);

protected:
    workshop::Pack m_pack;
    Mode m_mode;
    bool m_isAdmin = false;
    RefreshCallback m_onRefresh;

    cocos2d::CCMenu* m_menu = nullptr;
    CCMenuItemSpriteExtra* m_downloadBtn = nullptr;
    cocos2d::CCSprite* m_installedMark = nullptr;
    cocos2d::CCLabelBMFont* m_downloadsLabel = nullptr;
    cocos2d::CCLabelBMFont* m_likesLabel = nullptr;

    geode::async::TaskHolder<geode::Result<asp::fs::Path>> m_downloadTask;
    geode::async::TaskHolder<geode::Result<>> m_adminTask;

    bool init(workshop::Pack pack, float width, Mode mode, bool isAdmin, RefreshCallback onRefresh);

    void updateDownloadButton(bool busy = false);

    void onDownload();
    void onInfo();
    void onApprove();
    void onDeny();
    void runAdminAction(std::string doneMessage, arc::Future<geode::Result<>> future);
};
