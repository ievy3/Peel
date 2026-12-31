// SPDX-License-Identifier: GPL-3.0-or-later
// A ring buffer with the behaviour of an ALSA playback handle. AAudio's callback empties it.
#include <aaudio/AAudio.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <vector>
#include "alsa/asoundlib.h"

struct _snd_pcm {
    std::mutex mx;
    std::condition_variable cv;
    AAudioStream *stream = nullptr;
    std::vector<int16_t> ring;
    size_t size = 8160, read = 0, fill = 0, start = 1, period = 480;
    enum { Prepared, Running, Underrun, Stopped } state = Prepared;
    bool lost = false; // the output went away, such as unplugged headphones
    std::chrono::steady_clock::time_point tried{};
    std::mutex device;    // guards stream and playing. Taken before mx, and never by a callback
    bool playing = false; // a started stream keeps the phone awake, even when it plays silence
    std::atomic<int> burst{480};
};
static std::atomic<bool> hidden{false}; // no window of the app is visible
static std::mutex handles_mx;
static std::vector<_snd_pcm *> handles;

static aaudio_data_callback_result_t pull(AAudioStream *, void *user, void *out, int32_t frames) {
    auto &p = *static_cast<_snd_pcm *>(user);
    auto *dst = static_cast<int16_t *>(out);
    size_t want = size_t(frames), n = 0;
    {
        std::lock_guard l(p.mx);
        if (p.state == _snd_pcm::Running) {
            n = std::min(want, p.fill);
            for (size_t done = 0; done < n;) {
                size_t part = std::min(n - done, p.size - p.read);
                memcpy(dst + 2 * done, &p.ring[2 * p.read], part * 4);
                p.read = (p.read + part) % p.size;
                done += part;
            }
            p.fill -= n;
            if (n < want) p.state = _snd_pcm::Underrun;
        }
    }
    p.cv.notify_all();
    memset(dst + 2 * n, 0, (want - n) * 4);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
static void failed(AAudioStream *, void *user, aaudio_result_t) {
    auto &p = *static_cast<_snd_pcm *>(user);
    std::lock_guard l(p.mx);
    p.lost = true;
}
static bool openStream(_snd_pcm *p) {
    AAudioStreamBuilder *b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, 48000);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setDataCallback(b, pull, p);
    AAudioStreamBuilder_setErrorCallback(b, failed, p);
    auto r = AAudioStreamBuilder_openStream(b, &p->stream);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) { p->stream = nullptr; return false; }
    // Two bursts keep the callback from running late without adding much delay.
    p->burst = std::max(480, AAudioStream_getFramesPerBurst(p->stream));
    AAudioStream_setBufferSizeInFrames(p->stream, 2 * AAudioStream_getFramesPerBurst(p->stream));
    return true;
}
// The stream runs only while there is something to play and somebody to hear it.
static void update(_snd_pcm *p) {
    std::lock_guard d(p->device);
    if (!p->stream) return;
    bool run, rest;
    { std::lock_guard l(p->mx); run = p->state == _snd_pcm::Running; rest = p->state == _snd_pcm::Stopped; }
    if (run && !hidden && !p->playing) {
        p->playing = AAudioStream_requestStart(p->stream) == AAUDIO_OK;
        if (!p->playing) { std::lock_guard l(p->mx); p->lost = true; }
    } else if (p->playing && (rest || hidden)) {
        AAudioStream_requestPause(p->stream);
        p->playing = false;
    }
}
void audio_shown(bool shown) {
    std::lock_guard l(handles_mx);
    hidden = !shown;
    for (auto *p : handles) { update(p); p->cv.notify_all(); }
}
static void reopen(_snd_pcm *p) {
    std::unique_lock d(p->device);
    AAudioStream *old = nullptr;
    {
        std::lock_guard l(p->mx);
        const auto now = std::chrono::steady_clock::now();
        if (!p->lost || now - p->tried < std::chrono::milliseconds(300)) return;
        p->tried = now;
        p->lost = false;
        old = p->stream;
        p->stream = nullptr;
    }
    p->playing = false;
    if (old) AAudioStream_close(old);
    if (!openStream(p)) { std::lock_guard l(p->mx); p->lost = true; }
    d.unlock();
    update(p);
}

extern "C" {
int snd_pcm_open(snd_pcm_t **out, const char *, int, int) {
    auto *p = new _snd_pcm;
    p->ring.resize(p->size * 2);
    if (!openStream(p)) { delete p; return -ENODEV; }
    { std::lock_guard l(handles_mx); handles.push_back(p); }
    *out = p;
    return 0;
}
int snd_pcm_close(snd_pcm_t *p) {
    { std::lock_guard l(handles_mx); handles.erase(std::find(handles.begin(), handles.end(), p)); }
    if (p->stream) { AAudioStream_requestStop(p->stream); AAudioStream_close(p->stream); }
    delete p;
    return 0;
}
static int resize(_snd_pcm *p, size_t frames, size_t period) {
    std::lock_guard l(p->mx);
    p->size = std::max<size_t>({frames, 960, 2 * size_t(p->burst) + 480}); // Bluetooth asks for more at once
    p->period = period;
    p->ring.assign(p->size * 2, 0);
    p->read = p->fill = 0;
    p->state = _snd_pcm::Prepared;
    return 0;
}
int snd_pcm_set_params(snd_pcm_t *p, int, int, unsigned channels, unsigned rate, int, unsigned us) {
    if (channels != 2 || rate != 48000) return -EINVAL;
    return resize(p, size_t(us) * 48 / 1000, 480);
}
int snd_pcm_get_params(snd_pcm_t *p, snd_pcm_uframes_t *b, snd_pcm_uframes_t *per) { *b = p->size; *per = std::max<size_t>(p->period, size_t(p->burst)); return 0; }
int snd_pcm_hw_params(snd_pcm_t *p, snd_pcm_hw_params_t *h) { return resize(p, h->buffer, h->period); }
int snd_pcm_hw_params_set_buffer_size_near(snd_pcm_t *, snd_pcm_hw_params_t *h, snd_pcm_uframes_t *f) { h->buffer = *f = std::clamp<unsigned long>(*f, 960, 48000); return 0; }
int snd_pcm_hw_params_set_period_size_near(snd_pcm_t *, snd_pcm_hw_params_t *h, snd_pcm_uframes_t *f, int *) { h->period = *f = 480; return 0; }
int snd_pcm_sw_params(snd_pcm_t *p, snd_pcm_sw_params_t *s) { std::lock_guard l(p->mx); p->start = std::max(1ul, s->start); return 0; }
int snd_pcm_prepare(snd_pcm_t *p) { std::lock_guard l(p->mx); p->read = p->fill = 0; p->state = _snd_pcm::Prepared; return 0; }
int snd_pcm_drop(snd_pcm_t *p) {
    { std::lock_guard l(p->mx); p->read = p->fill = 0; p->state = _snd_pcm::Stopped; }
    update(p);
    return 0;
}
int snd_pcm_drain(snd_pcm_t *p) {
    { std::lock_guard l(p->mx); if (p->fill && p->state == _snd_pcm::Prepared) p->state = _snd_pcm::Running; }
    update(p);
    std::unique_lock l(p->mx);
    // Nonblocking handles return early, callers try again.
    p->cv.wait_for(l, std::chrono::milliseconds(8), [&] { return !p->fill || p->state != _snd_pcm::Running; });
    return p->fill && p->state == _snd_pcm::Running ? -EAGAIN : 0;
}
int snd_pcm_recover(snd_pcm_t *p, int e, int) { return e == -EPIPE || e == -ESTRPIPE ? snd_pcm_prepare(p) : e; }
int snd_pcm_wait(snd_pcm_t *p, int ms) {
    reopen(p);
    std::unique_lock l(p->mx);
    if (hidden) { // the menu's sound thread would go on asking
        p->cv.wait_for(l, std::chrono::milliseconds(std::max(ms, 200)), [] { return !hidden; });
        return 0;
    }
    const auto ready = [&] { return p->state == _snd_pcm::Underrun || p->size - p->fill >= p->period; };
    return p->cv.wait_for(l, std::chrono::milliseconds(ms), ready);
}
int snd_pcm_delay(snd_pcm_t *p, snd_pcm_sframes_t *f) { std::lock_guard l(p->mx); *f = long(p->fill); return p->state == _snd_pcm::Underrun ? -EPIPE : 0; }
// Who waits for the queue to empty may not write before it has.
snd_pcm_sframes_t snd_pcm_avail(snd_pcm_t *p) { reopen(p); std::lock_guard l(p->mx); return p->state == _snd_pcm::Underrun ? -EPIPE : hidden ? 0 : long(p->size - p->fill); }
snd_pcm_sframes_t snd_pcm_writei(snd_pcm_t *p, const void *data, snd_pcm_uframes_t frames) {
    reopen(p);
    std::unique_lock l(p->mx);
    if (p->state == _snd_pcm::Underrun) return -EPIPE;
    if (p->state == _snd_pcm::Stopped) return -EBADFD;
    const size_t n = hidden ? 0 : std::min<size_t>(frames, p->size - p->fill);
    if (!n) return frames ? -EAGAIN : 0;
    const auto *src = static_cast<const int16_t *>(data);
    for (size_t done = 0; done < n;) {
        const size_t at = (p->read + p->fill) % p->size, part = std::min(n - done, p->size - at);
        memcpy(&p->ring[2 * at], src + 2 * done, part * 4);
        p->fill += part;
        done += part;
    }
    if (p->state == _snd_pcm::Prepared && p->fill >= p->start) p->state = _snd_pcm::Running;
    l.unlock();
    update(p);
    return long(n);
}
}
