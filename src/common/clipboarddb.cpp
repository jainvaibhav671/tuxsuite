#include "clipboarddb.hpp"
#include <sqlite3.h>
#include <stdexcept>

struct ClipboardDB::Impl {
    sqlite3* db = nullptr;
};

static void check(int rc, const char* msg) {
    if (rc != SQLITE_OK) throw std::runtime_error(msg);
}

ClipboardDB::ClipboardDB(const std::string& path) : p(new Impl) {
    check(sqlite3_open(path.c_str(), &p->db), "Failed to open database");
}

ClipboardDB::~ClipboardDB() {
    if (p->db) sqlite3_close(p->db);
    delete p;
}

void ClipboardDB::init() {
    const char* sql = R"(
        CREATE TABLE IF NOT EXISTS clipboard (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            text TEXT NOT NULL,
            timestamp INTEGER NOT NULL DEFAULT (strftime('%s', 'now')),
            copy_count INTEGER NOT NULL DEFAULT 0
        );
        CREATE INDEX IF NOT EXISTS idx_timestamp ON clipboard(timestamp DESC);
    )";
    char* err = nullptr;
    int rc = sqlite3_exec(p->db, sql, nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::string msg = err ? err : "Failed to init database";
        sqlite3_free(err);
        throw std::runtime_error(msg);
    }
}

void ClipboardDB::insert(const std::string& text) {
    if (text.empty() || text.size() > 10000) return;

    sqlite3_stmt* stmt;
    sqlite3_prepare_v2(p->db, "SELECT id, text FROM clipboard ORDER BY timestamp DESC LIMIT 1", -1, &stmt, nullptr);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* existing = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        if (existing && text == existing) {
            sqlite3_finalize(stmt);
            return;
        }
    }
    sqlite3_finalize(stmt);

    sqlite3_prepare_v2(p->db, "INSERT INTO clipboard (text) VALUES (?)", -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, text.c_str(), text.size(), SQLITE_STATIC);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    sqlite3_exec(p->db, "DELETE FROM clipboard WHERE id NOT IN (SELECT id FROM clipboard ORDER BY timestamp DESC LIMIT 1000)", nullptr, nullptr, nullptr);
}

std::vector<ClipboardEntry> ClipboardDB::recent(int limit) {
    std::vector<ClipboardEntry> results;
    sqlite3_stmt* stmt;
    std::string sql = "SELECT id, text, timestamp, copy_count FROM clipboard ORDER BY timestamp DESC LIMIT ?";
    sqlite3_prepare_v2(p->db, sql.c_str(), -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, limit);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ClipboardEntry e;
        e.id = sqlite3_column_int(stmt, 0);
        e.text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        e.timestamp = sqlite3_column_int64(stmt, 2);
        e.copy_count = sqlite3_column_int(stmt, 3);
        results.push_back(e);
    }
    sqlite3_finalize(stmt);
    return results;
}

std::optional<ClipboardEntry> ClipboardDB::get(int id) {
    sqlite3_stmt* stmt;
    sqlite3_prepare_v2(p->db, "SELECT id, text, timestamp, copy_count FROM clipboard WHERE id = ?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, id);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        ClipboardEntry e;
        e.id = sqlite3_column_int(stmt, 0);
        e.text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        e.timestamp = sqlite3_column_int64(stmt, 2);
        e.copy_count = sqlite3_column_int(stmt, 3);
        sqlite3_finalize(stmt);
        return e;
    }
    sqlite3_finalize(stmt);
    return std::nullopt;
}

void ClipboardDB::increment_copy_count(int id) {
    sqlite3_stmt* stmt;
    sqlite3_prepare_v2(p->db, "UPDATE clipboard SET copy_count = copy_count + 1 WHERE id = ?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<ClipboardEntry> ClipboardDB::search(const std::string& query, int limit) {
    std::vector<ClipboardEntry> results;
    sqlite3_stmt* stmt;
    sqlite3_prepare_v2(p->db, "SELECT id, text, timestamp, copy_count FROM clipboard WHERE text LIKE ? ORDER BY timestamp DESC LIMIT ?", -1, &stmt, nullptr);
    std::string pattern = "%" + query + "%";
    sqlite3_bind_text(stmt, 1, pattern.c_str(), pattern.size(), SQLITE_STATIC);
    sqlite3_bind_int(stmt, 2, limit);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ClipboardEntry e;
        e.id = sqlite3_column_int(stmt, 0);
        e.text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        e.timestamp = sqlite3_column_int64(stmt, 2);
        e.copy_count = sqlite3_column_int(stmt, 3);
        results.push_back(e);
    }
    sqlite3_finalize(stmt);
    return results;
}

void ClipboardDB::remove(int id) {
    sqlite3_stmt* stmt;
    sqlite3_prepare_v2(p->db, "DELETE FROM clipboard WHERE id = ?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void ClipboardDB::clear() {
    sqlite3_exec(p->db, "DELETE FROM clipboard", nullptr, nullptr, nullptr);
}
