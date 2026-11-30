# Library search

Filesystem scan of a Tanit profile for saved recordings, readings, and pictures or videos from a day. Namespace `media::search`. Entry point `search_library` in `search/library.cpp`. The agent tool is `library_search`.

This is not the semantic document index (`packages/llm.cpp` `search_query` / `search_detail`) and not a VFS listing. `pm-search-lib` does not link VFS. The scan does not transcribe.

Two more search sources sit beside this scan. They are not inputs to `search_library`.

```mermaid
flowchart TB
  Bookmarks["searchable folder bookmarks"]
  Typeahead["desktop chat typeahead"]
  NodeNames["Windows node filename walk"]
  FileSearch["file_search"]
  Profile["Tanit profile"]
  Library["library_search"]
  Bookmarks --> Typeahead
  Bookmarks --> NodeNames
  Bookmarks --> FileSearch
  Profile --> Library
```

## Other sources

These are the sources a consolidation has to account for. Nothing joins them today.

### Searchable bookmarks

`BookmarkItem` is one `settings.json` bookmark (`packages/commons.cpp/src/settings/win/settings_store.hpp`, included from `src/win/settings_store.hpp`). `searchable` defaults to true when the JSON key is missing. A bookmark is a search root only when `searchable` is set, `kind` is `node`, `node_kind` is `folder`, and `path` is non-empty. `share` is a different flag: it publishes the folder as `vfs://desktop/<name>` and does not by itself make the folder searchable.

Desktop chat typeahead treats each of those folders as a scope. `src/win/ui_next/ChatWebPanel_TypeaheadPresets.hpp` `presets_from_bookmarks` builds a preset `{kind: folder, id: bookmark:<path>, label, path}`. The same list is posted by `CSearchView`. The desktop host installs the list through `host::set_load_search_folders` in `src/search/search_host.cpp`. `search/search_presets.cpp` turns it into scopes (`InputPolicy::FileSearch`: current directory, then these folders).

The Windows node serves that list. Both routes are inside `#if defined(_WIN32)` in `packages/server.cpp/src/node-features/agent/node_chat.cpp`:

- `GET /v1/chat/typeahead-presets` returns the presets.
- `POST /v1/chat/search-names` walks those folders for a filename substring. Depth 12, 12000 entries scanned, at most 60 hits. Symlinks are skipped. Hits are `{path, title, scope_id}`.

A phone node and any non-Windows node do not register those routes. `library_search` does not read bookmarks on this device or on a peer. The phone agent never installs `set_load_search_folders`, so an unset hook returns an empty folder list.

### file_search

`packages/llm.cpp/src/llm/tools/fs/FsTools.cpp` `do_file_search` / `make_file_search`. Grep or filename search over ordinary files. `mode=grep` returns content hits. `mode=name` matches filenames and can rank a literal miss by edit distance. `indexer=rg` uses bundled ripgrep. `indexer=own` is the built-in walker.

When `inputs` and `path` are omitted, `file_search_preset_inputs` asks `search_presets` for the FileSearch policy: the agent current directory, then the searchable bookmarks. Each preset path is dropped when `llm_path_fs_deny` rejects it. On the phone the bookmark hook is unset, so this default is the current directory only. Tool bounds, separate from the CLI and the search UI: a file larger than 8MB is skipped, at most 40 hits in one file, at most 8 context lines.

`file_search` and `library_search` share the `AgentTool::FileSearch` bit. They do not share roots, hit shape, or a day filter. `file_search` does not read `transcripts.json` or reader jobs. `library_search` does not search bookmark folders.

### Pair grant

`allow_peer.search` is `off`, `metadata`, or `content`. Pairing leaves it off. `metadata` answers `POST /v1/search/library` with titles and excerpts. `content` also opens a library artifact through `GET /v1/search/artifacts/<id>/media` and `/text`. A file already inside a published folder opens with `vfs` read and does not need `content`. The route does not accept `where`, `roots`, or `transcribe`, and it does not call another peer.

`/v1/chat/typeahead-presets` and `/v1/chat/search-names` stay on this machine. A paired peer is not admitted to them, so a local bookmark is not a remote search root.

### Memory

A later turn does not keep the tool body. `library_search` and `file_search` each write one session item per hit, at most eight. `<aggregate>` is the `file_search` envelope and is not an item.

A hit on this device stores the filesystem path. A hit on a paired device stores `device` as that device id and `path` as the pull route, `GET /v1/search/artifacts/<id>/media`, or `/text` when only the text is open. That route is the get. The phone copy under `library-cache/<device>/` is `cache_path`. It is the file already downloaded, not the path to pull again. A metadata hit has no route and is not stored. The recent-turn line shows the path and, for a paired hit, the device id.

## Features

A root is either a Tanit profile or a plain media folder. A profile is recognized by `transcripts.json`, `reader/library.json`, or a `created/` directory.

| Kind | What matches | Text |
| --- | --- | --- |
| recording | Title, and `transcripts.json` when a transcript exists | `text_source` `transcript`. No text still matches the title (`has_text` false) unless `include_untranscribed` is false |
| reading | `reader/library.json` job, `spoken.md`, phone `source.md`, `page-N.md` | One hit per job. `artifact_id` is `draft/job`. `text_source` is `source`, `page`, `document`, `spoken`, or `transcript` |
| picture, video | File name under `created/`, `workspace/`, and `reader/` | Day and name. No transcript database is read |

Audio under `created/reader` is a reading. Other audio is a recording. Pictures and videos are classified by extension under `created/{camera,images,videos,screen-recordings}` and `workspace/`.

Query:

- `query` is a token AND over the title and any saved text. Empty lists by kind and day.
- `kind` is `any`, `recording`, `reading`, `picture`, or `video`.
- `day` is `today`, `yesterday`, or `YYYY-MM-DD`. `from` / `to` (`day_from` / `day_to` on the C++ query) are inclusive local dates. A single day and a range intersect.
- `limit` defaults to 20. The library clamps to 200. The agent tool clamps to 50.
- `transcribe=true` is reserved. The result sets `stats.transcribe` to `not_run` and does not write a transcript.
- Sort is newest chosen time, then title. After a paired device is merged in, the tool sorts that combined list the same way, so a newer hit from another device is not left at the end. The snippet is ASCII `...`, cut on a UTF-8 boundary.

Profile text:

- `transcripts.json` is keyed by URI: `{text, provider, words}`. Read whole, up to 32MB. Missing, too large, invalid JSON, and non-regular files are reported as warnings, not opened past the cap.
- `recording-variants.json` links `{child, parent, label}`. A voice version with no text of its own uses the parent take.
- `reader/library.json` draft `{id, title, jobs[{id, name, path, root, spoken}]}`. On the phone, `job.spoken` is a short preview sentence, not a file path. `job.root` is the published wav content URI. Desktop CLI writes `spoken.md`.
- A job with a safe draft id and job id reads `reader/<draft>/jobs/<job>/source.md` and every `page-N.md` (sorted by name) into one body. `page-N.vK.md` is an older revision and is skipped. The walk does not emit those files as a second hit. `spoken.md` outside `jobs/` stays its own reading. Loose audio under `created/reader` stays its own media hit.
- Picture-only and video-only queries skip `transcripts.json`, variants, and `library.json`.

Time. `when_ms` is the chosen instant. `modified_ms` is the file last-write. `time_source` is `created`, `captured`, `modified`, or `unknown`.

1. Job `created_ms` wins.
2. Else job `captured_ms`.
3. Else, on Windows, file creation when it is not newer than last write by more than 2 seconds. A backdated mtime stays the day. An edit today keeps yesterday's creation.
4. Else last write, `time_source` `modified`.
5. A content-URI transcript with no local file stays `when_ms` 0, `time_source` `unknown`.

Whitespace-only text is not `has_text`.

Scan budget. Depth 8. Each of `created/`, `workspace/`, and `reader/` gets its own budget of 4000 classified media or reader scripts of the requested kind. Non-media files do not count. Kind and the date window are applied before the text is loaded. `stats.scan_truncated` is the walk stopping early. `stats.limit_truncated` is the hit cap. Going past depth 8 sets `scan_truncated` without capping the rest of that tree.

Matching folds UTF-8 without linking utf8proc: combining marks are skipped, Latin-1 and Latin Extended-A fold to ASCII bases (`ß` to `ss`, `æ` to `ae`, `œ` to `oe`), Cyrillic uses a simple lowercase, and CJK code points stay and count as word characters. Punctuation, including CJK punctuation, breaks tokens. Snippet offsets map back to the original bytes. This is accent-insensitive for that Latin range. It is not a full Unicode casefold.

## Authorization

Metadata is untrusted. A path from JSON is opened only when `contained_regular` resolves it under the profile root, the target is a plain regular file, and the walk did not pass through a symlink or a Windows junction. Draft and job ids must be safe path components. Absolute paths and non-local `file://` URIs from a foreign profile are not opened.

The profile root itself is the scan root. Extra folders passed as tool `roots` are jailed with `llm_path_fs_deny`. There is no `library-peers.json`. Peers come only from `host::library_peers()`.

`where`:

- `here` (alias `local`) is this process's profile: `get_config_dir()` after the profile override. Role is `phone` on Android and `desktop` elsewhere. Device id is `local`.
- `peers` is the roots `host::library_peers()` already allows this process to read. An empty peer set returns ok with a note that no paired library is connected.
- `all` is both.
- `device` keeps roots whose device id or role matches.

Cancellation is checked between metadata batches and during the walk (`media::cli::yield_to_interrupt` / `cancel_requested` on the tool).

## Android

The phone agent compiles `packages/search.cpp/src/search/library.cpp` from `cmake/android-agent.cmake`. It does not compile `search_tools.cpp`. `library_search` lives in its own translation unit, `packages/llm.cpp/src/llm/tools/fs/library_search_tool.cpp`, which is in both the desktop and Android source groups of `packages/llm.cpp/cmake/host-sources.cmake`.

`where=here` on the phone is the phone profile (`files/tanit-profile` when the agent has set the profile override). The same tool on the desktop reads the desktop profile. The phone does not enumerate MediaStore. A public item that was never copied into the profile, and has no transcript, is not in the scan.

Chat. A `library_search` result carries `hits[].path`, not `output_path`. The phone transcript turns recording and reading hits into links that open the existing viewers:

- `ChatModels.kt` `takeLibraryHits` copies recording and reading paths into the tool result's files. Content URIs and images are left out.
- `viewerFiles()` keeps audio, markdown, text, code, PDF, and office paths.
- `ChatTranscript.kt` `TurnLibraryLink` draws the row. Audio opens `MediaViewerActivity`. Markdown, text, PDF, and office open their viewers through `ChatScreen.openRef` → `FileOpener.resolve`.
- `FileViewers.profileFile` and `FileOpener.fileInProfile` resolve a profile-relative path (`created/recordings/…`, `reader/<draft>/jobs/<job>/source.md`) against the profile root, then `workspace/`.
- The agent guideline in `packages/llm.cpp/src/llm/agent_context.cpp` tells the model to keep the path when it names a recording or a reading.

Pictures and videos already become picture and video cards from `output_path`. They are not drawn as library links.

## Components

Callers share one scan. The phone chat path is the only viewer. Desktop chat does not turn `hits[].path` into a chip.

```mermaid
flowchart LR
  subgraph callers [Callers]
    CLI["tanit-cli search library"]
    Agent["phone or desktop agent"]
  end
  subgraph llm [llm.cpp]
    Tool["library_search_tool"]
  end
  subgraph scan [search.cpp]
    Lib["search_library"]
    Host["host library_peers"]
  end
  subgraph profile [Profile on disk]
    Text["transcripts and variants"]
    Reader["reader library and pages"]
    Media["created, workspace, reader"]
  end
  subgraph chat [Android chat]
    Hits["takeLibraryHits"]
    Link["TurnLibraryLink"]
    Open["FileOpener"]
  end
  CLI --> Lib
  Agent --> Tool
  Tool --> Lib
  Tool --> Host
  Lib --> Host
  Lib --> Text
  Lib --> Reader
  Lib --> Media
  Tool --> Hits --> Link --> Open
```

`search/host.hpp` `LibraryPeer` is `{device, role, root}`. `set_library_peers` installs the host callback. `library_peers()` returns an empty list when the hook is unset. The scan never opens a socket and never calls VFS.

## Flow

`where=here` uses this process profile. `where=peers` uses only roots the host already allows. An empty root list is a successful empty result.

```mermaid
sequenceDiagram
  participant Agent
  participant Tool as library_search
  participant Host as library_peers
  participant Scan as search_library
  participant Disk as profile
  Agent->>Tool: query, kind, where, day
  alt here or all
    Tool->>Tool: config dir and jailed extra roots
  end
  alt peers or all
    Tool->>Host: library_peers
    Host-->>Tool: device, role, root
  end
  alt no roots
    Tool-->>Agent: ok, empty hits, note
  else scan
    Tool->>Scan: LibraryQuery and roots
    Scan->>Disk: metadata, then created workspace reader
    Disk-->>Scan: files that stay inside the root
    Scan-->>Tool: LibraryResult
    Tool-->>Agent: hits, stats, note
  end
```

On the phone, `ChatModels` copies recording and reading `hits[].path` onto the tool result. `ChatTranscript` draws a link. `FileOpener` opens the media viewer for audio and the markdown, text, PDF, or office viewer for a reading.

## Detail: one reading

A `library.json` job becomes one hit. Page files under that job are not a second hit. The spoken wav under `created/reader` still is.

```mermaid
flowchart TD
  Job["library.json job"]
  Transcript["transcript for job.spoken"]
  Document["job.path txt or md inside the profile"]
  Spoken["spoken.md inside the profile"]
  Source["source.md when draft id and job id are safe"]
  Pages["append page-N.md in name order"]
  Old["skip page-N.vK.md"]
  Hit["one hit, artifact_id draft/job"]
  Walk["walk does not emit those job files again"]
  Wav["wav under created/reader stays a separate hit"]
  Job --> Transcript
  Transcript -->|empty| Document
  Document -->|empty| Spoken
  Spoken -->|empty| Source
  Transcript -->|text| Hit
  Document -->|text| Hit
  Spoken -->|text| Hit
  Source --> Hit
  Job --> Pages
  Pages --> Old
  Pages --> Hit
  Job --> Walk
  Job --> Wav
```

`LibraryHit` fields the JSON emits: `artifact_id`, `kind`, `device`, `role`, `title`, `path`, `snippet`, `when_ms`, `modified_ms`, `time_source`, `day`, `has_text`, `text_source`. `LibraryResult` adds `ok`, `error`, `stats`, `note`.

## Involved files

Scan:

- `packages/search.cpp/src/search/library.hpp`
- `packages/search.cpp/src/search/library.cpp`
- `packages/search.cpp/src/search/host.hpp` — `LibraryPeer`, `set_library_peers`, `library_peers`
- `packages/search.cpp/src/search/host.cpp`

Bookmarks and file search:

- `packages/commons.cpp/src/settings/win/settings_store.hpp` — `BookmarkItem.searchable`, `load_bookmarks`
- `src/win/settings_store.hpp` — includes that header
- `src/search/search_host.cpp` — `set_load_search_folders` from searchable folder bookmarks
- `packages/search.cpp/src/search/search_presets.cpp` — `InputPolicy::FileSearch`
- `src/win/ui_next/ChatWebPanel_TypeaheadPresets.hpp` — typeahead folder presets
- `src/win/ui_next/CSearchView.cpp` — posts the same presets
- `packages/server.cpp/src/node-features/agent/node_chat.cpp` — Windows-only `/v1/chat/typeahead-presets` and `/v1/chat/search-names`
- `packages/llm.cpp/src/llm/tools/fs/FsTools.cpp` — `do_file_search`, `file_search_preset_inputs`

Agent and CLI:

- `packages/llm.cpp/src/llm/tools/fs/library_search_tool.cpp` — `do_library_search`, `make_library_search`
- `packages/llm.cpp/src/llm/path_tool_catalog.cpp` — registers the tool
- `packages/llm.cpp/src/llm/path_tool_executor.cpp` — dispatches `library_search`
- `packages/llm.cpp/src/llm/agent_tools.cpp` — `AgentTool::FileSearch` covers both `file_search` and `library_search`
- `packages/llm.cpp/src/llm/agent_context.cpp` — guideline, including keeping the path
- `packages/llm.cpp/cmake/host-sources.cmake` — desktop and Android groups
- `src/cli/pm_image_cmd_search.cpp` — `search library`
- `cmake/android-agent.cmake` — compiles `library.cpp` into the phone agent

Phone chat:

- `android/tanit/app/src/main/kotlin/com/polymech/pmimage/chat/ChatModels.kt`
- `android/tanit/app/src/main/kotlin/com/polymech/pmimage/chat/FileViewers.kt`
- `android/tanit/app/src/main/kotlin/com/polymech/pmimage/ui/FileOpener.kt`
- `android/tanit/app/src/main/kotlin/com/polymech/pmimage/ui/chat/ChatTranscript.kt`

Tests and the short descriptions elsewhere:

- `tests/orchestrator/test-search.mjs` — `npm run test:search` (needs `tanit-cli`)
- `packages/llm.cpp/tests/orchestrator/test-agent-memory.mjs` — `memory-artifacts` keeps the filesystem path, and for a paired hit the device id plus `GET /v1/search/artifacts/<id>/media`
- `android/tanit/app/src/androidTest/java/com/polymech/pmimage/LibrarySearchInstrumentedTest.kt` — `npm run test:android:library`
- `packages/search.cpp/README.md` — Library scan
- `docs/android/overview-android.md`
- `packages/server.cpp/docs/tanit-mesh-overview.md`

## Next

- `where=peers` still also scans filesystem roots from `host::library_peers()`. The mesh call is `POST /v1/search/library` on each paired device that shared an address. The phone dials the desktop, and the desktop dials each paired phone.
- Desktop chat still promotes `output_path` only (`src/win/ui_next/ChatWebPanel_Agent.cpp`, `ChatWebPanel_Media.cpp`). A `library_search` hit's `hits[].path` does not become a file chip and does not open the centre viewer.
- A reading and its generated audio are two hits. `source.md` and the wav under `created/reader` are not one artifact.
- Case folding covers the Latin range above and treats a CJK run as one token. A full Unicode casefold would need utf8proc, which this library does not link.
- The walk is a full directory pass with a per-tree cap. There is no metadata cache and no top-N heap.
- When Windows creation is newer than last write, the day falls back to mtime. Imports that only backdate mtime and leave creation in the future keep that behavior.
