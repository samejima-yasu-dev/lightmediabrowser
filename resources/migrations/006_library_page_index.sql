CREATE INDEX IF NOT EXISTS idx_videos_library_page
ON videos(file_name COLLATE NOCASE, file_name);
