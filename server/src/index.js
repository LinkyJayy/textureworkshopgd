const fs = require("node:fs");
const path = require("node:path");
const express = require("express");
const multer = require("multer");
const AdmZip = require("adm-zip");

const config = require("./config");
const db = require("./db");
const auth = require("./auth");

const TMP_DIR = path.join(config.DATA_DIR, "tmp");
fs.mkdirSync(TMP_DIR, { recursive: true });

const app = express();
app.set("trust proxy", true); // Railway sits behind a proxy
app.use(express.json({ limit: "64kb" }));

const upload = multer({
    dest: TMP_DIR,
    limits: { fileSize: config.MAX_UPLOAD_MB * 1024 * 1024, files: 1, fields: 10 },
});

const packFile = (id) => path.join(config.PACKS_DIR, `${id}.zip`);
const iconFile = (id) => path.join(config.ICONS_DIR, `${id}.png`);

function removeQuietly(file) {
    fs.rm(file, { force: true }, () => {});
}

function serializePack(row, likedSet) {
    return {
        id: row.id,
        name: row.name,
        description: row.description,
        author: row.author_name,
        authorAccountId: row.author_account_id,
        status: row.status,
        downloads: row.downloads,
        likes: row.likes,
        fileSize: row.file_size,
        hasIcon: !!row.has_icon,
        createdAt: row.created_at,
        publishedAt: row.published_at,
        liked: likedSet ? likedSet.has(row.id) : false,
    };
}

function likedSetFor(user, ids) {
    if (!user || ids.length === 0) return null;
    const rows = db
        .prepare(`SELECT pack_id FROM likes WHERE account_id = ? AND pack_id IN (${ids.map(() => "?").join(",")})`)
        .all(user.accountId, ...ids);
    return new Set(rows.map((r) => r.pack_id));
}

function cleanText(value, maxLen) {
    return String(value ?? "")
        .replace(/[\u0000-\u0008\u000B-\u001F\u007F]/g, "")
        .trim()
        .slice(0, maxLen);
}

/// Checks the upload is a real zip and pulls out pack.png (the pack's icon) if it has one.
function inspectZip(filePath) {
    let zip;
    try {
        zip = new AdmZip(filePath);
    } catch {
        return { error: "That file is not a valid .zip archive." };
    }
    const entries = zip.getEntries().filter((e) => !e.isDirectory);
    if (entries.length === 0) return { error: "The .zip archive is empty." };

    const hasTextures = entries.some((e) => /\.(png|plist|fnt|ogg|mp3|json)$/i.test(e.entryName));
    if (!hasTextures) return { error: "The .zip doesn't look like a texture pack (no .png/.plist files)." };

    const icon = entries
        .filter((e) => path.posix.basename(e.entryName).toLowerCase() === "pack.png")
        .sort((a, b) => a.entryName.split("/").length - b.entryName.split("/").length)[0];

    let iconData = null;
    if (icon && icon.header.size <= 2 * 1024 * 1024) {
        iconData = icon.getData();
    }
    return { iconData };
}

// ---------------------------------------------------------------------------
// Public routes
// ---------------------------------------------------------------------------

app.get("/", (_req, res) => res.type("text").send("Texture Pack Workshop server is running."));
app.get("/api/health", (_req, res) => res.json({ ok: true }));

const SORTS = {
    recent: "published_at DESC, id DESC",
    downloads: "downloads DESC, published_at DESC",
    likes: "likes DESC, published_at DESC",
    name: "name COLLATE NOCASE ASC, id ASC",
};

app.get("/api/packs", auth.optionalAuth, (req, res) => {
    const sort = SORTS[req.query.sort] ? req.query.sort : "recent";
    const page = Math.max(0, parseInt(req.query.page, 10) || 0);
    const search = cleanText(req.query.search, 64);

    let where = "status = 'approved'";
    const params = [];
    if (search) {
        const like = `%${search.replace(/[\\%_]/g, (c) => "\\" + c)}%`;
        where += " AND (name LIKE ? ESCAPE '\\' OR author_name LIKE ? ESCAPE '\\')";
        params.push(like, like);
    }

    const total = db.prepare(`SELECT COUNT(*) AS n FROM packs WHERE ${where}`).get(...params).n;
    const rows = db
        .prepare(`SELECT * FROM packs WHERE ${where} ORDER BY ${SORTS[sort]} LIMIT ? OFFSET ?`)
        .all(...params, config.PAGE_SIZE, page * config.PAGE_SIZE);

    const liked = likedSetFor(req.user, rows.map((r) => r.id));
    res.json({
        packs: rows.map((r) => serializePack(r, liked)),
        total,
        page,
        pageSize: config.PAGE_SIZE,
        sort,
        latestPublishedAt: latestPublishedAt(),
    });
});

function latestPublishedAt() {
    const row = db.prepare("SELECT MAX(published_at) AS t FROM packs WHERE status = 'approved'").get();
    return row.t || 0;
}

// Cheap endpoint the mod polls so it can light up the refresh button.
app.get("/api/packs/latest", (_req, res) => {
    const total = db.prepare("SELECT COUNT(*) AS n FROM packs WHERE status = 'approved'").get().n;
    res.json({ latestPublishedAt: latestPublishedAt(), total });
});

app.get("/api/packs/:id/icon", (req, res) => {
    const id = parseInt(req.params.id, 10);
    const row = db.prepare("SELECT has_icon FROM packs WHERE id = ?").get(id);
    if (!row || !row.has_icon) return res.status(404).end();
    res.set("Cache-Control", "public, max-age=86400");
    res.sendFile(iconFile(id));
});

// Simple dedupe so one person spamming the button doesn't inflate counts.
const recentDownloads = new Map();
setInterval(() => {
    const cutoff = Date.now() - 60 * 60 * 1000;
    for (const [key, time] of recentDownloads) if (time < cutoff) recentDownloads.delete(key);
}, 10 * 60 * 1000).unref();

app.get("/api/packs/:id/download", auth.optionalAuth, (req, res) => {
    const id = parseInt(req.params.id, 10);
    const row = db.prepare("SELECT * FROM packs WHERE id = ?").get(id);
    if (!row || row.status === "denied") return res.status(404).json({ error: "Texture pack not found." });
    // Pending packs can only be downloaded by admins (so they can test them before approving)
    if (row.status === "pending" && !req.user?.isAdmin) return res.status(404).json({ error: "Texture pack not found." });

    if (row.status === "approved") {
        const key = `${req.ip}:${id}`;
        if (!recentDownloads.has(key)) {
            recentDownloads.set(key, Date.now());
            db.prepare("UPDATE packs SET downloads = downloads + 1 WHERE id = ?").run(id);
        }
    }

    const safeName = row.name.replace(/[^A-Za-z0-9 _.-]/g, "_").trim() || `pack-${id}`;
    res.download(packFile(id), `${safeName}.zip`);
});

// ---------------------------------------------------------------------------
// Account routes
// ---------------------------------------------------------------------------

app.post("/api/auth/login", async (req, res) => {
    const token = req.body?.token;
    if (typeof token !== "string" || !token) return res.status(400).json({ error: "Missing token." });

    let account;
    try {
        account = await auth.validateArgonToken(token);
    } catch (err) {
        console.error("Argon validation failed:", err.message);
        return res.status(502).json({ error: "Couldn't reach the account verification server. Try again later." });
    }
    if (!account) return res.status(401).json({ error: "Your account couldn't be verified." });

    const user = { accountId: account.account_id, userId: account.user_id, username: account.username };
    res.json({
        session: auth.createSession(account),
        accountId: user.accountId,
        username: user.username,
        isAdmin: auth.isAdmin(user),
    });
});

app.get("/api/me", auth.requireAuth, (req, res) => {
    res.json({ accountId: req.user.accountId, username: req.user.username, isAdmin: req.user.isAdmin });
});

app.post("/api/packs/:id/like", auth.requireAuth, (req, res) => {
    const id = parseInt(req.params.id, 10);
    const row = db.prepare("SELECT id FROM packs WHERE id = ? AND status = 'approved'").get(id);
    if (!row) return res.status(404).json({ error: "Texture pack not found." });

    const existing = db.prepare("SELECT 1 FROM likes WHERE pack_id = ? AND account_id = ?").get(id, req.user.accountId);
    if (existing) {
        db.prepare("DELETE FROM likes WHERE pack_id = ? AND account_id = ?").run(id, req.user.accountId);
    } else {
        db.prepare("INSERT INTO likes (pack_id, account_id) VALUES (?, ?)").run(id, req.user.accountId);
    }
    db.prepare("UPDATE packs SET likes = (SELECT COUNT(*) FROM likes WHERE pack_id = ?) WHERE id = ?").run(id, id);
    const likes = db.prepare("SELECT likes FROM packs WHERE id = ?").get(id).likes;
    res.json({ liked: !existing, likes });
});

// Submissions. Admins' uploads are published right away, everyone else's wait for review.
app.post("/api/packs", auth.requireAuth, (req, res) => {
    upload.single("file")(req, res, (err) => {
        if (err) {
            const msg = err.code === "LIMIT_FILE_SIZE"
                ? `The file is too big (max ${config.MAX_UPLOAD_MB} MB).`
                : "Upload failed.";
            return res.status(400).json({ error: msg });
        }
        handleSubmission(req, res);
    });
});

function handleSubmission(req, res) {
    const tmp = req.file?.path;
    const fail = (status, error) => {
        if (tmp) removeQuietly(tmp);
        res.status(status).json({ error });
    };

    if (!req.file) return fail(400, "Choose a .zip file to upload.");
    const name = cleanText(req.body.name, 48);
    const description = cleanText(req.body.description, 500);
    if (name.length < 3) return fail(400, "The name needs at least 3 characters.");

    if (!req.user.isAdmin) {
        const pending = db
            .prepare("SELECT COUNT(*) AS n FROM packs WHERE author_account_id = ? AND status = 'pending'")
            .get(req.user.accountId).n;
        if (pending >= config.MAX_PENDING_PER_USER) {
            return fail(429, `You already have ${pending} submissions waiting for review.`);
        }
    }

    const inspected = inspectZip(tmp);
    if (inspected.error) return fail(400, inspected.error);

    const now = Date.now();
    const status = req.user.isAdmin ? "approved" : "pending";
    const result = db
        .prepare(`INSERT INTO packs (name, description, author_name, author_account_id, status, file_size, has_icon, created_at, published_at)
                  VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)`)
        .run(name, description, req.user.username, req.user.accountId, status, req.file.size,
            inspected.iconData ? 1 : 0, now, status === "approved" ? now : null);
    const id = Number(result.lastInsertRowid);

    try {
        fs.renameSync(tmp, packFile(id));
        if (inspected.iconData) fs.writeFileSync(iconFile(id), inspected.iconData);
    } catch (e) {
        console.error("Failed to store pack:", e);
        db.prepare("DELETE FROM packs WHERE id = ?").run(id);
        return fail(500, "The server couldn't save your file.");
    }

    console.log(`Pack #${id} "${name}" uploaded by ${req.user.username} (${status})`);
    const row = db.prepare("SELECT * FROM packs WHERE id = ?").get(id);
    res.status(201).json({ pack: serializePack(row), published: status === "approved" });
}

// ---------------------------------------------------------------------------
// Admin routes
// ---------------------------------------------------------------------------

app.get("/api/admin/pending", auth.requireAdmin, (_req, res) => {
    const rows = db.prepare("SELECT * FROM packs WHERE status = 'pending' ORDER BY created_at ASC").all();
    res.json({ packs: rows.map((r) => serializePack(r)) });
});

app.post("/api/admin/packs/:id/approve", auth.requireAdmin, (req, res) => {
    const id = parseInt(req.params.id, 10);
    const result = db
        .prepare("UPDATE packs SET status = 'approved', published_at = ?, deny_reason = NULL WHERE id = ? AND status = 'pending'")
        .run(Date.now(), id);
    if (result.changes === 0) return res.status(404).json({ error: "No pending pack with that id." });
    console.log(`Pack #${id} approved by ${req.user.username}`);
    res.json({ ok: true });
});

app.post("/api/admin/packs/:id/deny", auth.requireAdmin, (req, res) => {
    const id = parseInt(req.params.id, 10);
    const reason = cleanText(req.body?.reason, 200) || null;
    const result = db
        .prepare("UPDATE packs SET status = 'denied', deny_reason = ? WHERE id = ? AND status = 'pending'")
        .run(reason, id);
    if (result.changes === 0) return res.status(404).json({ error: "No pending pack with that id." });
    // The record is kept, the files aren't needed anymore
    removeQuietly(packFile(id));
    removeQuietly(iconFile(id));
    console.log(`Pack #${id} denied by ${req.user.username}`);
    res.json({ ok: true });
});

app.delete("/api/admin/packs/:id", auth.requireAdmin, (req, res) => {
    const id = parseInt(req.params.id, 10);
    const result = db.prepare("DELETE FROM packs WHERE id = ?").run(id);
    if (result.changes === 0) return res.status(404).json({ error: "Texture pack not found." });
    removeQuietly(packFile(id));
    removeQuietly(iconFile(id));
    console.log(`Pack #${id} deleted by ${req.user.username}`);
    res.json({ ok: true });
});

app.use((err, _req, res, _next) => {
    console.error(err);
    res.status(500).json({ error: "Internal server error." });
});

app.listen(config.PORT, () => {
    console.log(`Texture Workshop server listening on port ${config.PORT}`);
    console.log(`Data directory: ${config.DATA_DIR}`);
    console.log(`Admins: ${config.ADMIN_USERNAMES.join(", ")}`);
});
