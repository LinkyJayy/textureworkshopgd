const path = require("node:path");

const DATA_DIR = path.resolve(process.env.DATA_DIR || path.join(__dirname, "..", "data"));

module.exports = {
    PORT: Number(process.env.PORT) || 3000,
    DATA_DIR,
    PACKS_DIR: path.join(DATA_DIR, "packs"),
    ICONS_DIR: path.join(DATA_DIR, "icons"),
    DB_PATH: path.join(DATA_DIR, "workshop.db"),

    // Argon validates that a token really belongs to a Geometry Dash account
    ARGON_URL: (process.env.ARGON_URL || "https://argon.globed.dev").replace(/\/+$/, ""),
    ARGON_API_KEY: process.env.ARGON_API_KEY || "",

    // GD usernames (case-insensitive) that can approve/deny/upload/delete
    ADMIN_USERNAMES: (process.env.ADMIN_USERNAMES || "Zalith9")
        .split(",")
        .map((s) => s.trim().toLowerCase())
        .filter(Boolean),

    SESSION_SECRET: process.env.SESSION_SECRET || "",
    SESSION_DAYS: Number(process.env.SESSION_DAYS) || 30,

    MAX_UPLOAD_MB: Number(process.env.MAX_UPLOAD_MB) || 100,
    MAX_PENDING_PER_USER: Number(process.env.MAX_PENDING_PER_USER) || 5,
    PAGE_SIZE: 10,
};
