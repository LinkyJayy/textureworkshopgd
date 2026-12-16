#include "Api.hpp"

#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <asp/fs/fs.hpp>
#include <dankmeme.argon/argon.hpp>

using namespace geode::prelude;

namespace workshop {
    static constexpr std::string_view ADMIN_NAME = "Zalith9";

    // ---------------------------------------------------------------------
    // Helpers
    // ---------------------------------------------------------------------

    std::string serverUrl() {
        auto url = Mod::get()->getSettingValue<std::string>("server-url");
        while (!url.empty() && url.back() == '/') url.pop_back();
        if (!url.empty() && !url.starts_with("http://") && !url.starts_with("https://")) {
            url = "https://" + url;
        }
        return url;
    }

    std::string iconUrl(int packID) {
        return fmt::format("{}/api/packs/{}/icon", serverUrl(), packID);
    }

    static web::WebRequest makeRequest() {
        web::WebRequest req;
        req.userAgent(fmt::format("TextureWorkshop/{}", Mod::get()->getVersion().toVString()));
        req.header("Accept", "application/json");
        return req;
    }

    static std::string errorFrom(web::WebResponse const& res) {
        if (res.code() == 0 || res.error()) {
            auto msg = res.errorMessage();
            if (!msg.empty() && !res.badClient() && !res.badServer()) {
                return fmt::format("Couldn't reach the server ({})", msg);
            }
        }
        if (auto json = res.json()) {
            if (auto err = json.unwrap()["error"].asString()) {
                return err.unwrap();
            }
        }
        if (res.code() == 0) return "Couldn't reach the server. Check your connection and the server URL setting.";
        return fmt::format("Server error (code {})", res.code());
    }

    static Pack parsePack(matjson::Value const& v) {
        Pack p;
        p.id = static_cast<int>(v["id"].asInt().unwrapOr(0));
        p.name = v["name"].asString().unwrapOr("Unnamed");
        p.description = v["description"].asString().unwrapOr("");
        p.author = v["author"].asString().unwrapOr("Unknown");
        p.authorAccountId = static_cast<int>(v["authorAccountId"].asInt().unwrapOr(0));
        p.status = v["status"].asString().unwrapOr("approved");
        p.downloads = static_cast<int>(v["downloads"].asInt().unwrapOr(0));
        p.likes = static_cast<int>(v["likes"].asInt().unwrapOr(0));
        p.fileSize = static_cast<int64_t>(v["fileSize"].asInt().unwrapOr(0));
        p.hasIcon = v["hasIcon"].asBool().unwrapOr(false);
        p.createdAt = static_cast<int64_t>(v["createdAt"].asInt().unwrapOr(0));
        p.publishedAt = v["publishedAt"].isNumber() ? static_cast<int64_t>(v["publishedAt"].asInt().unwrapOr(0)) : 0;
        p.liked = v["liked"].asBool().unwrapOr(false);
        return p;
    }

    static std::vector<Pack> parsePacks(matjson::Value const& arr) {
        std::vector<Pack> out;
        if (!arr.isArray()) return out;
        for (auto const& v : arr) {
            out.push_back(parsePack(v));
        }
        return out;
    }

    std::string formatCount(int value) {
        if (value >= 1'000'000) return fmt::format("{:.1f}M", value / 1'000'000.0);
        if (value >= 10'000) return fmt::format("{}K", value / 1000);
        if (value >= 1'000) return fmt::format("{:.1f}K", value / 1000.0);
        return std::to_string(value);
    }

    std::string formatSize(int64_t bytes) {
        if (bytes >= 1024 * 1024) return fmt::format("{:.1f} MB", bytes / (1024.0 * 1024.0));
        if (bytes >= 1024) return fmt::format("{} KB", bytes / 1024);
        return fmt::format("{} B", bytes);
    }

    // ---------------------------------------------------------------------
    // Sessions (main thread only)
    // ---------------------------------------------------------------------

    static int currentAccountID() {
        return GJAccountManager::sharedState()->m_accountID;
    }

    std::optional<Session> cachedSession() {
        auto saved = Mod::get()->getSavedValue<matjson::Value>("session");
        if (!saved.isObject()) return std::nullopt;

        Session s;
        s.token = saved["token"].asString().unwrapOr("");
        s.accountId = static_cast<int>(saved["accountId"].asInt().unwrapOr(0));
        s.username = saved["username"].asString().unwrapOr("");
        s.isAdmin = saved["isAdmin"].asBool().unwrapOr(false);

        // A session only counts for the account it was made for
        if (s.token.empty() || s.accountId <= 0 || s.accountId != currentAccountID()) {
            return std::nullopt;
        }
        return s;
    }

    static void saveSession(Session const& s) {
        Mod::get()->setSavedValue<matjson::Value>("session", matjson::makeObject({
            { "token", s.token },
            { "accountId", s.accountId },
            { "username", s.username },
            { "isAdmin", s.isAdmin },
        }));
    }

    void clearSession() {
        Mod::get()->setSavedValue<matjson::Value>("session", matjson::Value());
    }

    bool probablyAdmin() {
        if (auto s = cachedSession()) return s->isAdmin;
        auto am = GJAccountManager::sharedState();
        return am->m_accountID > 0 && utils::string::equalsIgnoreCase(std::string(am->m_username), ADMIN_NAME);
    }

    // ---------------------------------------------------------------------
    // Login
    // ---------------------------------------------------------------------

    static arc::Future<Result<Session>> exchangeArgonToken(argon::AuthFuture authFuture, std::string url) {
        auto tokenRes = co_await std::move(authFuture);
        if (!tokenRes) {
            co_return Err(fmt::format("Account verification failed: {}", tokenRes.unwrapErr()));
        }

        auto req = makeRequest();
        req.bodyJSON(matjson::makeObject({ { "token", tokenRes.unwrap() } }));
        req.timeout(asp::Duration::fromSecs(20));
        auto res = co_await req.post(url + "/api/auth/login");

        if (!res.ok()) {
            if (res.code() == 401) {
                // The Argon token went bad, get a fresh one next time
                co_await async::waitForMainThread([] { argon::clearToken(); });
            }
            co_return Err(errorFrom(res));
        }

        auto json = res.json();
        if (!json) co_return Err("The server sent an invalid response.");

        Session s;
        s.token = json.unwrap()["session"].asString().unwrapOr("");
        s.accountId = static_cast<int>(json.unwrap()["accountId"].asInt().unwrapOr(0));
        s.username = json.unwrap()["username"].asString().unwrapOr("");
        s.isAdmin = json.unwrap()["isAdmin"].asBool().unwrapOr(false);
        if (s.token.empty()) co_return Err("The server sent an invalid response.");

        co_await async::waitForMainThread([s] { saveSession(s); });
        co_return Ok(s);
    }

    template <typename T>
    static arc::Future<T> ready(T value) {
        co_return value;
    }

    arc::Future<Result<Session>> login() {
        if (auto s = cachedSession()) {
            return ready<Result<Session>>(Ok(*s));
        }
        if (!argon::signedIn()) {
            return ready<Result<Session>>(Err("You need to be logged into a Geometry Dash account first (Settings > Account)."));
        }
        return exchangeArgonToken(argon::startAuth(), serverUrl());
    }

    // ---------------------------------------------------------------------
    // Public endpoints
    // ---------------------------------------------------------------------

    static arc::Future<Result<PackPage>> fetchPacksImpl(web::WebRequest req, std::string url) {
        auto res = co_await req.get(std::move(url));
        if (!res.ok()) co_return Err(errorFrom(res));

        auto json = res.json();
        if (!json) co_return Err("The server sent an invalid response.");

        PackPage page;
        page.packs = parsePacks(json.unwrap()["packs"]);
        page.total = static_cast<int>(json.unwrap()["total"].asInt().unwrapOr(0));
        page.page = static_cast<int>(json.unwrap()["page"].asInt().unwrapOr(0));
        page.pageSize = std::max<int>(1, static_cast<int>(json.unwrap()["pageSize"].asInt().unwrapOr(10)));
        page.latestPublishedAt = static_cast<int64_t>(json.unwrap()["latestPublishedAt"].asInt().unwrapOr(0));
        co_return Ok(std::move(page));
    }

    arc::Future<Result<PackPage>> fetchPacks(SortMode sort, int page, std::string search) {
        auto req = makeRequest();
        req.timeout(asp::Duration::fromSecs(15));

        switch (sort) {
            case SortMode::Recent: req.param("sort", "recent"); break;
            case SortMode::Downloads: req.param("sort", "downloads"); break;
            case SortMode::Likes: req.param("sort", "likes"); break;
            case SortMode::Name: req.param("sort", "name"); break;
        }
        req.param("page", page);
        if (!search.empty()) req.param("search", std::move(search));

        // Logged in users get their likes marked
        if (auto s = cachedSession()) {
            req.header("Authorization", "Bearer " + s->token);
        }

        return fetchPacksImpl(std::move(req), serverUrl() + "/api/packs");
    }

    static arc::Future<Result<int64_t>> fetchLatestImpl(web::WebRequest req, std::string url) {
        auto res = co_await req.get(std::move(url));
        if (!res.ok()) co_return Err(errorFrom(res));
        auto json = res.json();
        if (!json) co_return Err("The server sent an invalid response.");
        co_return Ok(static_cast<int64_t>(json.unwrap()["latestPublishedAt"].asInt().unwrapOr(0)));
    }

    arc::Future<Result<int64_t>> fetchLatest() {
        auto req = makeRequest();
        req.timeout(asp::Duration::fromSecs(10));
        return fetchLatestImpl(std::move(req), serverUrl() + "/api/packs/latest");
    }

    // ---------------------------------------------------------------------
    // Downloads
    // ---------------------------------------------------------------------

    std::optional<asp::fs::Path> packsDir() {
        auto tl = Loader::get()->getLoadedMod("geode.texture-loader");
        if (!tl) return std::nullopt;
        return tl->getConfigDir() / "packs";
    }

    static std::string packFileName(Pack const& pack) {
        std::string name;
        for (char c : pack.name) {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '-' || c == '_') name += c;
            else name += '_';
        }
        if (name.empty()) name = "pack";
        // The id keeps two packs with the same name apart
        return fmt::format("{} (workshop-{}).zip", name, pack.id);
    }

    bool isInstalled(Pack const& pack) {
        auto dir = packsDir();
        return dir && asp::fs::exists(*dir / packFileName(pack));
    }

    static arc::Future<Result<asp::fs::Path>> downloadImpl(web::WebRequest req, std::string url, asp::fs::Path dir, asp::fs::Path target) {
        auto res = co_await req.get(std::move(url));
        if (!res.ok()) co_return Err(errorFrom(res));

        if (auto r = file::createDirectoryAll(dir); !r) {
            co_return Err("Couldn't create the texture packs folder.");
        }
        if (auto r = file::writeBinarySafe(target, res.data()); !r) {
            co_return Err("Couldn't save the texture pack to disk.");
        }
        co_return Ok(std::move(target));
    }

    arc::Future<Result<asp::fs::Path>> download(Pack pack) {
        auto dir = packsDir();
        if (!dir) {
            return ready<Result<asp::fs::Path>>(Err("Texture Loader isn't loaded, so texture packs can't be installed."));
        }

        auto req = makeRequest();
        // Admins need their session to grab packs that are still waiting for review
        if (auto s = cachedSession()) {
            req.header("Authorization", "Bearer " + s->token);
        }
        auto url = fmt::format("{}/api/packs/{}/download", serverUrl(), pack.id);
        auto target = *dir / packFileName(pack);
        return downloadImpl(std::move(req), std::move(url), std::move(*dir), std::move(target));
    }

    // ---------------------------------------------------------------------
    // Logged in endpoints
    // ---------------------------------------------------------------------

    /// Logs in, then sends the request with the session attached.
    static arc::Future<Result<matjson::Value>> sendAuthed(
        arc::Future<Result<Session>> loginFuture, web::WebRequest req, std::string method, std::string url
    ) {
        auto session = co_await std::move(loginFuture);
        if (!session) co_return Err(session.unwrapErr());

        req.header("Authorization", "Bearer " + session.unwrap().token);
        auto res = co_await req.send(std::move(method), std::move(url));

        if (res.code() == 401) {
            co_await async::waitForMainThread([] { clearSession(); });
            co_return Err("Your login expired. Please try again.");
        }
        if (!res.ok()) co_return Err(errorFrom(res));

        auto json = res.json();
        co_return Ok(json ? std::move(json).unwrap() : matjson::Value());
    }

    static arc::Future<Result<matjson::Value>> authed(std::string method, std::string path, web::WebRequest req = makeRequest()) {
        return sendAuthed(login(), std::move(req), std::move(method), serverUrl() + path);
    }

    static arc::Future<Result<LikeResult>> toggleLikeImpl(arc::Future<Result<matjson::Value>> fut) {
        auto res = co_await std::move(fut);
        if (!res) co_return Err(res.unwrapErr());
        auto& json = res.unwrap();
        co_return Ok(LikeResult {
            json["liked"].asBool().unwrapOr(false),
            static_cast<int>(json["likes"].asInt().unwrapOr(0)),
        });
    }

    arc::Future<Result<LikeResult>> toggleLike(int packID) {
        return toggleLikeImpl(authed("POST", fmt::format("/api/packs/{}/like", packID)));
    }

    static arc::Future<Result<bool>> submitImpl(arc::Future<Result<Session>> loginFuture, std::string url, std::string name, std::string description, asp::fs::Path file) {
        auto session = co_await std::move(loginFuture);
        if (!session) co_return Err(session.unwrapErr());

        auto data = file::readBinary(file);
        if (!data) co_return Err("Couldn't read the selected file.");

        std::string filename = "pack.zip";
        if (auto fn = file.filename()) filename = std::string(fn->string());

        web::MultipartForm form;
        form.param("name", std::move(name));
        form.param("description", std::move(description));
        form.file("file", data.unwrap(), std::move(filename), "application/zip");

        auto req = makeRequest();
        req.header("Authorization", "Bearer " + session.unwrap().token);
        req.bodyMultipart(form);
        auto res = co_await req.post(std::move(url));

        if (res.code() == 401) {
            co_await async::waitForMainThread([] { clearSession(); });
            co_return Err("Your login expired. Please try again.");
        }
        if (!res.ok()) co_return Err(errorFrom(res));

        auto json = res.json();
        co_return Ok(json ? json.unwrap()["published"].asBool().unwrapOr(false) : false);
    }

    arc::Future<Result<bool>> submit(std::string name, std::string description, asp::fs::Path file) {
        return submitImpl(login(), serverUrl() + "/api/packs", std::move(name), std::move(description), std::move(file));
    }

    // ---------------------------------------------------------------------
    // Admin endpoints
    // ---------------------------------------------------------------------

    static arc::Future<Result<std::vector<Pack>>> fetchPendingImpl(arc::Future<Result<matjson::Value>> fut) {
        auto res = co_await std::move(fut);
        if (!res) co_return Err(res.unwrapErr());
        co_return Ok(parsePacks(res.unwrap()["packs"]));
    }

    arc::Future<Result<std::vector<Pack>>> fetchPending() {
        return fetchPendingImpl(authed("GET", "/api/admin/pending"));
    }

    static arc::Future<Result<>> discardValue(arc::Future<Result<matjson::Value>> fut) {
        auto res = co_await std::move(fut);
        if (!res) co_return Err(res.unwrapErr());
        co_return Ok();
    }

    arc::Future<Result<>> approve(int packID) {
        return discardValue(authed("POST", fmt::format("/api/admin/packs/{}/approve", packID)));
    }

    arc::Future<Result<>> deny(int packID) {
        return discardValue(authed("POST", fmt::format("/api/admin/packs/{}/deny", packID)));
    }

    arc::Future<Result<>> remove(int packID) {
        return discardValue(authed("DELETE", fmt::format("/api/admin/packs/{}", packID)));
    }
}
