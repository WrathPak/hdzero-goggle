#include "clip_sync.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <unistd.h>

#define CLIP_SYNC_PERIOD_US (2 * 1000 * 1000)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int clip_fd = -1;
static bool started = false;

static void *clip_sync_thread(void *arg) {
    (void)arg;
    for (;;) {
        usleep(CLIP_SYNC_PERIOD_US);
        // Hold the lock across fsync so the descriptor cannot be closed under it;
        // clip_sync_set waits at most one sync at the end of a clip.
        pthread_mutex_lock(&lock);
        if (clip_fd >= 0)
            fsync(clip_fd); // data and file size, the same inode the muxer writes
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

void clip_sync_set(const char *path) {
    // Opened without O_TRUNC and never written: only a handle on the same file.
    int const fd = path ? open(path, O_WRONLY | O_CLOEXEC) : -1;

    pthread_mutex_lock(&lock);
    int const old = clip_fd;
    clip_fd = fd;
    if (!started && fd >= 0) {
        pthread_t t;
        if (pthread_create(&t, NULL, clip_sync_thread, NULL) == 0) {
            pthread_detach(t);
            started = true;
        }
    }
    pthread_mutex_unlock(&lock);

    if (old >= 0)
        close(old);
}
