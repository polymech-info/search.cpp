#pragma once
// Profile library scan: recordings, readings, and pictures or videos by day.
//
// Filesystem only. A root is a Tanit profile (transcripts.json, reader/,
// created/) or a plain media folder. Pairing and VFS stay on the host.
// `host::library_peers` supplies other profiles this process can already read.
// This scan does not transcribe.

#include "search/api.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace media::search {

enum class LibraryKind {
    Any,
    Recording,
    Reading,
    Picture,
    Video,
};

struct LibraryQuery {
    /// Token AND over the title and any saved text. Empty lists by kind and day.
    std::string text;
    LibraryKind kind = LibraryKind::Any;
    /// `today`, `yesterday`, or `YYYY-MM-DD`. Empty means no single day.
    std::string day;
    /// Inclusive local calendar dates. Combined with `day` as an intersection.
    std::string day_from;
    std::string day_to;
    int limit = 20;
    /// Recordings and readings with no saved text still match a title or a day.
    bool include_untranscribed = true;
    /// Accepted and never executed. The result says transcription was not run.
    bool transcribe = false;
    std::function<bool()> cancel_requested;
};

struct LibraryRoot {
    std::filesystem::path path;
    std::string device = "local";
    /// `phone`, `desktop`, or `local`.
    std::string role = "local";
};

struct LibraryHit {
    /// Stable id when the profile has one: `draft/job` for a reading, otherwise empty.
    std::string artifact_id;
    std::string kind;
    std::string device;
    std::string role;
    std::string title;
    std::string path;
    std::string snippet;
    /// Chosen time: artifact created, capture, file creation, then modification.
    std::int64_t when_ms = 0;
    std::int64_t modified_ms = 0;
    /// created | captured | modified | unknown
    std::string time_source;
    /// Local calendar date of `when_ms`, empty when the file has no time.
    std::string day;
    bool has_text = false;
    /// transcript | spoken | source | page | document | none
    std::string text_source;
};

struct LibraryResult {
    bool ok = false;
    std::string error;
    std::vector<LibraryHit> hits;
    nlohmann::json stats = nlohmann::json::object();
    std::string note;
};

PM_SEARCH_API bool library_kind_from(std::string_view text, LibraryKind& out);
PM_SEARCH_API const char* to_string(LibraryKind kind) noexcept;

PM_SEARCH_API LibraryResult search_library(const LibraryQuery& query,
                                           const std::vector<LibraryRoot>& roots);
PM_SEARCH_API nlohmann::json library_result_json(const LibraryResult& result);

} // namespace media::search
