# Performance benchmark

This Linux benchmark records real LightMediaBrowser folder scanning, SQLite API timings, visible-window startup, and the main application process's peak RSS. It writes generated files only under `benchmarks/generated/`, which is ignored by Git.

## Requirements

- CMake and the normal Qt 6 build dependencies
- Python 3
- `ffmpeg` and `ffprobe`
- An X11 or XWayland display and `xwininfo`
- ImageMagick `import` only when capturing a screenshot

## Build and run

From the repository root:

```bash
cmake -S . -B build/performance-release \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF \
  -DBUILD_BENCHMARKS=ON
cmake --build build/performance-release \
  --target lightmediabrowser lightmediabrowser_database_benchmark \
  --parallel

python3 -m benchmarks.run_benchmark \
  --app build/performance-release/lightmediabrowser \
  --database-benchmark build/performance-release/lightmediabrowser_database_benchmark \
  --dataset-dir benchmarks/generated/million \
  --counts 100,1000,10000,100000,1000000 \
  --screenshot-path benchmarks/images/lightmediabrowser-benchmark.png
```

The runner creates a one-second 640x360 MP4 from the application icon, then hard-links unique names in directories of 100 files. To support filesystems that limit the number of hard links to one inode, larger datasets use byte-identical sample files with at most 60,000 video paths per sample. If the selected dataset directory already exists, the runner validates its requested file count and hard-link layout and refuses to replace or clean it. Use a new `--dataset-dir` for each dataset size; the default `benchmarks/generated/` is kept separate from the million-video example above.

Each run gets unique `XDG_DATA_HOME`, `XDG_CONFIG_HOME`, and `XDG_CACHE_HOME` directories under that run's directory. The database benchmark refuses to open if the target database, WAL, or shared-memory file already exists. The app is launched once against a newly created empty database, five more times against that empty database, and five times against the new populated benchmark database. These runs do not use the normal application data or settings directories.

## What is measured

- **Scan:** one elapsed-time measurement from the application's `MediaScanner` over all generated paths.
- **Database insertion:** transactional batches through `Database::upsertVideos`, matching each requested count (for example 100, then 900, 9,000, 90,000, and 900,000 records).
- **Filename search and count:** the actual `Database::searchVideosLight` and `Database::countVideosLight` methods at each requested row count. Each query matches one unique filename. The application synchronously creates its persistent FTS5 trigram index from existing videos when opening a database and keeps it in sync with added or renamed filenames, note edits, and deletions. Terms with at least three Unicode code points use the index to find candidates, then retain the existing `LIKE` predicate to preserve literal substring behavior. Shorter terms and SQLite drivers without trigram support use the original scan. After one warm-up, the reported value is the median of 21 calls.
- **FTS5 trigram comparison:** when the active SQLite driver supports FTS5 trigram tokenization, the benchmark also builds a separate comparison table in its isolated database, indexes each new batch, and compares direct indexed search/count medians with the baseline. It verifies that the unique filename result matches the baseline. The report records support status, per-batch comparison-index time, and query timings; unsupported drivers report the reason and still run the application benchmark. This separate comparison table is not part of the application's schema and does not test short queries or all Unicode/search edge cases.
- **Library page:** the median time to retrieve and materialize an unfiltered page of up to 100 rows using the schema-v6 filename-order index, after one warm-up and 21 measured calls.
- **Startup:** time from immediately before process creation to its window becoming visible, so process creation time is included. The runner forces Qt's `xcb` platform so `xwininfo` can observe the window. It reports the first empty-database launch and five relaunch trials for empty and populated databases.
- **Memory:** Linux `VmHWM` (peak RSS) read two seconds after the window becomes visible. It covers the app process, not child processes such as FFmpeg. The OS page cache is not cleared; the populated-database trials share one generated app-data directory, so thumbnail caches can warm between launches.

Each run writes a JSON report, including detected CPU/OS, Qt and SQLite versions, and CMake build type, to a unique folder under `benchmarks/generated/runs/`. The folder also contains the isolated database and application logs.

## Limits

All generated paths are hard links to byte-identical copies of the same MP4 content. A million-file dataset has 10,000 directories and a small set of sample files, each with at most 60,000 video paths. This tests directory enumeration and row-count scaling, not distinct media contents, video decoding, varied codec metadata, or sustained thumbnail generation. Search uses one unique filename substring of at least three Unicode code points; it does not measure short terms or every filter combination. Results depend on the machine, build, storage, display server, and cache state and should not be treated as cross-platform guarantees.
