// See audio.h. Three 1024-frame buffers (21 ms each) cycle through audout; the thread mixes up to
// eight voices into each released buffer.
#include <malloc.h>
#include <string.h>
#include <switch.h>
#include "audio.h"
#include "core/sound.h"

static const char *NAMES[SND_COUNT] = {"SeSetNaviFocus", "SeBtnDecide", "SeDialogOpen", "SeBtnFocus",
                                       "SeFooterDecideBack", "SeKeyErrorCursor", "StartupSet"};
#define FRAMES 1024
#define NBUF 3
#define NVOICE 8
#define GAIN 0.8f

typedef struct { const int16_t *pcm; size_t frames, pos; } Voice;

static int16_t *g_snd[SND_COUNT];
static size_t g_len[SND_COUNT];
static Voice g_voice[NVOICE];
static Mutex g_lock;
static Thread g_thread;
static volatile bool g_run;
static int16_t *g_buf[NBUF];
static AudioOutBuffer g_out[NBUF];
static bool g_ok;

static void mix(int16_t *dst) {
    static int32_t acc[FRAMES * 2];
    memset(acc, 0, sizeof acc);
    mutexLock(&g_lock);
    for (int v = 0; v < NVOICE; v++) {
        Voice *vo = &g_voice[v];
        if (!vo->pcm) continue;
        size_t n = vo->frames - vo->pos < FRAMES ? vo->frames - vo->pos : FRAMES;
        const int16_t *s = vo->pcm + 2 * vo->pos;
        for (size_t i = 0; i < 2 * n; i++) acc[i] += s[i];
        vo->pos += n;
        if (vo->pos >= vo->frames) vo->pcm = NULL;
    }
    mutexUnlock(&g_lock);
    for (int i = 0; i < FRAMES * 2; i++) {
        int32_t x = (int32_t)(acc[i] * GAIN);
        dst[i] = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
    }
}

static void thread_main(void *arg) {
    (void)arg;
    while (g_run) {
        AudioOutBuffer *rel = NULL;
        u32 count = 0;
        if (R_FAILED(audoutWaitPlayFinish(&rel, &count, 100000000ULL)) || !rel) continue;
        mix(rel->buffer);
        audoutAppendAudioOutBuffer(rel);
    }
}

bool audio_init(const uint8_t *bfsar, size_t n) {
    int found = 0;
    for (int i = 0; i < SND_COUNT; i++) found += snd_decode48(bfsar, n, NAMES[i], &g_snd[i], &g_len[i]);
    if (!found) return false;
    if (R_FAILED(audoutInitialize())) return false;
    if (R_FAILED(audoutStartAudioOut())) { audoutExit(); return false; }
    mutexInit(&g_lock);
    size_t size = FRAMES * 2 * sizeof(int16_t);                    // 4096: already 0x1000-aligned
    for (int i = 0; i < NBUF; i++) {
        g_buf[i] = memalign(0x1000, size);
        memset(g_buf[i], 0, size);
        g_out[i] = (AudioOutBuffer){.buffer = g_buf[i], .buffer_size = size, .data_size = size, .data_offset = 0};
        audoutAppendAudioOutBuffer(&g_out[i]);
    }
    g_run = true;
    if (R_FAILED(threadCreate(&g_thread, thread_main, NULL, NULL, 0x4000, 0x2b, -2)) || R_FAILED(threadStart(&g_thread))) {
        g_run = false;
        audoutStopAudioOut(); audoutExit();
        return false;
    }
    g_ok = true;
    return true;
}

void audio_play(Sound s) {
    if (!g_ok || !g_snd[s]) return;
    mutexLock(&g_lock);
    int slot = 0;
    for (int v = 0; v < NVOICE; v++) if (!g_voice[v].pcm) { slot = v; break; }
    g_voice[slot] = (Voice){g_snd[s], g_len[s], 0};
    mutexUnlock(&g_lock);
}

void audio_exit(void) {
    if (g_ok) {
        g_run = false;
        threadWaitForExit(&g_thread);
        threadClose(&g_thread);
        audoutStopAudioOut();
        audoutExit();
        for (int i = 0; i < NBUF; i++) free(g_buf[i]);
        g_ok = false;
    }
    for (int i = 0; i < SND_COUNT; i++) { free(g_snd[i]); g_snd[i] = NULL; }
}
