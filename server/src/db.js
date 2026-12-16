const fs = require("node:fs");
const { DatabaseSync } = require("node:sqlite");
const config = require("./config");

fs.mkdirSync(config.PACKS_DIR, { recursive: true });
fs.mkdirSync(config.ICONS_DIR, { recursive: true });

const db = new DatabaseSync(config.DB_PATH);

db.exec(`
    PRAGMA journal_mode = WAL;
    PRAGMA foreign_keys = ON;

    CREATE TABLE IF NOT EXISTS packs (
        id                INTEGER PRIMARY KEY AUTOINCREMENT,
        name              TEXT    NOT NULL,
        description       TEXT    NOT NULL DEFAULT '',
        author_name       TEXT    NOT NULL,
        author_account_id INTEGER NOT NULL,
        status            TEXT    NOT NULL CHECK (status IN ('pending', 'approved', 'denied')),
        deny_reason       TEXT,
        file_size         INTEGER NOT NULL,
        has_icon          INTEGER NOT NULL DEFAULT 0,
        downloads         INTEGER NOT NULL DEFAULT 0,
        likes             INTEGER NOT NULL DEFAULT 0,
        created_at        INTEGER NOT NULL,
        published_at      INTEGER
    );

    CREATE INDEX IF NOT EXISTS packs_status_published ON packs (status, published_at DESC);

    CREATE TABLE IF NOT EXISTS likes (
        pack_id    INTEGER NOT NULL REFERENCES packs(id) ON DELETE CASCADE,
        account_id INTEGER NOT NULL,
        PRIMARY KEY (pack_id, account_id)
    );

    CREATE TABLE IF NOT EXISTS settings (
        key   TEXT PRIMARY KEY,
        value TEXT NOT NULL
    );
`);

module.exports = db;
