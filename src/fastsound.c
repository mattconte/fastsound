// fastsound: an emulator's sound, unthrottled, sped up with its pitch kept
// (see fastsound.h)
//
// The frames go into a ring as they're made and the device is fed from it
// in real time with WSOLA. Each output hop is the tail of the last grain (a
// Hann window of GRAIN frames) plus the head of the next, the windows
// summing to 1; the next grain's nominal start, pos, advances by the speed
// times HOP, and the grain is taken within SEEK of it where it best
// continues the last one (normalized cross-correlation over CMP frames, of
// the channels' sum), so the waveform stays in phase. The speed is the sound
// buffered ahead of pos over LAG: it settles where the emulation goes, the
// sound about LAG behind the picture.
#include "fastsound.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum {
    RING = 1 << 20,             // frames (23 s at 44.1 kHz)
    GRAIN = 2 * FASTSOUND_HOP,
    HOP = FASTSOUND_HOP,
    SEEK = 512,
    CMP = 1024,
};
#define LAG 0.12                // seconds

static struct {
    int16_t ring[RING * 2];     // (mono uses the first half)
    int channels;
    long long end;              // frames written, ever
    double pos;
    long long last_grain;       // where the last grain started, or -1
    float tail[HOP * 2];        // its second half, windowed
    float hann[GRAIN];
    bool starved;               // waiting for LAG to build up
} fast = {.channels = 1};

void fastsound_reset(int channels) {
    fast.channels = channels == 2 ? 2 : 1;
    fast.end = 0;
    fast.pos = 0;
    fast.last_grain = -1;
    memset(fast.tail, 0, sizeof(fast.tail));
    fast.starved = true;
    if (!fast.hann[1]) {
        for (int i = 0; i < GRAIN; i++) {
            fast.hann[i] = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * (float)i / GRAIN);
        }
    }
}

void fastsound_add(const int16_t* samples, int n) {
    int ch = fast.channels;
    for (int i = 0; i < n; i++) {
        long long at = (fast.end + i) & (RING - 1);
        for (int c = 0; c < ch; c++) {
            fast.ring[at * ch + c] = samples[i * ch + c];
        }
    }
    fast.end += n;
    // (the speed keeps it from getting this far behind)
    long long room = RING - GRAIN - 2 * SEEK;
    if (fast.end - fast.pos > room) {
        fast.pos = (double)(fast.end - room);
        fast.last_grain = -1;
    }
}

static float ring_at(long long i, int c) {
    return fast.ring[(i & (RING - 1)) * fast.channels + c];
}

// The channels summed, to match grains on
static float ring_sum(long long i) {
    return fast.channels == 2 ? ring_at(i, 0) + ring_at(i, 1) : ring_at(i, 0);
}

// The frame near pos where a grain best continues the last one
static long long best_grain(void) {
    static float want[CMP], got[2 * SEEK + CMP];
    long long from = (long long)fast.pos - SEEK;
    int best = SEEK;
    if (fast.last_grain < 0) {
        return (long long)fast.pos;
    }
    for (int i = 0; i < CMP; i++) {
        want[i] = ring_sum(fast.last_grain + HOP + i);
    }
    for (int i = 0; i < 2 * SEEK + CMP; i++) {
        got[i] = ring_sum(from + i);
    }
    // coarsely (every other start, every fourth frame), then around the
    // best of those
    for (int pass = 0; pass < 2; pass++) {
        int lo = pass ? best - 2 : 0, hi = pass ? best + 2 : 2 * SEEK;
        int step = pass ? 1 : 2, stride = pass ? 1 : 4;
        double best_score = -1e30;
        if (lo < 0) lo = 0;
        if (hi > 2 * SEEK) hi = 2 * SEEK;
        for (int d = lo; d <= hi; d += step) {
            double xy = 0, yy = 1;
            for (int i = 0; i < CMP; i += stride) {
                xy += want[i] * got[d + i];
                yy += got[d + i] * got[d + i];
            }
            xy /= sqrt(yy);
            if (xy > best_score) {
                best_score = xy;
                best = d;
            }
        }
    }
    return from + best;
}

void fastsound_hop(int16_t* out, int rate) {
    int ch = fast.channels;
    double ahead = (double)fast.end - fast.pos, lag = LAG * rate;
    // stalled (or not started): fade out and wait for LAG to build up
    if (ahead < SEEK + GRAIN || (fast.starved && ahead < lag)) {
        for (int i = 0; i < HOP * ch; i++) {
            out[i] = (int16_t)fast.tail[i];
        }
        memset(fast.tail, 0, sizeof(fast.tail));
        fast.last_grain = -1;
        fast.starved = true;
        return;
    }
    fast.starved = false;
    long long q = best_grain();
    for (int i = 0; i < HOP; i++) {
        for (int c = 0; c < ch; c++) {
            float v = fast.tail[i * ch + c] + fast.hann[i] * ring_at(q + i, c);
            out[i * ch + c] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
            fast.tail[i * ch + c] = fast.hann[HOP + i] * ring_at(q + HOP + i, c);
        }
    }
    fast.last_grain = q;
    fast.pos += ahead / lag * HOP;
}
