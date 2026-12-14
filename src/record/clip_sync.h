#pragma once

// Pushes the clip being recorded out to the SD card every couple of seconds.
// Without it, written video can sit in memory for up to 30 s, and on a FAT card
// the file's size in the directory may not be updated at all until the clip is
// closed - so a power cut could leave an empty file. The work runs on its own
// thread so a slow card never holds up the encoder.

// Starts syncing path (the clip just opened), or stops with NULL.
void clip_sync_set(const char *path);
