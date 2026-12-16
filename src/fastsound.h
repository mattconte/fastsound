// fastsound: an emulator's sound, unthrottled, sped up to follow the
// emulation with its pitch kept (WSOLA).
//
// The emulation adds each frame's samples as it makes them; the front end
// feeds the audio device from fastsound_hop in real time. The sound plays
// about 0.12 s behind the picture, at whatever speed the emulation runs.
//
// Mono or stereo: a frame is one sample, or two interleaved (left, right).
#ifndef FASTSOUND_H
#define FASTSOUND_H

#include <stdint.h>

#define FASTSOUND_HOP 1024      // frames fastsound_hop makes

#ifdef __cplusplus
extern "C" {
#endif

// Start over (going unthrottled), with channels 1 or 2: silent until
// there's sound to stretch
void fastsound_reset(int channels);

// The emulation's next n frames
void fastsound_add(const int16_t* samples, int n);

// The next FASTSOUND_HOP frames to play, at rate frames a second
void fastsound_hop(int16_t* out, int rate);

#ifdef __cplusplus
}
#endif

#endif
