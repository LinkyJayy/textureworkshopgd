const crypto = require("node:crypto");
const config = require("./config");
const db = require("./db");

function loadSecret() {
    if (config.SESSION_SECRET) return config.SESSION_SECRET;
    // No secret configured: generate one and keep it in the database so
    // sessions survive restarts (the database lives on the Railway volume).
    const row = db.prepare("SELECT value FROM settings WHERE key = 'session_secret'").get();
    if (row) return row.value;
    const secret = crypto.randomBytes(48).toString("hex");
    db.prepare("INSERT INTO settings (key, value) VALUES ('session_secret', ?)").run(secret);
    return secret;
}

const SECRET = loadSecret();

function sign(data) {
    return crypto.createHmac("sha256", SECRET).update(data).digest("base64url");
}

function createSession(account) {
    const payload = Buffer.from(JSON.stringify({
        aid: account.account_id,
        uid: account.user_id,
        name: account.username,
        exp: Date.now() + config.SESSION_DAYS * 24 * 60 * 60 * 1000,
    })).toString("base64url");
    return `${payload}.${sign(payload)}`;
}

function readSession(token) {
    if (typeof token !== "string") return null;
    const [payload, sig] = token.split(".");
    if (!payload || !sig) return null;

    const expected = Buffer.from(sign(payload));
    const given = Buffer.from(sig);
    if (expected.length !== given.length || !crypto.timingSafeEqual(expected, given)) return null;

    try {
        const data = JSON.parse(Buffer.from(payload, "base64url").toString("utf8"));
        if (typeof data.exp !== "number" || data.exp < Date.now()) return null;
        return { accountId: data.aid, userId: data.uid, username: data.name };
    } catch {
        return null;
    }
}

function isAdmin(user) {
    return !!user && config.ADMIN_USERNAMES.includes(String(user.username).toLowerCase());
}

/// Asks Argon whether the token is real, and who it belongs to.
async function validateArgonToken(token) {
    const headers = { "Content-Type": "application/json" };
    if (config.ARGON_API_KEY) headers["Authorization"] = `Bearer ${config.ARGON_API_KEY}`;

    const res = await fetch(`${config.ARGON_URL}/v2/token/validate`, {
        method: "POST",
        headers,
        body: JSON.stringify({ token }),
        signal: AbortSignal.timeout(10_000),
    });
    if (res.status !== 200) {
        throw new Error(`Argon returned ${res.status}: ${(await res.text()).slice(0, 200)}`);
    }
    const data = await res.json();
    if (!data.valid || !data.account_data) return null;
    return data.account_data; // { account_id, user_id, username }
}

/// Express middleware: attaches req.user when a valid session header is present.
function optionalAuth(req, _res, next) {
    const header = req.get("Authorization") || "";
    const token = header.startsWith("Bearer ") ? header.slice(7) : null;
    req.user = token ? readSession(token) : null;
    if (req.user) req.user.isAdmin = isAdmin(req.user);
    next();
}

function requireAuth(req, res, next) {
    optionalAuth(req, res, () => {
        if (!req.user) return res.status(401).json({ error: "You need to log in first." });
        next();
    });
}

function requireAdmin(req, res, next) {
    requireAuth(req, res, () => {
        if (!req.user.isAdmin) return res.status(403).json({ error: "Only admins can do this." });
        next();
    });
}

module.exports = { createSession, readSession, isAdmin, validateArgonToken, optionalAuth, requireAuth, requireAdmin };
