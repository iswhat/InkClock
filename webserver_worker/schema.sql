-- ============================================================================
-- InkClock Cloudflare D1 Schema（方案 A：完整后端）
-- 由 webserver/src/Utils/Database.php 的 17 张表完整移植。
-- 所有列名、类型、默认值严格对齐 PHP 版本，保证前端零改动。
-- ============================================================================

PRAGMA foreign_keys = ON;

-- ---------------------------------------------------------------- users
CREATE TABLE IF NOT EXISTS users (
    id                    INTEGER PRIMARY KEY AUTOINCREMENT,
    username              TEXT    NOT NULL UNIQUE,
    email                 TEXT,
    password_hash         TEXT    NOT NULL,
    api_key               TEXT,
    api_key_expires_at    TEXT,
    status                INTEGER NOT NULL DEFAULT 1,
    is_admin              INTEGER NOT NULL DEFAULT 0,
    two_factor_enabled    INTEGER NOT NULL DEFAULT 0,
    two_factor_secret     TEXT,
    must_change_password  INTEGER NOT NULL DEFAULT 0,
    last_login            TEXT,
    created_at            TEXT    NOT NULL DEFAULT (datetime('now')),
    updated_at            TEXT    NOT NULL DEFAULT (datetime('now'))
);
CREATE INDEX IF NOT EXISTS idx_users_username ON users(username);
CREATE INDEX IF NOT EXISTS idx_users_api_key  ON users(api_key);

-- ---------------------------------------------------------------- devices
CREATE TABLE IF NOT EXISTS devices (
    id                INTEGER PRIMARY KEY AUTOINCREMENT,
    device_id         TEXT    NOT NULL UNIQUE,
    name              TEXT    NOT NULL DEFAULT '',
    mac_address       TEXT,
    ip_address        TEXT,
    hardware_model    TEXT,
    firmware_version  TEXT,
    status            INTEGER NOT NULL DEFAULT 1,
    last_seen         TEXT,
    battery_level     INTEGER,
    signal_strength   INTEGER,
    created_at        TEXT    NOT NULL DEFAULT (datetime('now')),
    user_id           INTEGER,
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE SET NULL
);
CREATE INDEX IF NOT EXISTS idx_devices_device_id ON devices(device_id);
CREATE INDEX IF NOT EXISTS idx_devices_user      ON devices(user_id);

-- ---------------------------------------------------------------- user_devices
CREATE TABLE IF NOT EXISTS user_devices (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id     INTEGER NOT NULL,
    device_id   TEXT    NOT NULL,
    nickname    TEXT,
    bound_at    TEXT    NOT NULL DEFAULT (datetime('now')),
    UNIQUE(user_id, device_id)
);
CREATE INDEX IF NOT EXISTS idx_user_devices_user   ON user_devices(user_id);
CREATE INDEX IF NOT EXISTS idx_user_devices_device ON user_devices(device_id);

-- ---------------------------------------------------------------- user_settings
CREATE TABLE IF NOT EXISTS user_settings (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id    INTEGER NOT NULL,
    key_name   TEXT    NOT NULL,
    value      TEXT,
    updated_at TEXT    NOT NULL DEFAULT (datetime('now')),
    UNIQUE(user_id, key_name)
);
CREATE INDEX IF NOT EXISTS idx_user_settings_user ON user_settings(user_id);

-- ---------------------------------------------------------------- messages
CREATE TABLE IF NOT EXISTS messages (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    device_id       TEXT    NOT NULL,
    title           TEXT    NOT NULL DEFAULT '',
    content         TEXT    NOT NULL DEFAULT '',
    sender          TEXT,
    priority        INTEGER NOT NULL DEFAULT 2,
    category        INTEGER NOT NULL DEFAULT 3,
    status          TEXT    NOT NULL DEFAULT 'pending',
    is_read         INTEGER NOT NULL DEFAULT 0,
    scheduled_time  TEXT,
    created_at      TEXT    NOT NULL DEFAULT (datetime('now'))
);
CREATE INDEX IF NOT EXISTS idx_messages_device ON messages(device_id);
CREATE INDEX IF NOT EXISTS idx_messages_unread ON messages(device_id, is_read);
CREATE INDEX IF NOT EXISTS idx_messages_status ON messages(status);

-- ---------------------------------------------------------------- firmware_versions
CREATE TABLE IF NOT EXISTS firmware_versions (
    id             INTEGER PRIMARY KEY AUTOINCREMENT,
    version        TEXT    NOT NULL,
    device_model   TEXT,
    file_path      TEXT,
    file_size      INTEGER,
    file_hash      TEXT,
    release_notes  TEXT,
    is_active      INTEGER NOT NULL DEFAULT 0,
    download_count INTEGER NOT NULL DEFAULT 0,
    created_at     TEXT    NOT NULL DEFAULT (datetime('now'))
);
CREATE INDEX IF NOT EXISTS idx_firmware_model  ON firmware_versions(device_model);
CREATE INDEX IF NOT EXISTS idx_firmware_active ON firmware_versions(is_active);

-- ---------------------------------------------------------------- device_groups
CREATE TABLE IF NOT EXISTS device_groups (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    name        TEXT    NOT NULL UNIQUE,
    description TEXT,
    parent_id   INTEGER,
    created_at  TEXT    NOT NULL DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS device_group_devices (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    group_id   INTEGER NOT NULL,
    device_id  TEXT    NOT NULL,
    created_at TEXT    NOT NULL DEFAULT (datetime('now')),
    UNIQUE(group_id, device_id)
);
CREATE INDEX IF NOT EXISTS idx_dgd_group  ON device_group_devices(group_id);
CREATE INDEX IF NOT EXISTS idx_dgd_device ON device_group_devices(device_id);

-- ---------------------------------------------------------------- device_tags
CREATE TABLE IF NOT EXISTS device_tags (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    name        TEXT    NOT NULL UNIQUE,
    color       TEXT,
    description TEXT,
    created_at  TEXT    NOT NULL DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS device_tag_relations (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    tag_id     INTEGER NOT NULL,
    device_id  TEXT    NOT NULL,
    created_at TEXT    NOT NULL DEFAULT (datetime('now')),
    UNIQUE(tag_id, device_id)
);
CREATE INDEX IF NOT EXISTS idx_dtr_tag    ON device_tag_relations(tag_id);
CREATE INDEX IF NOT EXISTS idx_dtr_device ON device_tag_relations(device_id);

-- ---------------------------------------------------------------- message_templates
CREATE TABLE IF NOT EXISTS message_templates (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    name        TEXT    NOT NULL,
    title       TEXT    NOT NULL DEFAULT '',
    content     TEXT    NOT NULL DEFAULT '',
    category    INTEGER NOT NULL DEFAULT 3,
    priority    INTEGER NOT NULL DEFAULT 2,
    created_at  TEXT    NOT NULL DEFAULT (datetime('now'))
);

-- ---------------------------------------------------------------- firmware_push
CREATE TABLE IF NOT EXISTS firmware_push_tasks (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    firmware_id   INTEGER NOT NULL,
    device_model  TEXT,
    status        TEXT    NOT NULL DEFAULT 'pending',
    total_devices INTEGER NOT NULL DEFAULT 0,
    success_count INTEGER NOT NULL DEFAULT 0,
    fail_count    INTEGER NOT NULL DEFAULT 0,
    created_at    TEXT    NOT NULL DEFAULT (datetime('now')),
    updated_at    TEXT    NOT NULL DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS firmware_push_logs (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    task_id     INTEGER NOT NULL,
    device_id   TEXT    NOT NULL,
    status      TEXT    NOT NULL DEFAULT 'pending',
    message     TEXT,
    created_at  TEXT    NOT NULL DEFAULT (datetime('now'))
);
CREATE INDEX IF NOT EXISTS idx_fpl_task ON firmware_push_logs(task_id);

-- ---------------------------------------------------------------- notifications
CREATE TABLE IF NOT EXISTS notifications (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id    INTEGER,
    title      TEXT    NOT NULL DEFAULT '',
    content    TEXT    NOT NULL DEFAULT '',
    type       TEXT    NOT NULL DEFAULT 'system',
    is_read    INTEGER NOT NULL DEFAULT 0,
    created_at TEXT    NOT NULL DEFAULT (datetime('now'))
);
CREATE INDEX IF NOT EXISTS idx_notif_user ON notifications(user_id, is_read);

-- ---------------------------------------------------------------- system_logs
-- ---------------------------------------------------------------------------
-- 密码重置令牌
--
-- 原先 reset-password 直接把用户 ID 当令牌（token="1" 就能重置 admin），
-- 且接口无需认证。改为一次性随机令牌：只在 forgotPassword 时签发，
-- 存哈希不存明文，带过期时间，用后立即失效。
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS password_reset_tokens (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id     INTEGER NOT NULL,
  token_hash  TEXT NOT NULL,
  expires_at  TEXT NOT NULL,
  used_at     TEXT,
  created_at  TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_reset_tokens_hash ON password_reset_tokens(token_hash);

CREATE TABLE IF NOT EXISTS system_logs (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    level      TEXT    NOT NULL DEFAULT 'info',
    message    TEXT    NOT NULL DEFAULT '',
    context    TEXT,
    user_id    INTEGER,
    created_at TEXT    NOT NULL DEFAULT (datetime('now'))
);
CREATE INDEX IF NOT EXISTS idx_syslog_level ON system_logs(level);
CREATE INDEX IF NOT EXISTS idx_syslog_time  ON system_logs(created_at);

-- ---------------------------------------------------------------- plugins
CREATE TABLE IF NOT EXISTS plugins (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    name        TEXT    NOT NULL UNIQUE,
    version     TEXT    NOT NULL DEFAULT '1.0.0',
    description TEXT,
    author      TEXT,
    type        TEXT    NOT NULL DEFAULT 'native',
    entry       TEXT,
    config      TEXT,
    status      TEXT    NOT NULL DEFAULT 'pending',
    is_builtin  INTEGER NOT NULL DEFAULT 0,
    install_path TEXT,
    created_at  TEXT    NOT NULL DEFAULT (datetime('now')),
    updated_at  TEXT    NOT NULL DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS device_plugins (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    device_id   TEXT    NOT NULL,
    plugin_id   INTEGER NOT NULL,
    enabled     INTEGER NOT NULL DEFAULT 1,
    config      TEXT,
    created_at  TEXT    NOT NULL DEFAULT (datetime('now')),
    UNIQUE(device_id, plugin_id)
);
CREATE INDEX IF NOT EXISTS idx_dp_device ON device_plugins(device_id);
