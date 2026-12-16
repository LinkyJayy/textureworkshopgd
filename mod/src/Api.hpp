#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <arc/future/Future.hpp>

namespace workshop {
    using geode::Result;

    enum class SortMode { Recent, Downloads, Likes, Name };

    struct Pack {
        int id = 0;
        std::string name;
        std::string description;
        std::string author;
        int authorAccountId = 0;
        std::string status;
        int downloads = 0;
        int likes = 0;
        int64_t fileSize = 0;
        bool hasIcon = false;
        int64_t createdAt = 0;
        int64_t publishedAt = 0;
        bool liked = false;
    };

    struct PackPage {
        std::vector<Pack> packs;
        int total = 0;
        int page = 0;
        int pageSize = 10;
        int64_t latestPublishedAt = 0;
    };

    struct Session {
        std::string token;
        int accountId = 0;
        std::string username;
        bool isAdmin = false;
    };

    struct LikeResult {
        bool liked = false;
        int likes = 0;
    };

    std::string serverUrl();
    std::string iconUrl(int packID);

    /// The session for the GD account that's logged in right now, if we have one
    std::optional<Session> cachedSession();
    void clearSession();

    /// Whether the GD account that's logged in is (most likely) an admin.
    /// The server always does the real check.
    bool probablyAdmin();

    /// Logs in through Argon if there's no cached session
    arc::Future<Result<Session>> login();

    arc::Future<Result<PackPage>> fetchPacks(SortMode sort, int page, std::string search);
    arc::Future<Result<int64_t>> fetchLatest();
    arc::Future<Result<LikeResult>> toggleLike(int packID);
    /// Returns true if the pack was published right away (admin upload)
    arc::Future<Result<bool>> submit(std::string name, std::string description, asp::fs::Path file);
    /// Downloads the pack into Texture Loader's packs folder
    arc::Future<Result<asp::fs::Path>> download(Pack pack);

    arc::Future<Result<std::vector<Pack>>> fetchPending();
    arc::Future<Result<>> approve(int packID);
    arc::Future<Result<>> deny(int packID);
    arc::Future<Result<>> remove(int packID);

    /// Texture Loader's packs folder
    std::optional<asp::fs::Path> packsDir();
    bool isInstalled(Pack const& pack);

    std::string formatCount(int value);
    std::string formatSize(int64_t bytes);
}
