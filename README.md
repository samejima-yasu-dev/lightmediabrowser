# LightMediaBrowser

[English](README.md) | [日本語](README.jp.md)

**Bring videos from folders and drives into one local library you can browse, search, and organize — without moving or modifying the original files.**

<img width="1600" alt="LightMediaBrowser showing a 10,000-video library" src="benchmarks/images/lightmediabrowser-benchmark.png" />

LightMediaBrowser is a local video library manager. It scans folders you choose, builds a searchable catalog, and helps you find videos with thumbnails, filters, and tags. Your media stays on your drives; the library database and thumbnail cache are stored separately.

LightMediaBrowser does not upload videos or require an online account. It does not include a video player; videos open with the default player configured by your operating system.

### Quick Tour

This demo uses synthetic sample videos to show scanning, thumbnail browsing, video details, and tag filtering.

![LightMediaBrowser quick tour using synthetic sample videos](assets/lightmediabrowser-quick-tour.gif)

> **Status: 0.0.29**
>
> The core workflow is usable and the application is under active development. Features and internal architecture may change.

---

## What You Can Do

### Build a Local Video Library

* Add and manage multiple folders. Scanning is recursive and runs in the background.
* Folder changes and additional scan requests are disabled while a scan is running.
* Browse videos in a thumbnail-based library. Entries load incrementally instead of loading the entire collection at once.
* Supported file extensions: `.mp4`, `.mkv`, `.avi`, `.mov`, `.webm`, `.m4v`, `.ts`, `.mpeg`, `.mpg`, `.wmv`, `.flv`, and `.m2ts`.
* Original video files are never moved, renamed, or modified by the application.

### Browse and Preview

* Thumbnails are generated on demand for videos in the visible list and cached for later browsing.
* Select a video to load its media details in the background and see three scene previews sampled across its duration.
* Generate missing thumbnails for the whole library from the toolbar. Progress and cancellation are available while the application remains usable.
* Bulk thumbnail generation uses up to two workers and skips valid cached thumbnails. The **Thumbnail Threads: Limited / Unlimited** setting applies to other thumbnail jobs, not the bulk queue.
* Choose between Dark, Light, Ocean, and Warm themes; your selection is saved for the next launch.

### Search, Filter, and Organize

* Search by filename and imported per-video notes.
* Filter by tag, favorite status, minimum number of times opened, or files with the same filename or file size.
* Sort by modification time, filename, file size, or number of times opened.
* Create tag categories and tags that fit your collection. Right-click an empty area of the tag list to create a category, then right-click it to add tags. Right-click a video and choose **Assign Tags...** to select them.
* A video can have several tags. Click a tag to find matching videos and see assigned tags in the video's details.
* Mark videos as favorites. The open count increases when you ask LightMediaBrowser to open an existing video; it does not confirm that the external player started or that playback completed.

Files with a matching name or size are only candidates; these matches do not prove that the video contents are identical.

Categories and tag definitions are stored separately from video-to-tag assignments in SQLite, so tags can be reused across videos. Clicking a tag filters by its assignments, and the details pane reads those assignments to show the video's tags. In **Assign Tags...**, the selected set replaces that video's previous tag assignments.

#### Tag Data and Notes

Use the **Tag Data** toolbar menu to export or import tag categories, video tag assignments, and notes as JSON. Imports add missing categories and tags, then replace notes and tag assignments for videos whose file paths match exactly. Videos without an exact path match are skipped.

Notes appear in the selected video's details and can be edited with **Edit Note...**. They can also be transferred through Tag Data. Imports replace notes and tag assignments only for videos whose file paths match exactly; unmatched videos are skipped. Exported data can contain local file paths and notes; keep each video's `path` unchanged when editing. The JSON format contains `categories` with `name` and `tags` entries, and `videos` with `path`, `fileName`, `fileSize`, `note`, and `tags` objects containing `category` and `name`.

### Video Details and Playback

Selecting a video shows its path, duration, resolution, container format, video and audio codecs, file size, modification time, favorite status, open count, and assigned tags. Media details are read with `ffprobe` and cached in the local database.

When you open a video, LightMediaBrowser asks your operating system to launch its default application for that file type. Choose your preferred player in your operating system's settings.

### Keyboard Shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+F` | Focus the search field |
| `F5` | Scan all registered folders |
| `Left` / `Right` | Move to the previous or next video |
| `Space` | Open the selected video |
| `Esc` | Exit maximized or fullscreen mode |

---

## Performance Snapshot

The following measurements were recorded on 2026-12-11 with LightMediaBrowser 0.0.21 (Release), Qt 6.10.2, and SQLite 3.46.1 on Ubuntu 26.04 / Linux 7.0.0-44, an AMD Ryzen 7 7735HS (16 logical CPUs), and 31.6 GB RAM.

| Videos in database | Rows added in this step | Batch insert | Filename search (1 match) | Search count | Unfiltered 100-item database page |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | 100 | 0.812 ms | 0.075 ms | 0.038 ms | 0.106 ms |
| 1,000 | 900 | 5.245 ms | 0.167 ms | 0.130 ms | 0.112 ms |
| 10,000 | 9,000 | 83.256 ms | 1.041 ms | 1.011 ms | 0.111 ms |
| 100,000 | 90,000 | 776.167 ms | 14.418 ms | 14.356 ms | 0.103 ms |
| 1,000,000 | 900,000 | 8,551.260 ms | 143.483 ms | 142.035 ms | 0.110 ms |

The folder scanner found all 1,000,000 paths in 9.04 seconds. At that scale, an unfiltered 100-item database page took 0.110 ms and a filename search with one match took 143.483 ms. Search, count, and page results are medians of 21 calls after a warm-up; each batch insert is one transaction.

These are historical measurements for version 0.0.21 with schema version 6. At the time, the default filename-order index improved an unfiltered page from 774.754 ms to 0.110 ms, while filename substring searches still scanned rows.

The FTS5 trigram search implementation was measured in Release on the same environment and one-million-video dataset. Searches with terms of at least three Unicode code points use the index to find candidates, then recheck the existing substring condition.

| Videos in database | Filename search (1 match) | Search count |
| ---: | ---: | ---: |
| 1,000,000 | 2.030 ms | 2.213 ms |

Compared with the historical results of about 143 ms / 142 ms, search was about 71 times faster and count about 64 times faster. The tradeoff is a 26.38-second batch insert for the final 900,000 videos, compared with 8.55 seconds in the earlier measurement, and about 81 MiB of additional index storage for one million videos. Current releases build a missing index in a background worker after the window opens. The status bar reports build completion or fallback; searches continue to work with the original implementation until indexing is activated. If FTS5 trigram is unavailable, or the search term is shorter than three Unicode code points, the application falls back to the original search.

| Startup scenario | Window visible | Peak process RSS |
| --- | ---: | ---: |
| First launch with a new, empty database | 170 ms | 148 MiB |
| Empty database relaunch (5 runs, median) | 172 ms | 146 MiB median |
| 1,000,000-video database (5 runs, median) | 182 ms | 161 MiB median; 172 MiB maximum |

Startup is measured until the window appears under X11/XWayland. RSS is the Linux process high-water mark, read two seconds later; child processes such as FFmpeg are excluded. The dataset uses one-second 640x360 sample videos, hard-linked under 1,000,000 unique filenames in 10,000 directories. It tests file enumeration and database scale, not 1,000,000 distinct videos or thumbnail decoding. Results are specific to this setup and query pattern, not performance guarantees for other hardware or libraries.

See [the benchmark guide](benchmarks/README.md) for the full methodology and reproduction steps. Generated media and per-run databases stay under the ignored `benchmarks/generated/` directory.

## Local Data and Safe Scanning

The library is stored in a local SQLite database. Application preferences are stored separately using Qt's settings system.

The **Thumbnail Threads: Limited / Unlimited** toolbar setting controls parallel thumbnail jobs other than bulk generation. The limit is enabled by default to reduce CPU load, and the preference is restored on the next launch. Bulk generation remains capped at two workers in either setting.

On Linux, the default locations are:

```text
~/.local/share/LightMediaBrowser/database.sqlite
~/.config/LightMediaBrowser/LightMediaBrowser.conf
```

Application diagnostics are written to `lightmediabrowser.log` in Qt's application-data location, with 5 MB rotation and three backups. The log is kept locally and does not contain media payloads or database records.

At startup, LightMediaBrowser checks for `ffmpeg` and `ffprobe`. If either is missing, it shows a status-bar hint with platform-specific installation guidance. `ffmpeg` is used for thumbnail generation; `ffprobe` is used to read media details.

The SQLite schema migrates automatically within the supported version range. If a database was created by a newer unsupported version, the application leaves it unopened and reports an error rather than modifying it.

When a large existing library needs its search index built, a progress dialog shows how many videos have been indexed. The index build is synchronous and cannot be canceled; the application window becomes available when it finishes.

### Missing or Moved Files

Removing a folder from the library removes its video records only when those files are no longer covered by another registered folder. It never deletes the original media.

After a complete scan, records and cached thumbnails for files no longer found in available registered folders are removed. If any part of the scan is unavailable or unreadable, missing-file cleanup is skipped. If a registered folder itself is unavailable, its records and thumbnails are kept, so a temporarily disconnected drive does not erase its library entries.

---

## Project Status

**Current version: 0.0.29.** LightMediaBrowser is in early development; features, UI, database schema, and internal architecture may change.

```text
Add folder
    ↓
Scan videos
    ↓
Generate thumbnails
    ↓
Browse library
    ↓
Search / Filter
    ↓
Tag / Organize
    ↓
Open with the operating system's default player
```

Feedback and bug reports are welcome. LightMediaBrowser focuses on managing and browsing local videos; it is not a video player, editor, converter, streaming server, or cloud media service.

---

## Tech Stack

* **Language:** C++20
* **Framework:** Qt 6

  * Qt Core
  * Qt GUI
  * Qt Widgets
  * Qt SQL
  * Qt Concurrent
  * Qt Network
* **Database:** SQLite 3
* **Build system:** CMake 3.21+
* **Media processing:** FFmpeg command-line tools (`ffmpeg` and `ffprobe`)

---

## Requirements

To build and run LightMediaBrowser, you need:

* CMake 3.21 or later
* A C++20-compatible compiler such as GCC or Clang
* Qt 6 development packages, including Qt SQL and the QSQLITE driver
* `ffmpeg` and `ffprobe` command-line tools at runtime

### Ubuntu / Debian

```bash
sudo apt update

sudo apt install \
  build-essential \
  cmake \
  qt6-base-dev \
  ffmpeg
```

---

## Windows, macOS, and Linux Downloads

Download these packages from a GitHub Release created from a `v*` tag:

* **Windows 10 or later (x64):** `LightMediaBrowser-windows-x64.zip`
* **macOS 12 Monterey or later (Apple Silicon):** `LightMediaBrowser-macos-arm64.dmg`
* **macOS 12 Monterey or later (Intel):** `LightMediaBrowser-macos-x86_64.dmg`
* **Linux (x86_64):** AppImage

Builds created for regular pushes and pull requests are available as temporary artifacts from the corresponding GitHub Actions run.

The Windows and macOS packages include the Qt runtime and QSQLITE driver. To keep package sizes smaller, they do not include `ffmpeg` or `ffprobe`; install both separately and make them available on `PATH`. On macOS, you can install them with Homebrew:

```bash
brew install ffmpeg
```

After installation, verify that `ffmpeg -version` and `ffprobe -version` work. On Windows, install FFmpeg, add the directory containing its executables to `PATH`, and restart the application. macOS apps launched from Finder may not inherit Homebrew's `PATH`; to use Homebrew FFmpeg, launch the app from Terminal with:

```sh
PATH="$(brew --prefix)/bin:$PATH" \
  "/Applications/LightMediaBrowser.app/Contents/MacOS/LightMediaBrowser"
```

The packages include an installation guide as `README.md`. They are not code-signed or notarized. Windows SmartScreen or macOS Gatekeeper may show a warning the first time you launch the application.

---

## Build

Clone the repository:

```bash
git clone https://github.com/samejima-yasu-dev/lightmediabrowser.git
cd lightmediabrowser
```

Configure the project:

```bash
cmake -S . -B build
```

Build:

```bash
cmake --build build -j$(nproc)
```

Run the test suite:

```bash
ctest --test-dir build --output-on-failure
```

Run:

```bash
./build/lightmediabrowser
```

Thumbnail generation and video metadata retrieval require `ffmpeg` and `ffprobe` to be available at runtime.

On Windows, build with:

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel
```

To build on macOS with a minimum deployment target of macOS 12:

```bash
cmake -S . -B build -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build build --parallel
```

---

## Project Structure

```text
lightmediabrowser/
├── CMakeLists.txt
├── resources/
│   ├── migrations/
│   └── resources.qrc
├── benchmarks/
│   ├── DatabaseBenchmark.cpp
│   ├── generate_dataset.py
│   └── run_benchmark.py
├── src/
│   ├── database/
│   ├── domain/
│   ├── media/
│   ├── scanner/
│   ├── ui/
│   └── main.cpp
├── README.md
└── README.jp.md
```

### Main Components

| Directory    | Description                                   |
| ------------ | --------------------------------------------- |
| `database/`  | SQLite database access and operations         |
| `domain/`    | Domain models such as video data              |
| `media/`     | Thumbnail generation and media processing     |
| `scanner/`   | Local media file scanning                     |
| `ui/`        | Qt Widgets user interface                     |
| `resources/` | Application resources and database migrations |

---

---

## Roadmap

Possible future improvements include:

* Better handling of moved and deleted files
* More flexible tag management
* Library maintenance tools
* Improved cross-platform packaging
* Additional filtering and organization features

The roadmap may change as the 0.0.x series develops.

---

## Troubleshooting

### FFmpeg or FFprobe is missing

Thumbnail generation requires `ffmpeg`, and media details require `ffprobe`.
Verify them from a terminal or Command Prompt:

```text
ffmpeg -version
ffprobe -version
```

If either command is unavailable, install FFmpeg and add the directory containing
the executables to `PATH`. Restart LightMediaBrowser after changing `PATH`.

macOS applications launched from Finder may not inherit a Homebrew `PATH`.
Launch from Terminal with `PATH="$(brew --prefix)/bin:$PATH"` when needed.

### A video does not open

LightMediaBrowser does not include a player. Configure an application for the
file type in your operating system's settings, then try opening the video again.
The open count is updated only after the request is passed to the operating system;
it does not verify that playback started or completed.

### The database cannot be opened or is rejected

LightMediaBrowser reports database errors in a dialog. The application does not
automatically modify a database created by an unsupported newer schema version.
Do not copy or delete the database while the application is running.

### Diagnostic logs

Diagnostics are written to `lightmediabrowser.log` in Qt's application-data
location. On Linux the file is normally under:

```text
~/.local/share/LightMediaBrowser/lightmediabrowser.log
```

The log rotates at 5 MB and keeps three backups. It does not contain media
payloads or database records.

---

## Contributing

Bug reports, suggestions, and feedback are welcome. When reporting an issue, please include as much of the following information as possible:

* Steps to reproduce
* Expected and actual results
* Operating system
* Relevant application or console output

---

## License

The application is licensed under the MIT License; see [LICENSE](LICENSE) for details.

The application uses Qt, SQLite, and FFmpeg, which are subject to their respective license terms. Release AppImages include available copyright notices from the bundled Qt, SQLite, and FFmpeg packages under `usr/share/doc/lightmediabrowser/third-party/`. Before redistributing, review the bundled components and their license terms. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for the dependency and packaging scope.
