# Library search

Filesystem scan of a Tanit profile for saved recordings, readings, and pictures or videos from a day. Namespace `media::search`. Entry point `search_library` in `search/library.cpp`. The agent tool is `library_search`.

This is not the semantic document index (`packages/llm.cpp` `search_query` / `search_detail`) and not a VFS listing. `pm-search-lib` does not link VFS. The scan does not transcribe.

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
- Sort is newest chosen time, then title. The snippet is ASCII `...`, cut on a UTF-8 boundary.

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

## Architecture

```text
tanit-cli  search library          phone / desktop agent
        |                                  |
        |                          library_search_tool.cpp
        |                             roots + LibraryQuery
        v                                  v
              search/library.cpp  search_library
                    |            |
                    |            +-- host::library_peers()   (peers only)
                    |
                    +-- transcripts.json, recording-variants.json
                    +-- reader/library.json, source.md, page-N.md, spoken.md
                    +-- walk created/, workspace/, reader/
```

`search/host.hpp` `LibraryPeer` is `{device, role, root}`. `set_library_peers` installs the host callback. `library_peers()` returns an empty list when the hook is unset. The scan never opens a socket and never calls VFS.

`LibraryHit` fields the JSON emits: `artifact_id`, `kind`, `device`, `role`, `title`, `path`, `snippet`, `when_ms`, `modified_ms`, `time_source`, `day`, `has_text`, `text_source`. `LibraryResult` adds `ok`, `error`, `stats`, `note`.

## Involved files

Scan:

- `packages/search.cpp/src/search/library.hpp`
- `packages/search.cpp/src/search/library.cpp`
- `packages/search.cpp/src/search/host.hpp` — `LibraryPeer`, `set_library_peers`, `library_peers`
- `packages/search.cpp/src/search/host.cpp`

Agent and CLI:

- `packages/llm.cpp/src/llm/tools/fs/library_search_tool.cpp` — `do_library_search`, `make_library_search`
- `packages/llm.cpp/src/llm/path_tool_catalog.cpp` — registers the tool
- `packages/llm.cpp/src/llm/path_tool_executor.cpp` — dispatches `library_search`
- `packages/llm.cpp/src/llm/agent_tools.cpp` — `AgentTool::FileSearch` covers `library_search`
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
- `android/tanit/app/src/androidTest/java/com/polymech/pmimage/LibrarySearchInstrumentedTest.kt` — `npm run test:android:library`
- `packages/search.cpp/README.md` — Library scan
- `docs/android/overview-android.md`
- `packages/server.cpp/docs/tanit-mesh-overview.md`

## Next

- Desktop chat still promotes `output_path` only (`src/win/ui_next/ChatWebPanel_Agent.cpp`, `ChatWebPanel_Media.cpp`). A `library_search` hit's `hits[].path` does not become a file chip and does not open the centre viewer.
- Peer search reads roots the host already mounted. Nothing runs the scan on the other device and returns hits.
- A reading and its generated audio are two hits. `source.md` and the wav under `created/reader` are not one artifact.
- Case folding covers the Latin range above and treats a CJK run as one token. A full Unicode casefold would need utf8proc, which this library does not link.
- The walk is a full directory pass with a per-tree cap. There is no metadata cache and no top-N heap.
- When Windows creation is newer than last write, the day falls back to mtime. Imports that only backdate mtime and leave creation in the future keep that behavior.
