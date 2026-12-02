#include "search/library.hpp"

#include "fs/path_sanitizer.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace media::search {
namespace {

namespace fs = std::filesystem;

constexpr int k_max_depth = 8;
constexpr int k_max_files = 4000;
constexpr int k_max_limit = 200;
constexpr std::size_t k_text_cap = 256u * 1024u;

struct DateWindow {
    bool active = false;
    std::string from;
    std::string to;
};

struct TextIndex {
    std::unordered_map<std::string, std::string> by_key;
    std::unordered_map<std::string, std::string> key_by_path;
    std::unordered_map<std::string, std::string> parent_of;
};

struct Acc {
    std::vector<LibraryHit> hits;
    std::unordered_map<std::string, std::size_t> index;
    int files_seen = 0;
    int root_files = 0;
    bool root_capped = false;
    bool scan_stopped = false;
    bool cancelled = false;
    std::vector<std::string> missing;
    std::vector<std::string> warnings;
};

void begin_root(Acc& acc)
{
    acc.root_files = 0;
    acc.root_capped = false;
}

void note_root_cap(Acc& acc)
{
    acc.scan_stopped = true;
    acc.root_capped = true;
}

bool cancelled(const LibraryQuery& query, Acc& acc)
{
    if (query.cancel_requested && query.cancel_requested()) {
        acc.cancelled = true;
        return true;
    }
    return false;
}

std::string ascii_lower(std::string text)
{
    for (char& c : text)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::string norm_path(const fs::path& path)
{
    std::string text = media::path::path_to_utf8(path.lexically_normal());
    for (char& c : text) {
        if (c == '\\')
            c = '/';
    }
#if defined(_WIN32)
    text = ascii_lower(std::move(text));
#endif
    return text;
}

int hex_value(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

std::string percent_decode(std::string_view in)
{
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%' && i + 2 < in.size()) {
            const int hi = hex_value(in[i + 1]);
            const int lo = hex_value(in[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>(hi * 16 + lo));
                i += 2;
                continue;
            }
        }
        out.push_back(in[i]);
    }
    return out;
}

std::string file_key_path(std::string key)
{
    if (key.rfind("file:", 0) == 0) {
        std::string rest = key.substr(5);
        if (rest.rfind("//localhost/", 0) == 0)
            rest = rest.substr(std::string("//localhost").size());
        else if (rest.rfind("///", 0) == 0)
            rest = rest.substr(2);
        else if (rest.rfind("//", 0) == 0)
            return {};
        key = percent_decode(rest);
#if defined(_WIN32)
        if (key.size() >= 3 && key[0] == '/'
            && std::isalpha(static_cast<unsigned char>(key[1])) && key[2] == ':')
            key.erase(key.begin());
#endif
    } else if (key.find("://") != std::string::npos) {
        return {};
    }
    if (key.size() >= 2 && (key[0] == '/' || (key.size() >= 3 && key[1] == ':')))
        return key;
    return {};
}

bool reparse_point(const fs::file_status& st)
{
    const fs::file_type type = st.type();
    if (type == fs::file_type::symlink)
        return true;
#if defined(_WIN32)
    return type == fs::file_type::junction;
#else
    return false;
#endif
}

bool plain_regular(const fs::path& path)
{
    std::error_code ec;
    const fs::file_status st = fs::symlink_status(path, ec);
    return !ec && fs::is_regular_file(st) && !reparse_point(st);
}

std::string generic_key(const fs::path& path)
{
    return norm_path(path);
}

bool under_root(const fs::path& root, const fs::path& file)
{
    std::error_code ec;
    const fs::path base = fs::absolute(root, ec).lexically_normal();
    if (ec || base.empty())
        return false;
    fs::path full = file;
    if (!full.is_absolute())
        full = base / full;
    ec.clear();
    full = fs::absolute(full, ec).lexically_normal();
    if (ec || full.empty())
        full = (base / file).lexically_normal();
    const std::string base_key = generic_key(base);
    const std::string full_key = generic_key(full);
    if (full_key == base_key)
        return true;
    if (full_key.size() <= base_key.size() || full_key.compare(0, base_key.size(), base_key) != 0)
        return false;
    return base_key.back() == '/' || full_key[base_key.size()] == '/';
}

bool link_escapes(const fs::path& root, const fs::path& file)
{
    std::error_code ec;
    const fs::path base = fs::absolute(root, ec).lexically_normal();
    if (ec || base.empty())
        return true;
    fs::path full = file.is_absolute() ? file : base / file;
    ec.clear();
    full = fs::absolute(full, ec).lexically_normal();
    if (ec)
        full = (base / file).lexically_normal();
    const fs::path rel = full.lexically_relative(base);
    fs::path cursor = base;
    for (const fs::path& part : rel) {
        const std::string name = media::path::path_to_utf8(part);
        if (name.empty() || name == "." || name == "..")
            return true;
        cursor /= part;
        ec.clear();
        const fs::file_status st = fs::symlink_status(cursor, ec);
        if (!ec && reparse_point(st))
            return true;
    }
    return false;
}

std::optional<fs::path> contained_regular(const fs::path& root, const std::string& raw)
{
    if (raw.empty())
        return std::nullopt;
    std::string local = raw;
    if (local.rfind("file:", 0) == 0 || local.find("://") != std::string::npos) {
        local = file_key_path(local);
        if (local.empty())
            return std::nullopt;
    }
    fs::path path;
    try {
        path = media::path::path_from_utf8(local);
    } catch (...) {
        return std::nullopt;
    }
    if (path.empty())
        return std::nullopt;
    if (!path.is_absolute())
        path = root / path;
    if (!under_root(root, path) || link_escapes(root, path) || !plain_regular(path))
        return std::nullopt;
    return path.lexically_normal();
}

void warn(Acc& acc, const std::string& message)
{
    if (message.empty())
        return;
    if (std::find(acc.warnings.begin(), acc.warnings.end(), message) == acc.warnings.end())
        acc.warnings.push_back(message);
}

std::string json_string(const nlohmann::json& obj, const char* key)
{
    if (!obj.is_object() || !obj.contains(key) || !obj[key].is_string())
        return {};
    return obj[key].get<std::string>();
}

std::string local_day(std::int64_t when_ms)
{
    if (when_ms <= 0)
        return {};
    const std::time_t instant = static_cast<std::time_t>(when_ms / 1000);
    std::tm local{};
#if defined(_WIN32)
    if (localtime_s(&local, &instant) != 0)
        return {};
#else
    if (!localtime_r(&instant, &local))
        return {};
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
    return buf;
}

std::string today_local()
{
    const auto now = std::chrono::system_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    return local_day(static_cast<std::int64_t>(ms));
}

bool parse_ymd(std::string_view text, int& year, unsigned& month, unsigned& day)
{
    if (text.size() != 10 || text[4] != '-' || text[7] != '-')
        return false;
    year = 0;
    month = 0;
    day = 0;
    for (int i = 0; i < 4; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[static_cast<std::size_t>(i)])))
            return false;
        year = year * 10 + (text[static_cast<std::size_t>(i)] - '0');
    }
    for (int i = 5; i < 7; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[static_cast<std::size_t>(i)])))
            return false;
        month = month * 10u + static_cast<unsigned>(text[static_cast<std::size_t>(i)] - '0');
    }
    for (int i = 8; i < 10; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[static_cast<std::size_t>(i)])))
            return false;
        day = day * 10u + static_cast<unsigned>(text[static_cast<std::size_t>(i)] - '0');
    }
    // libstdc++ 10 has no std::chrono::year_month_day. mktime normalizes an
    // impossible day (31 Feb) so a round-trip rejects it.
    std::tm when{};
    when.tm_year = year - 1900;
    when.tm_mon = static_cast<int>(month) - 1;
    when.tm_mday = static_cast<int>(day);
    when.tm_hour = 12;
    const std::tm entered = when;
    if (std::mktime(&when) == static_cast<std::time_t>(-1))
        return false;
    return when.tm_year == entered.tm_year && when.tm_mon == entered.tm_mon && when.tm_mday == entered.tm_mday;
}

std::optional<std::string> shift_day(std::string_view day, int delta)
{
    int year = 0;
    unsigned month = 0;
    unsigned dom = 0;
    if (!parse_ymd(day, year, month, dom))
        return std::nullopt;
    std::tm when{};
    when.tm_year = year - 1900;
    when.tm_mon = static_cast<int>(month) - 1;
    when.tm_mday = static_cast<int>(dom) + delta;
    when.tm_hour = 12;
    if (std::mktime(&when) == static_cast<std::time_t>(-1))
        return std::nullopt;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d",
                  when.tm_year + 1900, when.tm_mon + 1, when.tm_mday);
    return buf;
}

std::optional<std::string> resolve_day_token(const std::string& token, std::string& error)
{
    if (token.empty())
        return std::string{};
    const std::string lower = ascii_lower(token);
    if (lower == "today")
        return today_local();
    if (lower == "yesterday") {
        const std::string today = today_local();
        auto shifted = shift_day(today, -1);
        if (!shifted) {
            error = "library: could not resolve yesterday";
            return std::nullopt;
        }
        return *shifted;
    }
    int year = 0;
    unsigned month = 0;
    unsigned dom = 0;
    if (!parse_ymd(token, year, month, dom)) {
        error = "library: day must be today, yesterday, or YYYY-MM-DD";
        return std::nullopt;
    }
    return token;
}

std::optional<DateWindow> resolve_window(const LibraryQuery& query, std::string& error)
{
    DateWindow window;
    const auto day = resolve_day_token(query.day, error);
    if (!day)
        return std::nullopt;
    std::string from;
    std::string to;
    if (!query.day_from.empty()) {
        int year = 0;
        unsigned month = 0;
        unsigned dom = 0;
        if (!parse_ymd(query.day_from, year, month, dom)) {
            error = "library: from must be YYYY-MM-DD";
            return std::nullopt;
        }
        from = query.day_from;
    }
    if (!query.day_to.empty()) {
        int year = 0;
        unsigned month = 0;
        unsigned dom = 0;
        if (!parse_ymd(query.day_to, year, month, dom)) {
            error = "library: to must be YYYY-MM-DD";
            return std::nullopt;
        }
        to = query.day_to;
    }
    if (!day->empty()) {
        from = from.empty() || *day > from ? *day : from;
        to = to.empty() || *day < to ? *day : to;
    }
    if (!from.empty() || !to.empty()) {
        if (!from.empty() && !to.empty() && from > to) {
            error = "library: day range is empty";
            return std::nullopt;
        }
        window.active = true;
        window.from = std::move(from);
        window.to = std::move(to);
    }
    return window;
}

bool in_window(const DateWindow& window, const std::string& day)
{
    if (!window.active)
        return true;
    if (day.empty())
        return false;
    if (!window.from.empty() && day < window.from)
        return false;
    if (!window.to.empty() && day > window.to)
        return false;
    return true;
}

void append_utf8(std::string& out, char32_t cp)
{
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
        return;
    }
    if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        return;
    }
    if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        return;
    }
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
}

bool next_cp(std::string_view text, std::size_t& i, char32_t& cp)
{
    if (i >= text.size())
        return false;
    const auto* s = reinterpret_cast<const unsigned char*>(text.data());
    const unsigned char c0 = s[i];
    auto cont = [&](int n) {
        if (i + static_cast<std::size_t>(n) > text.size())
            return false;
        for (int k = 1; k < n; ++k) {
            if ((s[i + static_cast<std::size_t>(k)] & 0xC0) != 0x80)
                return false;
        }
        return true;
    };
    if (c0 < 0x80) {
        cp = c0;
        ++i;
        return true;
    }
    if ((c0 & 0xE0) == 0xC0 && c0 >= 0xC2 && cont(2)) {
        cp = (static_cast<char32_t>(c0 & 0x1F) << 6) | (s[i + 1] & 0x3F);
        i += 2;
        return true;
    }
    if ((c0 & 0xF0) == 0xE0 && cont(3)) {
        const char32_t value = (static_cast<char32_t>(c0 & 0x0F) << 12)
            | (static_cast<char32_t>(s[i + 1] & 0x3F) << 6)
            | (s[i + 2] & 0x3F);
        if (value >= 0x800 && (value < 0xD800 || value > 0xDFFF)) {
            cp = value;
            i += 3;
            return true;
        }
    }
    if ((c0 & 0xF8) == 0xF0 && c0 <= 0xF4 && cont(4)) {
        const char32_t value = (static_cast<char32_t>(c0 & 0x07) << 18)
            | (static_cast<char32_t>(s[i + 1] & 0x3F) << 12)
            | (static_cast<char32_t>(s[i + 2] & 0x3F) << 6)
            | (s[i + 3] & 0x3F);
        if (value >= 0x10000 && value <= 0x10FFFF) {
            cp = value;
            i += 4;
            return true;
        }
    }
    ++i;
    cp = 0;
    return true;
}

bool combining_mark(char32_t cp)
{
    return (cp >= 0x0300 && cp <= 0x036F)
        || (cp >= 0x1AB0 && cp <= 0x1AFF)
        || (cp >= 0x1DC0 && cp <= 0x1DFF)
        || (cp >= 0x20D0 && cp <= 0x20FF)
        || (cp >= 0xFE20 && cp <= 0xFE2F);
}

bool word_cp(char32_t cp)
{
    if (cp == 0 || combining_mark(cp))
        return false;
    if (cp < 0x80)
        return std::isalnum(static_cast<unsigned char>(cp)) != 0;
    if (cp == 0x00A0 || (cp >= 0x2000 && cp <= 0x206F))
        return false;
    if ((cp >= 0x3000 && cp <= 0x303F) || (cp >= 0xFE30 && cp <= 0xFE4F))
        return false;
    if ((cp >= 0xFF00 && cp <= 0xFF0F) || (cp >= 0xFF1A && cp <= 0xFF20)
        || (cp >= 0xFF3B && cp <= 0xFF40) || (cp >= 0xFF5B && cp <= 0xFF65))
        return false;
    return true;
}

const char* latin_ext_base(char32_t cp)
{
    static const char* table[128] = {
        "a", "a", "a", "a", "a", "a", "c", "c", "c", "c", "c", "c", "c", "c", "d", "d",
        "d", "d", "e", "e", "e", "e", "e", "e", "e", "e", "e", "e", "g", "g", "g", "g",
        "g", "g", "g", "g", "h", "h", "h", "h", "i", "i", "i", "i", "i", "i", "i", "i",
        "i", "i", "ij", "ij", "j", "j", "k", "k", "k", "l", "l", "l", "l", "l", "l", "l",
        "l", "l", "l", "n", "n", "n", "n", "n", "n", "n", "n", "n", "o", "o", "o", "o",
        "o", "o", "oe", "oe", "r", "r", "r", "r", "r", "r", "s", "s", "s", "s", "s", "s",
        "s", "s", "t", "t", "t", "t", "t", "t", "u", "u", "u", "u", "u", "u", "u", "u",
        "u", "u", "u", "u", "w", "w", "y", "y", "y", "z", "z", "z", "z", "z", "z", "s",
    };
    if (cp < 0x100 || cp > 0x17F)
        return nullptr;
    return table[cp - 0x100];
}

void append_folded(std::string& out, char32_t cp)
{
    if (cp >= 'A' && cp <= 'Z') {
        out.push_back(static_cast<char>(cp - 'A' + 'a'));
        return;
    }
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
        return;
    }
    if (cp == 0x00DF || cp == 0x1E9E) {
        out += "ss";
        return;
    }
    if (cp == 0x00C6 || cp == 0x00E6) {
        out += "ae";
        return;
    }
    if (cp == 0x00DE || cp == 0x00FE) {
        out += "th";
        return;
    }
    if ((cp >= 0x00C0 && cp <= 0x00C5) || (cp >= 0x00E0 && cp <= 0x00E5)) {
        out.push_back('a');
        return;
    }
    if (cp == 0x00C7 || cp == 0x00E7) {
        out.push_back('c');
        return;
    }
    if ((cp >= 0x00C8 && cp <= 0x00CB) || (cp >= 0x00E8 && cp <= 0x00EB)) {
        out.push_back('e');
        return;
    }
    if ((cp >= 0x00CC && cp <= 0x00CF) || (cp >= 0x00EC && cp <= 0x00EF)) {
        out.push_back('i');
        return;
    }
    if (cp == 0x00D0 || cp == 0x00F0) {
        out.push_back('d');
        return;
    }
    if (cp == 0x00D1 || cp == 0x00F1) {
        out.push_back('n');
        return;
    }
    if ((cp >= 0x00D2 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00D8)
        || (cp >= 0x00F2 && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00F8)) {
        out.push_back('o');
        return;
    }
    if ((cp >= 0x00D9 && cp <= 0x00DC) || (cp >= 0x00F9 && cp <= 0x00FC)) {
        out.push_back('u');
        return;
    }
    if (cp == 0x00DD || cp == 0x00FD || cp == 0x00FF) {
        out.push_back('y');
        return;
    }
    if (const char* base = latin_ext_base(cp)) {
        out += base;
        return;
    }
    if (cp >= 0x0410 && cp <= 0x042F)
        cp += 0x20;
    else if (cp == 0x0401)
        cp = 0x0451;
    append_utf8(out, cp);
}

struct Folded {
    std::string text;
    std::vector<std::size_t> origin;
};

void append_folded_at(Folded& out, char32_t cp, std::size_t at)
{
    append_folded(out.text, cp);
    out.origin.resize(out.text.size(), at);
}

Folded fold_text(std::string_view raw)
{
    Folded out;
    out.text.reserve(raw.size());
    std::size_t i = 0;
    bool space = false;
    while (i < raw.size()) {
        const std::size_t at = i;
        char32_t cp = 0;
        if (!next_cp(raw, i, cp))
            break;
        if (cp == 0 || combining_mark(cp))
            continue;
        if (!word_cp(cp)) {
            if (!space && !out.text.empty()) {
                out.text.push_back(' ');
                out.origin.push_back(at);
                space = true;
            }
            continue;
        }
        append_folded_at(out, cp, at);
        space = false;
    }
    return out;
}

std::vector<std::string> tokens_of(std::string_view raw)
{
    std::vector<std::string> out;
    std::string cur;
    std::size_t i = 0;
    auto flush = [&] {
        if (cur.empty())
            return;
        out.push_back(std::move(cur));
        cur.clear();
    };
    while (i < raw.size()) {
        char32_t cp = 0;
        if (!next_cp(raw, i, cp))
            break;
        if (cp == 0 || combining_mark(cp))
            continue;
        if (!word_cp(cp)) {
            flush();
            continue;
        }
        append_folded(cur, cp);
    }
    flush();
    return out;
}

std::string flatten(std::string_view text)
{
    std::string flat;
    flat.reserve(text.size());
    bool space = false;
    for (char c : text) {
        if (c == '\r' || c == '\n' || c == '\t')
            c = ' ';
        if (c == ' ') {
            if (space)
                continue;
            space = true;
        } else {
            space = false;
        }
        flat.push_back(c);
    }
    std::size_t begin = 0;
    std::size_t end = flat.size();
    while (begin < end && flat[begin] == ' ')
        ++begin;
    while (end > begin && flat[end - 1] == ' ')
        --end;
    return flat.substr(begin, end - begin);
}

bool utf8_continuation(unsigned char c)
{
    return (c & 0xC0) == 0x80;
}

std::size_t utf8_floor(const std::string& text, std::size_t index)
{
    if (index > text.size())
        index = text.size();
    while (index > 0 && utf8_continuation(static_cast<unsigned char>(text[index])))
        --index;
    return index;
}

std::size_t utf8_cut(const std::string& text, std::size_t index)
{
    if (index >= text.size())
        return text.size();
    if (index > 0 && utf8_continuation(static_cast<unsigned char>(text[index])))
        return utf8_floor(text, index);
    return index;
}

std::string snippet_of(const std::string& text, const std::vector<std::string>& tokens)
{
    const std::string flat = flatten(text);
    if (flat.empty())
        return {};
    const Folded folded = fold_text(flat);
    std::size_t at = std::string::npos;
    std::size_t token_bytes = 0;
    if (!tokens.empty()) {
        for (const std::string& token : tokens) {
            at = folded.text.find(token);
            if (at != std::string::npos) {
                token_bytes = token.size();
                break;
            }
        }
    }
    std::size_t begin = 0;
    std::size_t end = flat.size();
    if (at == std::string::npos || at >= folded.origin.size()) {
        end = std::min<std::size_t>(flat.size(), 180);
    } else {
        const std::size_t origin = folded.origin[at];
        const std::size_t last = std::min(folded.origin.size() - 1, at + token_bytes);
        begin = origin > 60 ? origin - 60 : 0;
        end = std::min(flat.size(), folded.origin[last] + 120);
    }
    begin = utf8_floor(flat, begin);
    end = utf8_cut(flat, end);
    if (end < begin)
        end = begin;
    std::string snippet = flat.substr(begin, end - begin);
    if (begin > 0)
        snippet.insert(0, "...");
    if (end < flat.size())
        snippet += "...";
    return snippet;
}

bool tokens_match(const std::string& hay, const std::vector<std::string>& tokens)
{
    if (tokens.empty())
        return true;
    const std::string folded = fold_text(hay).text;
    for (const std::string& token : tokens) {
        if (folded.find(token) == std::string::npos)
            return false;
    }
    return true;
}

bool visible_text(std::string_view text)
{
    std::size_t i = 0;
    while (i < text.size()) {
        char32_t cp = 0;
        if (!next_cp(text, i, cp))
            break;
        if (cp == 0 || combining_mark(cp))
            continue;
        if (cp > 0x20 && cp != 0x7F && cp != 0xA0)
            return true;
    }
    return false;
}

std::string extension_of(const fs::path& path)
{
    return ascii_lower(media::path::path_to_utf8(path.extension()));
}

enum class MediaClass { None, Audio, Picture, Video };

MediaClass class_of(const fs::path& path)
{
    const std::string ext = extension_of(path);
    if (ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".aac" || ext == ".ogg"
        || ext == ".flac" || ext == ".opus")
        return MediaClass::Audio;
    if (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".webp" || ext == ".heic"
        || ext == ".gif" || ext == ".bmp")
        return MediaClass::Picture;
    if (ext == ".mp4" || ext == ".mkv" || ext == ".webm" || ext == ".mov" || ext == ".m4v"
        || ext == ".3gp")
        return MediaClass::Video;
    return MediaClass::None;
}

bool is_page_markdown(const std::string& filename_lower)
{
    constexpr std::string_view prefix = "page-";
    if (filename_lower.size() < prefix.size() + 4)
        return false;
    if (filename_lower.compare(0, prefix.size(), prefix) != 0)
        return false;
    if (filename_lower.compare(filename_lower.size() - 3, 3, ".md") != 0)
        return false;
    for (std::size_t i = prefix.size(); i + 3 < filename_lower.size(); ++i) {
        const char c = filename_lower[i];
        if (c < '0' || c > '9')
            return false;
    }
    return true;
}

// spoken.md is the desktop script. source.md and page-N.md are what the phone
// reader commits. page-N.vK.md is an older revision and stays out.
bool reader_script(const fs::path& path, std::string& text_source)
{
    const std::string name = ascii_lower(media::path::path_to_utf8(path.filename()));
    if (name == "spoken.md") {
        text_source = "spoken";
        return true;
    }
    const std::string generic = norm_path(path);
    const bool in_reader = generic.find("/reader/") != std::string::npos
        && generic.find("/created/") == std::string::npos;
    if (!in_reader)
        return false;
    if (name == "source.md") {
        text_source = "source";
        return true;
    }
    if (is_page_markdown(name)) {
        text_source = "page";
        return true;
    }
    return false;
}

std::string stem_title(const fs::path& path)
{
    std::string name = media::path::path_to_utf8(path.stem());
    if (name.empty())
        name = media::path::path_to_utf8(path.filename());
    return name.empty() ? std::string{"Untitled"} : name;
}

struct FileStamp {
    std::int64_t when_ms = 0;
    std::int64_t modified_ms = 0;
    const char* source = "unknown";
};

std::int64_t file_clock_ms(fs::file_time_type stamp)
{
#if defined(_MSC_VER)
    const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(stamp);
#else
    const auto sys = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        stamp - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
#endif
    return std::chrono::duration_cast<std::chrono::milliseconds>(sys.time_since_epoch()).count();
}

FileStamp file_stamp(const fs::path& path)
{
    FileStamp out;
    std::error_code ec;
    const auto modified = fs::last_write_time(path, ec);
    if (!ec)
        out.modified_ms = file_clock_ms(modified);
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (GetFileAttributesExW(path.wstring().c_str(), GetFileExInfoStandard, &info)) {
        auto from_filetime = [](const FILETIME& ft) -> std::int64_t {
            ULARGE_INTEGER ticks;
            ticks.LowPart = ft.dwLowDateTime;
            ticks.HighPart = ft.dwHighDateTime;
            if (ticks.QuadPart == 0)
                return 0;
            return static_cast<std::int64_t>(ticks.QuadPart / 10000ULL) - 11644473600000LL;
        };
        const std::int64_t created = from_filetime(info.ftCreationTime);
        const std::int64_t wrote = from_filetime(info.ftLastWriteTime);
        if (wrote > 0)
            out.modified_ms = wrote;
        // Creation is the artifact time when it is not newer than the file's
        // last write. A backdated mtime, which tests and imports use as the
        // capture day, stays the day. An edit today keeps yesterday's creation.
        if (created > 0 && (out.modified_ms <= 0 || created <= out.modified_ms + 2000)) {
            out.when_ms = created;
            out.source = "created";
            return out;
        }
    }
#endif
    if (out.modified_ms > 0) {
        out.when_ms = out.modified_ms;
        out.source = "modified";
    }
    return out;
}

std::int64_t json_ms(const nlohmann::json& obj, const char* key)
{
    if (!obj.is_object() || !obj.contains(key) || !obj[key].is_number())
        return 0;
    try {
        return obj[key].get<std::int64_t>();
    } catch (...) {
        return 0;
    }
}

void apply_stamp(LibraryHit& hit, const FileStamp& stamp)
{
    hit.when_ms = stamp.when_ms;
    hit.modified_ms = stamp.modified_ms;
    hit.time_source = stamp.source;
}

bool wants_text(LibraryKind kind)
{
    return kind == LibraryKind::Any || kind == LibraryKind::Recording || kind == LibraryKind::Reading;
}

bool skip_dir(const fs::path& name)
{
    const std::string lower = ascii_lower(media::path::path_to_utf8(name));
    if (lower.empty() || lower[0] == '.')
        return true;
    return lower == "models" || lower == "prompts" || lower == "sessions" || lower == "schedule"
        || lower == "cache" || lower == "temp" || lower == "logs" || lower == "node_modules"
        || lower == "video-wells" || lower == "selected";
}

std::string read_capped(const fs::path& path)
{
    if (!plain_regular(path))
        return {};
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    if (size <= 0)
        return {};
    const std::streamoff take = std::min<std::streamoff>(size, static_cast<std::streamoff>(k_text_cap));
    in.seekg(0);
    std::string data(static_cast<std::size_t>(take), '\0');
    in.read(data.data(), static_cast<std::streamsize>(data.size()));
    data.resize(static_cast<std::size_t>(in.gcount()));
    data.resize(utf8_cut(data, data.size()));
    if (data.size() >= 3 && static_cast<unsigned char>(data[0]) == 0xEF
        && static_cast<unsigned char>(data[1]) == 0xBB
        && static_cast<unsigned char>(data[2]) == 0xBF)
        data.erase(0, 3);
    if (data.find('\0') != std::string::npos)
        return {};
    return data;
}

nlohmann::json read_json(Acc& acc, const fs::path& path, const char* what)
{
    std::error_code ec;
    if (!fs::exists(path, ec) || ec)
        return {};
    if (!plain_regular(path)) {
        warn(acc, std::string(what) + " is not a regular file.");
        return {};
    }
    ec.clear();
    const auto size = fs::file_size(path, ec);
    if (ec) {
        warn(acc, std::string(what) + " could not be read.");
        return {};
    }
    constexpr std::uintmax_t k_json_cap = 32ull * 1024ull * 1024ull;
    if (size > k_json_cap) {
        warn(acc, std::string(what) + " is too large to read.");
        return {};
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        warn(acc, std::string(what) + " could not be read.");
        return {};
    }
    std::string body(static_cast<std::size_t>(size), '\0');
    in.read(body.data(), static_cast<std::streamsize>(body.size()));
    body.resize(static_cast<std::size_t>(in.gcount()));
    if (body.size() >= 3 && static_cast<unsigned char>(body[0]) == 0xEF
        && static_cast<unsigned char>(body[1]) == 0xBB
        && static_cast<unsigned char>(body[2]) == 0xBF)
        body.erase(0, 3);
    try {
        return nlohmann::json::parse(body);
    } catch (...) {
        warn(acc, std::string(what) + " is not valid JSON.");
        return {};
    }
}

std::string text_for_key(const TextIndex& index, const std::string& key)
{
    std::string current = key;
    for (int guard = 0; guard < 8 && !current.empty(); ++guard) {
        const auto found = index.by_key.find(current);
        if (found != index.by_key.end() && !found->second.empty())
            return found->second;
        const auto parent = index.parent_of.find(current);
        if (parent == index.parent_of.end())
            break;
        current = parent->second;
    }
    return {};
}

std::string text_for_path(const TextIndex& index, const fs::path& path)
{
    const auto key = index.key_by_path.find(norm_path(path));
    if (key == index.key_by_path.end())
        return {};
    return text_for_key(index, key->second);
}

void remember_text(TextIndex& index, const fs::path& root, const std::string& key, const std::string& text)
{
    if (key.empty() || text.empty())
        return;
    index.by_key[key] = text;
    const auto allowed = contained_regular(root, key);
    if (!allowed)
        return;
    index.key_by_path[norm_path(*allowed)] = key;
}

void load_transcripts(Acc& acc, const LibraryQuery& query, const fs::path& root, TextIndex& index)
{
    const nlohmann::json doc = read_json(acc, root / "transcripts.json", "transcripts.json");
    if (!doc.is_object())
        return;
    int seen = 0;
    for (auto it = doc.begin(); it != doc.end(); ++it) {
        if ((++seen % 32) == 0 && cancelled(query, acc))
            return;
        if (!it.value().is_object())
            continue;
        const std::string text = json_string(it.value(), "text");
        remember_text(index, root, it.key(), text);
    }
}

void load_variants(Acc& acc, const LibraryQuery& query, const fs::path& root, TextIndex& index)
{
    const nlohmann::json doc = read_json(acc, root / "recording-variants.json", "recording-variants.json");
    if (!doc.is_object() || !doc.contains("links") || !doc["links"].is_array())
        return;
    int seen = 0;
    for (const auto& row : doc["links"]) {
        if ((++seen % 32) == 0 && cancelled(query, acc))
            return;
        if (!row.is_object())
            continue;
        const std::string child = json_string(row, "child");
        const std::string parent = json_string(row, "parent");
        if (child.empty() || parent.empty() || child == parent)
            continue;
        index.parent_of[child] = parent;
        if (const auto child_path = contained_regular(root, child))
            index.key_by_path[norm_path(*child_path)] = child;
        if (const auto parent_path = contained_regular(root, parent)) {
            if (index.key_by_path.find(norm_path(*parent_path)) == index.key_by_path.end())
                index.key_by_path[norm_path(*parent_path)] = parent;
        }
    }
}

bool kind_allows(LibraryKind filter, std::string_view kind)
{
    if (filter == LibraryKind::Any)
        return true;
    return kind == to_string(filter);
}

void add_hit(Acc& acc, const LibraryQuery& query, const DateWindow& window,
             const std::vector<std::string>& tokens, LibraryHit hit, const std::string& body)
{
    if (hit.path.empty())
        return;
    if (!kind_allows(query.kind, hit.kind))
        return;
    const bool textual = hit.kind == "recording" || hit.kind == "reading";
    if (textual && !hit.has_text && !query.include_untranscribed)
        return;
    const std::string hay = hit.title + "\n" + body;
    if (!tokens_match(hay, tokens))
        return;
    hit.day = local_day(hit.when_ms);
    if (!in_window(window, hit.day))
        return;
    if (hit.snippet.empty())
        hit.snippet = snippet_of(body.empty() ? hit.title : body, tokens);
    if (hit.text_source.empty())
        hit.text_source = hit.has_text ? "transcript" : "none";
    const std::string key = hit.device + "\n" + hit.kind + "\n" + hit.path;
    const auto existing = acc.index.find(key);
    if (existing == acc.index.end()) {
        acc.index.emplace(key, acc.hits.size());
        acc.hits.push_back(std::move(hit));
        return;
    }
    LibraryHit& prev = acc.hits[existing->second];
    if (!prev.has_text && hit.has_text)
        prev = std::move(hit);
}

LibraryHit base_hit(const LibraryRoot& root, std::string kind, std::string title, std::string path,
                    std::int64_t when_ms)
{
    LibraryHit hit;
    hit.kind = std::move(kind);
    hit.device = root.device.empty() ? "local" : root.device;
    hit.role = root.role.empty() ? "local" : root.role;
    hit.title = std::move(title);
    hit.path = std::move(path);
    hit.when_ms = when_ms;
    return hit;
}

bool job_page_script(const fs::path& path, const std::string& script_source)
{
    if (script_source != "source" && script_source != "page")
        return false;
    return norm_path(path).find("/jobs/") != std::string::npos;
}

void add_media_file(Acc& acc, const LibraryQuery& query, const DateWindow& window,
                    const std::vector<std::string>& tokens, const LibraryRoot& root,
                    const TextIndex& texts, const fs::path& path, const std::string& force_kind)
{
    if (acc.root_capped)
        return;
    const MediaClass media = class_of(path);
    std::string kind = force_kind;
    std::string script_source;
    const bool script = reader_script(path, script_source);
    if (kind.empty()) {
        if (media == MediaClass::Picture)
            kind = "picture";
        else if (media == MediaClass::Video)
            kind = "video";
        else if (media == MediaClass::Audio) {
            const std::string generic = norm_path(path);
            kind = generic.find("/created/reader/") != std::string::npos ? "reading" : "recording";
        } else if (script) {
            kind = "reading";
        } else {
            return;
        }
    }
    if (job_page_script(path, script_source))
        return;
    if (!kind_allows(query.kind, kind))
        return;
    if (acc.root_files >= k_max_files) {
        note_root_cap(acc);
        return;
    }
    ++acc.root_files;
    ++acc.files_seen;
    const FileStamp stamp = file_stamp(path);
    if (window.active && !in_window(window, local_day(stamp.when_ms)))
        return;
    std::string body;
    std::string source = "none";
    bool has_text = false;
    if (kind == "recording" || kind == "reading") {
        body = text_for_path(texts, path);
        if (!visible_text(body))
            body.clear();
        if (!body.empty()) {
            has_text = true;
            source = "transcript";
        } else if (script || extension_of(path) == ".md" || extension_of(path) == ".txt") {
            body = read_capped(path);
            if (!visible_text(body))
                body.clear();
            if (!body.empty()) {
                has_text = true;
                if (script)
                    source = script_source;
                else
                    source = kind == "reading" && extension_of(path) != ".txt" ? "spoken" : "document";
            }
        }
    }
    LibraryHit hit = base_hit(root, kind, stem_title(path), media::path::path_to_utf8(path), 0);
    apply_stamp(hit, stamp);
    hit.has_text = has_text;
    hit.text_source = source;
    add_hit(acc, query, window, tokens, std::move(hit), body);
}

void walk(Acc& acc, const LibraryQuery& query, const fs::path& dir, int depth,
          const std::function<void(const fs::path&)>& file)
{
    if (acc.cancelled || acc.root_capped)
        return;
    if (depth > k_max_depth) {
        acc.scan_stopped = true;
        return;
    }
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    const fs::directory_iterator end;
    for (; !ec && it != end; it.increment(ec)) {
        if (cancelled(query, acc) || acc.root_capped)
            return;
        std::error_code stat_ec;
        const fs::file_status st = it->symlink_status(stat_ec);
        if (stat_ec || reparse_point(st))
            continue;
        if (fs::is_directory(st)) {
            if (!skip_dir(it->path().filename()))
                walk(acc, query, it->path(), depth + 1, file);
            continue;
        }
        if (!fs::is_regular_file(st))
            continue;
        file(it->path());
    }
}

bool looks_like_profile(const fs::path& root)
{
    std::error_code ec;
    return fs::is_regular_file(root / "transcripts.json", ec)
        || fs::is_regular_file(root / "reader" / "library.json", ec)
        || fs::is_directory(root / "created", ec);
}

std::string pages_in_job(const fs::path& root, const std::string& draft_id, const std::string& job_id)
{
    if (!media::path::is_safe_path_component(draft_id) || !media::path::is_safe_path_component(job_id))
        return {};
    const fs::path dir = root / "reader" / draft_id / "jobs" / job_id;
    if (!under_root(root, dir) || link_escapes(root, dir))
        return {};
    std::error_code ec;
    const fs::file_status st = fs::symlink_status(dir, ec);
    if (ec || !fs::is_directory(st) || reparse_point(st))
        return {};
    std::vector<std::pair<std::string, std::string>> pages;
    for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
        std::error_code stat_ec;
        const fs::file_status child = it->symlink_status(stat_ec);
        if (stat_ec || reparse_point(child) || !fs::is_regular_file(child))
            continue;
        const std::string name = ascii_lower(media::path::path_to_utf8(it->path().filename()));
        if (!is_page_markdown(name))
            continue;
        std::string page = read_capped(it->path());
        if (!visible_text(page))
            continue;
        pages.emplace_back(name, std::move(page));
    }
    std::sort(pages.begin(), pages.end(), [](const auto& a, const auto& b) {
        auto number = [](const std::string& name) {
            int value = 0;
            for (std::size_t i = 5; i + 3 < name.size(); ++i)
                value = value * 10 + (name[i] - '0');
            return value;
        };
        const int left = number(a.first);
        const int right = number(b.first);
        if (left != right)
            return left < right;
        return a.first < b.first;
    });
    std::string body;
    for (const auto& page : pages) {
        if (!body.empty())
            body.push_back('\n');
        body += page.second;
    }
    return body;
}

void scan_profile(Acc& acc, const LibraryQuery& query, const DateWindow& window,
                  const std::vector<std::string>& tokens, const LibraryRoot& root)
{
    TextIndex texts;
    if (wants_text(query.kind)) {
        load_transcripts(acc, query, root.path, texts);
        if (acc.cancelled)
            return;
        load_variants(acc, query, root.path, texts);
        if (acc.cancelled)
            return;
    }

    const nlohmann::json library = wants_text(query.kind)
        ? read_json(acc, root.path / "reader" / "library.json", "reader/library.json")
        : nlohmann::json{};
    if (library.is_object() && library.contains("draft") && library["draft"].is_object()) {
        const auto& draft = library["draft"];
        const std::string draft_title = json_string(draft, "title");
        const std::string draft_id = json_string(draft, "id");
        if (draft.contains("jobs") && draft["jobs"].is_array()) {
            int seen = 0;
            for (const auto& job : draft["jobs"]) {
                if ((++seen % 16) == 0 && cancelled(query, acc))
                    return;
                if (!job.is_object())
                    continue;
                const std::string name = json_string(job, "name");
                const std::string source = json_string(job, "path");
                const std::string spoken = json_string(job, "spoken");
                const std::string job_root = json_string(job, "root");
                const std::string job_id = json_string(job, "id");
                std::string body = text_for_key(texts, spoken);
                if (body.empty())
                    body = text_for_key(texts, job_root);
                std::string source_name = "transcript";
                fs::path display;
                if (const auto file = contained_regular(root.path, source)) {
                    display = *file;
                    if (body.empty()) {
                        const std::string ext = extension_of(*file);
                        if (ext == ".txt" || ext == ".md") {
                            body = read_capped(*file);
                            if (!body.empty())
                                source_name = "document";
                        }
                    }
                }
                if (body.empty()) {
                    if (const auto spoken_file = contained_regular(root.path, spoken)) {
                        body = text_for_path(texts, *spoken_file);
                        if (!body.empty())
                            display = *spoken_file;
                    }
                }
                if (body.empty()
                    && media::path::is_safe_path_component(draft_id)
                    && media::path::is_safe_path_component(job_id)) {
                    const fs::path script = root.path / "reader" / draft_id / "jobs" / job_id / "source.md";
                    if (under_root(root.path, script) && !link_escapes(root.path, script)) {
                        body = read_capped(script);
                        if (!visible_text(body))
                            body.clear();
                        if (!body.empty()) {
                            source_name = "source";
                            display = script;
                        }
                    }
                }
                const bool spoken_is_locator = spoken.find("://") != std::string::npos
                    || spoken.find('/') != std::string::npos || spoken.find('\\') != std::string::npos;
                if (!spoken_is_locator && visible_text(spoken)) {
                    if (!body.empty())
                        body.push_back('\n');
                    body += spoken;
                }
                const std::string page_body = pages_in_job(root.path, draft_id, job_id);
                const bool source_match = !body.empty() && tokens_match(body, tokens);
                const bool page_match = !page_body.empty() && tokens_match(page_body, tokens);
                if (!page_body.empty()) {
                    if (!body.empty())
                        body.push_back('\n');
                    body += page_body;
                    if (page_match && !source_match)
                        source_name = "page";
                    else if (source_name != "source" && source_name != "document" && source_name != "transcript")
                        source_name = "page";
                }
                if (!visible_text(body))
                    body.clear();
                std::string title = name.empty() ? draft_title : name;
                if (!draft_title.empty() && !name.empty() && draft_title != name)
                    title = draft_title + " — " + name;
                if (title.empty())
                    title = "Reading";
                std::string path = !display.empty() ? media::path::path_to_utf8(display) : std::string{};
                if (path.empty() && file_key_path(spoken).empty() && spoken.find("://") == std::string::npos)
                    path = spoken;
                FileStamp stamp;
                if (!display.empty())
                    stamp = file_stamp(display);
                if (const std::int64_t created = json_ms(job, "created_ms")) {
                    stamp.when_ms = created;
                    stamp.source = "created";
                } else if (const std::int64_t captured = json_ms(job, "captured_ms")) {
                    stamp.when_ms = captured;
                    stamp.source = "captured";
                }
                LibraryHit hit = base_hit(root, "reading", std::move(title), std::move(path), 0);
                apply_stamp(hit, stamp);
                if (media::path::is_safe_path_component(draft_id) && media::path::is_safe_path_component(job_id))
                    hit.artifact_id = draft_id + "/" + job_id;
                hit.has_text = !body.empty();
                hit.text_source = hit.has_text ? source_name : "none";
                add_hit(acc, query, window, tokens, std::move(hit), body);
            }
        }
    }

    auto on_file = [&](const fs::path& path) {
        add_media_file(acc, query, window, tokens, root, texts, path, {});
    };
    auto plain_dir = [](const fs::path& path) {
        std::error_code ec;
        const fs::file_status st = fs::symlink_status(path, ec);
        return !ec && fs::is_directory(st) && !reparse_point(st);
    };
    auto walk_tree = [&](const fs::path& dir) {
        if (acc.cancelled || !plain_dir(dir))
            return;
        acc.root_files = 0;
        acc.root_capped = false;
        walk(acc, query, dir, 0, on_file);
    };
    walk_tree(root.path / "created");
    walk_tree(root.path / "workspace");
    walk_tree(root.path / "reader");

    if (acc.cancelled)
        return;
    int seen = 0;
    for (const auto& [key, text] : texts.by_key) {
        if ((++seen % 32) == 0 && cancelled(query, acc))
            return;
        if (const auto allowed = contained_regular(root.path, key)) {
            const std::string generic = norm_path(*allowed);
            const bool listed = generic.find("/created/") != std::string::npos
                || generic.find("/workspace/") != std::string::npos
                || generic.find("/reader/") != std::string::npos;
            if (!listed)
                add_media_file(acc, query, window, tokens, root, texts, *allowed, {});
            continue;
        }
        if (!file_key_path(key).empty())
            continue;
        std::string title = "Recording";
        const auto slash = key.find_last_of("/\\");
        if (slash != std::string::npos && slash + 1 < key.size())
            title = key.substr(slash + 1);
        std::string body = text;
        if (!visible_text(body))
            body.clear();
        LibraryHit hit = base_hit(root, "recording", std::move(title), key, 0);
        hit.time_source = "unknown";
        hit.has_text = !body.empty();
        hit.text_source = hit.has_text ? "transcript" : "none";
        add_hit(acc, query, window, tokens, std::move(hit), body);
    }
}

void scan_media_tree(Acc& acc, const LibraryQuery& query, const DateWindow& window,
                     const std::vector<std::string>& tokens, const LibraryRoot& root)
{
    TextIndex empty;
    walk(acc, query, root.path, 0, [&](const fs::path& path) {
        add_media_file(acc, query, window, tokens, root, empty, path, {});
    });
}

void finish(LibraryResult& result, Acc& acc, const LibraryQuery& query)
{
    std::stable_sort(acc.hits.begin(), acc.hits.end(), [](const LibraryHit& a, const LibraryHit& b) {
        if (a.when_ms != b.when_ms)
            return a.when_ms > b.when_ms;
        if (a.title != b.title)
            return a.title < b.title;
        return a.path < b.path;
    });
    const int limit = std::clamp(query.limit, 1, k_max_limit);
    const bool limit_truncated = static_cast<int>(acc.hits.size()) > limit;
    if (limit_truncated)
        acc.hits.resize(static_cast<std::size_t>(limit));
    result.hits = std::move(acc.hits);
    int with_text = 0;
    int recordings = 0;
    int readings = 0;
    int pictures = 0;
    int videos = 0;
    for (const LibraryHit& hit : result.hits) {
        if (hit.has_text)
            ++with_text;
        if (hit.kind == "recording")
            ++recordings;
        else if (hit.kind == "reading")
            ++readings;
        else if (hit.kind == "picture")
            ++pictures;
        else if (hit.kind == "video")
            ++videos;
    }
    result.stats = {
        {"files_seen", acc.files_seen},
        {"returned", static_cast<int>(result.hits.size())},
        {"with_text", with_text},
        {"recordings", recordings},
        {"readings", readings},
        {"pictures", pictures},
        {"videos", videos},
        {"truncated", acc.scan_stopped || limit_truncated},
        {"scan_truncated", acc.scan_stopped},
        {"limit_truncated", limit_truncated},
        {"transcribe", query.transcribe ? "not_run" : "not_requested"},
        {"missing_roots", acc.missing},
        {"warnings", acc.warnings},
    };
    if (query.transcribe)
        result.note = "Transcription was not run. A recording without text can be transcribed later.";
    result.ok = true;
}

} // namespace

bool library_kind_from(std::string_view text, LibraryKind& out)
{
    const std::string lower = ascii_lower(std::string(text));
    if (lower.empty() || lower == "any") {
        out = LibraryKind::Any;
        return true;
    }
    if (lower == "recording" || lower == "recordings") {
        out = LibraryKind::Recording;
        return true;
    }
    if (lower == "reading" || lower == "readings") {
        out = LibraryKind::Reading;
        return true;
    }
    if (lower == "picture" || lower == "pictures" || lower == "photo" || lower == "photos"
        || lower == "image" || lower == "images") {
        out = LibraryKind::Picture;
        return true;
    }
    if (lower == "video" || lower == "videos" || lower == "clip" || lower == "clips") {
        out = LibraryKind::Video;
        return true;
    }
    return false;
}

const char* to_string(LibraryKind kind) noexcept
{
    switch (kind) {
    case LibraryKind::Any: return "any";
    case LibraryKind::Recording: return "recording";
    case LibraryKind::Reading: return "reading";
    case LibraryKind::Picture: return "picture";
    case LibraryKind::Video: return "video";
    }
    return "any";
}

LibraryResult search_library(const LibraryQuery& query, const std::vector<LibraryRoot>& roots)
{
    LibraryResult result;
    if (roots.empty()) {
        result.error = "library: no root";
        return result;
    }
    LibraryQuery bounded = query;
    if (bounded.limit < 1)
        bounded.limit = 20;
    if (bounded.limit > k_max_limit)
        bounded.limit = k_max_limit;
    std::string error;
    const auto window = resolve_window(bounded, error);
    if (!window) {
        result.error = error;
        return result;
    }
    const std::vector<std::string> tokens = tokens_of(bounded.text);
    Acc acc;
    int present = 0;
    for (const LibraryRoot& root : roots) {
        if (cancelled(bounded, acc))
            break;
        std::error_code ec;
        if (root.path.empty() || !fs::is_directory(root.path, ec)) {
            acc.missing.push_back(root.device.empty() ? media::path::path_to_utf8(root.path) : root.device);
            continue;
        }
        ++present;
        begin_root(acc);
        if (looks_like_profile(root.path))
            scan_profile(acc, bounded, *window, tokens, root);
        else
            scan_media_tree(acc, bounded, *window, tokens, root);
    }
    if (acc.cancelled) {
        result.error = "library: cancelled";
        return result;
    }
    if (present == 0) {
        result.error = "library: no readable root";
        result.stats = {{"missing_roots", acc.missing}};
        return result;
    }
    finish(result, acc, bounded);
    return result;
}

nlohmann::json library_result_json(const LibraryResult& result)
{
    nlohmann::json hits = nlohmann::json::array();
    for (const LibraryHit& hit : result.hits) {
        hits.push_back({
            {"artifact_id", hit.artifact_id},
            {"kind", hit.kind},
            {"device", hit.device},
            {"role", hit.role},
            {"title", hit.title},
            {"path", hit.path},
            {"snippet", hit.snippet},
            {"when_ms", hit.when_ms},
            {"modified_ms", hit.modified_ms},
            {"time_source", hit.time_source},
            {"day", hit.day},
            {"has_text", hit.has_text},
            {"text_source", hit.text_source},
        });
    }
    nlohmann::json body = {
        {"ok", result.ok},
        {"hits", std::move(hits)},
        {"stats", result.stats},
    };
    if (!result.error.empty())
        body["error"] = result.error;
    if (!result.note.empty())
        body["note"] = result.note;
    return body;
}

} // namespace media::search
