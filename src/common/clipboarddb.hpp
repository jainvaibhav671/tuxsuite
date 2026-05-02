#ifndef CLIPBOARDDB_HPP
#define CLIPBOARDDB_HPP

#include <string>
#include <vector>
#include <optional>

struct ClipboardEntry {
    int id;
    std::string text;
    int64_t timestamp;
    int copy_count;
};

class ClipboardDB {
public:
    explicit ClipboardDB(const std::string& path);
    ~ClipboardDB();

    void init();
    void insert(const std::string& text);
    std::vector<ClipboardEntry> recent(int limit = 50);
    std::optional<ClipboardEntry> get(int id);
    void increment_copy_count(int id);
    std::vector<ClipboardEntry> search(const std::string& query, int limit = 20);
    void remove(int id);
    void clear();

private:
    struct Impl;
    Impl* p;
};

#endif
