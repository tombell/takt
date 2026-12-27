#include <AudioToolbox/AudioToolbox.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define TAKT_RING_FRAMES 8192u
#define TAKT_RING_MASK (TAKT_RING_FRAMES - 1u)
#define TAKT_AQ_BUFFERS 3u
#define TAKT_AQ_FRAMES 256u

typedef struct {
    AudioQueueRef queue;
    AudioQueueBufferRef buffers[TAKT_AQ_BUFFERS];
    float ring[TAKT_RING_FRAMES * 2u];
    _Atomic uint64_t read_pos;
    _Atomic uint64_t write_pos;
    _Atomic int active;
} TaktAudioState;

static TaktAudioState g_audio;

static void takt_aq_callback(void *user_data, AudioQueueRef aq, AudioQueueBufferRef buf) {
    TaktAudioState *st = (TaktAudioState *)user_data;
    float *out = (float *)buf->mAudioData;
    const uint32_t frames = TAKT_AQ_FRAMES;

    if (!atomic_load_explicit(&st->active, memory_order_acquire)) {
        memset(out, 0, frames * 2u * sizeof(float));
        buf->mAudioDataByteSize = frames * 2u * sizeof(float);
        AudioQueueEnqueueBuffer(aq, buf, 0, NULL);
        return;
    }

    uint64_t r = atomic_load_explicit(&st->read_pos, memory_order_relaxed);
    uint64_t w = atomic_load_explicit(&st->write_pos, memory_order_acquire);
    uint64_t avail = w - r;
    uint32_t to_copy = (avail < (uint64_t)frames) ? (uint32_t)avail : frames;

    for (uint32_t i = 0; i < to_copy; i++) {
        uint64_t idx = (r + i) & TAKT_RING_MASK;
        out[i * 2u] = st->ring[idx * 2u];
        out[i * 2u + 1u] = st->ring[idx * 2u + 1u];
    }
    if (to_copy < frames) {
        memset(out + to_copy * 2u, 0, (frames - to_copy) * 2u * sizeof(float));
    }

    atomic_store_explicit(&st->read_pos, r + to_copy, memory_order_release);
    buf->mAudioDataByteSize = frames * 2u * sizeof(float);
    AudioQueueEnqueueBuffer(aq, buf, 0, NULL);
}

int32_t takt_audio_open(uint32_t sample_rate, uint8_t channels) {
    if (atomic_load_explicit(&g_audio.active, memory_order_acquire)) {
        return 0;
    }
    memset(&g_audio, 0, sizeof(g_audio));
    atomic_store_explicit(&g_audio.read_pos, 0, memory_order_relaxed);
    atomic_store_explicit(&g_audio.write_pos, 0, memory_order_relaxed);

    AudioStreamBasicDescription fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.mSampleRate = (Float64)(sample_rate > 0 ? sample_rate : 44100u);
    fmt.mFormatID = kAudioFormatLinearPCM;
    fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    fmt.mFramesPerPacket = 1;
    fmt.mChannelsPerFrame = (channels == 1 || channels == 2) ? (UInt32)channels : 2u;
    fmt.mBitsPerChannel = 32;
    fmt.mBytesPerFrame = fmt.mChannelsPerFrame * sizeof(float);
    fmt.mBytesPerPacket = fmt.mBytesPerFrame;

    OSStatus err = AudioQueueNewOutput(&fmt, takt_aq_callback, &g_audio, NULL, NULL, 0, &g_audio.queue);
    if (err != noErr || g_audio.queue == NULL) {
        return (int32_t)err;
    }

    const UInt32 byte_size = TAKT_AQ_FRAMES * 2u * sizeof(float);
    atomic_store_explicit(&g_audio.active, 1, memory_order_release);

    for (uint32_t i = 0; i < TAKT_AQ_BUFFERS; i++) {
        err = AudioQueueAllocateBuffer(g_audio.queue, byte_size, &g_audio.buffers[i]);
        if (err != noErr) {
            atomic_store_explicit(&g_audio.active, 0, memory_order_release);
            AudioQueueDispose(g_audio.queue, true);
            g_audio.queue = NULL;
            return (int32_t)err;
        }
        memset(g_audio.buffers[i]->mAudioData, 0, byte_size);
        g_audio.buffers[i]->mAudioDataByteSize = byte_size;
        AudioQueueEnqueueBuffer(g_audio.queue, g_audio.buffers[i], 0, NULL);
    }

    err = AudioQueueStart(g_audio.queue, NULL);
    if (err != noErr) {
        atomic_store_explicit(&g_audio.active, 0, memory_order_release);
        AudioQueueDispose(g_audio.queue, true);
        g_audio.queue = NULL;
        return (int32_t)err;
    }
    return 0;
}

uint64_t takt_audio_write(const float *samples, size_t sample_count) {
    if (!atomic_load_explicit(&g_audio.active, memory_order_acquire) || samples == NULL) {
        return 0;
    }
    uint64_t in_frames = (uint64_t)(sample_count / 2u);
    if (in_frames == 0) {
        return 0;
    }
    uint64_t w = atomic_load_explicit(&g_audio.write_pos, memory_order_relaxed);
    uint64_t r = atomic_load_explicit(&g_audio.read_pos, memory_order_acquire);
    uint64_t used = w - r;
    if (used >= TAKT_RING_FRAMES) {
        return 0;
    }
    uint64_t space = TAKT_RING_FRAMES - used;
    uint64_t n = (in_frames < space) ? in_frames : space;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t idx = (w + i) & TAKT_RING_MASK;
        g_audio.ring[idx * 2u] = samples[i * 2u];
        g_audio.ring[idx * 2u + 1u] = samples[i * 2u + 1u];
    }
    atomic_store_explicit(&g_audio.write_pos, w + n, memory_order_release);
    return n;
}

uint64_t takt_audio_buffered(void) {
    if (!atomic_load_explicit(&g_audio.active, memory_order_acquire)) {
        return 0;
    }
    uint64_t w = atomic_load_explicit(&g_audio.write_pos, memory_order_relaxed);
    uint64_t r = atomic_load_explicit(&g_audio.read_pos, memory_order_acquire);
    return w - r;
}

void takt_audio_close(void) {
    if (!atomic_load_explicit(&g_audio.active, memory_order_acquire)) {
        return;
    }
    atomic_store_explicit(&g_audio.active, 0, memory_order_release);
    if (g_audio.queue != NULL) {
        AudioQueueStop(g_audio.queue, true);
        AudioQueueDispose(g_audio.queue, true);
        g_audio.queue = NULL;
    }
}
