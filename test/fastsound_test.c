// Checks for fastsound, run headless: sound made faster than real time, as
// by an unthrottled emulator, played back sped up with its pitch kept, mono
// and stereo.
//
//   fastsound_test                    run the checks
//   fastsound_test --write <prefix>   also write <prefix>.wav (a tune at
//                                     normal speed, then 3 times as fast),
//                                     to judge by ear

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fastsound.h"

#define RATE        44100
#define TWO_PI      6.28318530717959

static int failures;

static void check(bool ok, const char* what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        failures++;
    }
}

// The emulation: a sine wave (or, for the tune, notes), its phase carried
// from one frame to the next
static double phase;

static void make_sine(int16_t* out, int n, double hz, double amp) {
    for (int i = 0; i < n; i++) {
        out[i] = (int16_t)(amp * sin(phase));
        phase += TWO_PI * hz / RATE;
    }
    phase = fmod(phase, TWO_PI);
}

// Play for seconds of output, the emulation running speed times as fast as
// real time (each hop played, speed hops of sound made), into out
static int run(double hz, double speed, double seconds, int16_t* out) {
    static int16_t made[64 * FASTSOUND_HOP];
    double owed = 0;
    int hops = (int)(seconds * RATE / FASTSOUND_HOP);
    for (int h = 0; h < hops; h++) {
        owed += speed * FASTSOUND_HOP;
        int n = (int)owed;
        owed -= n;
        make_sine(made, n, hz, 10000);
        fastsound_add(made, n);
        fastsound_hop(out + h * FASTSOUND_HOP, RATE);
    }
    return hops * FASTSOUND_HOP;
}

// Frequency from the rising zero crossings in the samples
static double frequency(const int16_t* s, int n) {
    int first = -1, last = -1, crossings = 0;
    for (int i = 1; i < n; i++) {
        if (s[i - 1] < 0 && s[i] >= 0) {
            if (first < 0) {
                first = i;
            } else {
                crossings++;
            }
            last = i;
        }
    }
    return crossings ? crossings * (double)RATE / (last - first) : 0;
}

static double rms(const int16_t* s, int n) {
    double sum = 0;
    for (int i = 0; i < n; i++) {
        sum += (double)s[i] * s[i];
    }
    return n ? sqrt(sum / n) : 0;
}

static int peak(const int16_t* s, int n) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        int a = abs(s[i]);
        if (a > m) m = a;
    }
    return m;
}

// The largest step between samples: a click shows as a jump far bigger than
// the sine's own steepest step
static int largest_step(const int16_t* s, int n) {
    int m = 0;
    for (int i = 1; i < n; i++) {
        int d = abs(s[i] - s[i - 1]);
        if (d > m) m = d;
    }
    return m;
}

static void test_silent_at_first(void) {
    int16_t out[FASTSOUND_HOP];
    fastsound_reset(1);
    fastsound_hop(out, RATE);
    check(peak(out, FASTSOUND_HOP) == 0, "silent with no sound added");
}

static void test_speed(double speed) {
    static int16_t out[8 * RATE];
    char what[96];
    fastsound_reset(1);
    phase = 0;
    int n = run(440, speed, 6, out);
    // the last 3 seconds, past the start (silent until 0.12 s is buffered)
    const int16_t* tail = out + n - 3 * RATE;
    double hz = frequency(tail, 3 * RATE);
    snprintf(what, sizeof(what), "%gx: pitch kept (440 Hz, got %.1f)", speed, hz);
    check(fabs(hz - 440) < 440 * 0.01, what);
    double level = rms(tail, 3 * RATE) / (10000 / sqrt(2.0));
    snprintf(what, sizeof(what), "%gx: level kept (%.2f of the input's)", speed, level);
    check(level > 0.9 && level < 1.1, what);
    // a 440 Hz sine at 10000 steps at most 10000 * 2 pi 440 / 44100 = 627
    int step = largest_step(tail, 3 * RATE);
    snprintf(what, sizeof(what), "%gx: no clicks (largest step %d)", speed, step);
    check(step < 800, what);
}

// Stereo: 440 Hz on the left, 660 Hz at half the level on the right, each
// kept apart, in tune and at its level
static void test_stereo(double speed) {
    static int16_t made[64 * FASTSOUND_HOP * 2], out[6 * RATE * 2];
    static int16_t left[3 * RATE], right[3 * RATE];
    double phase_l = 0, phase_r = 0, owed = 0;
    char what[128];
    int hops = 6 * RATE / FASTSOUND_HOP;
    fastsound_reset(2);
    for (int h = 0; h < hops; h++) {
        owed += speed * FASTSOUND_HOP;
        int n = (int)owed;
        owed -= n;
        for (int i = 0; i < n; i++) {
            made[i * 2] = (int16_t)(10000 * sin(phase_l));
            made[i * 2 + 1] = (int16_t)(5000 * sin(phase_r));
            phase_l = fmod(phase_l + TWO_PI * 440 / RATE, TWO_PI);
            phase_r = fmod(phase_r + TWO_PI * 660 / RATE, TWO_PI);
        }
        fastsound_add(made, n);
        fastsound_hop(out + h * FASTSOUND_HOP * 2, RATE);
    }
    // the last 3 seconds
    const int16_t* tail = out + (hops * FASTSOUND_HOP - 3 * RATE) * 2;
    for (int i = 0; i < 3 * RATE; i++) {
        left[i] = tail[i * 2];
        right[i] = tail[i * 2 + 1];
    }
    double hz_l = frequency(left, 3 * RATE), hz_r = frequency(right, 3 * RATE);
    snprintf(what, sizeof(what), "stereo %gx: pitch kept (440/660 Hz, got %.1f/%.1f)",
             speed, hz_l, hz_r);
    check(fabs(hz_l - 440) < 440 * 0.01 && fabs(hz_r - 660) < 660 * 0.01, what);
    double level_l = rms(left, 3 * RATE) / (10000 / sqrt(2.0));
    double level_r = rms(right, 3 * RATE) / (5000 / sqrt(2.0));
    snprintf(what, sizeof(what), "stereo %gx: levels kept (%.2f/%.2f of the input's)",
             speed, level_l, level_r);
    check(level_l > 0.9 && level_l < 1.1 && level_r > 0.9 && level_r < 1.1, what);
    // a 660 Hz sine at 5000 steps at most 5000 * 2 pi 660 / 44100 = 470
    int step_l = largest_step(left, 3 * RATE), step_r = largest_step(right, 3 * RATE);
    snprintf(what, sizeof(what), "stereo %gx: no clicks (largest steps %d/%d)",
             speed, step_l, step_r);
    check(step_l < 800 && step_r < 600, what);
}

static void test_stall(void) {
    static int16_t out[4 * RATE];
    int16_t hop[FASTSOUND_HOP];
    fastsound_reset(1);
    phase = 0;
    run(440, 4, 2, out);
    // the emulation stops (paused, or too slow): what's buffered plays out
    // at the speed it had, then it fades within a hop and stays silent
    int loud = 0;
    for (int h = 0; h < 40; h++) {
        fastsound_hop(hop, RATE);
        if (peak(hop, FASTSOUND_HOP) > 0) {
            loud = h + 1;
        }
    }
    check(loud > 0 && loud < 40, "stalled: plays out what's buffered, then silent");
}

// A tune: notes of a fifth of a second
static const double tune[] = {
    523.25, 659.25, 783.99, 1046.50, 783.99, 659.25, 523.25, 392.00,
    440.00, 523.25, 659.25, 880.00, 659.25, 523.25, 440.00, 329.63,
};
#define TUNE_NOTES ((int)(sizeof(tune) / sizeof(tune[0])))
#define NOTE_SAMPLES (RATE / 5)

static void make_tune(int16_t* out, long start, int n) {
    for (int i = 0; i < n; i++) {
        long t = start + i;
        int note = (int)((t / NOTE_SAMPLES) % TUNE_NOTES);
        double env = 1.0 - (double)(t % NOTE_SAMPLES) / NOTE_SAMPLES * 0.7;
        out[i] = (int16_t)(8000 * env * sin(phase));
        phase += TWO_PI * tune[note] / RATE;
    }
    phase = fmod(phase, TWO_PI);
}

static bool write_wav(const char* path, const int16_t* s, int n) {
    FILE* f = fopen(path, "wb");
    if (!f) {
        return false;
    }
    uint32_t data = (uint32_t)n * 2, riff = 36 + data, fmt = 16, rate = RATE, bps = RATE * 2;
    uint16_t pcm = 1, channels = 1, align = 2, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&channels, 2, 1, f);
    fwrite(&rate, 4, 1, f); fwrite(&bps, 4, 1, f); fwrite(&align, 2, 1, f);
    fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    fwrite(s, 2, (size_t)n, f);
    fclose(f);
    return true;
}

// The tune twice through at normal speed, then 3 times as fast for as long
static bool write_tune(const char* prefix) {
    int each = 2 * TUNE_NOTES * NOTE_SAMPLES;
    int16_t* out = calloc((size_t)(2 * each + FASTSOUND_HOP), sizeof(int16_t));
    static int16_t made[3 * FASTSOUND_HOP + 1];
    phase = 0;
    make_tune(out, 0, each);
    fastsound_reset(1);
    phase = 0;
    long t = 0;
    for (int h = 0; h * FASTSOUND_HOP < each; h++) {
        make_tune(made, t, 3 * FASTSOUND_HOP);
        t += 3 * FASTSOUND_HOP;
        fastsound_add(made, 3 * FASTSOUND_HOP);
        fastsound_hop(out + each + h * FASTSOUND_HOP, RATE);
    }
    char path[512];
    snprintf(path, sizeof(path), "%s.wav", prefix);
    bool ok = write_wav(path, out, 2 * each);
    if (ok) {
        printf("wrote %s\n", path);
    }
    free(out);
    return ok;
}

int main(int argc, char** argv) {
    const char* prefix = NULL;
    if (argc == 3 && !strcmp(argv[1], "--write")) {
        prefix = argv[2];
    } else if (argc != 1) {
        fprintf(stderr, "usage: fastsound_test [--write <prefix>]\n");
        return 2;
    }

    test_silent_at_first();
    test_speed(1);
    test_speed(2.5);
    test_speed(10);
    test_stereo(1);
    test_stereo(2.5);
    test_stereo(10);
    test_stall();
    if (prefix && !write_tune(prefix)) {
        check(false, "write the WAV");
    }

    printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
