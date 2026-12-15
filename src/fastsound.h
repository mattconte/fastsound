// fastsound: an emulator's sound, unthrottled, sped up to follow the
// emulation with its pitch kept (WSOLA).
//
// The emulation adds each frame's samples as it makes them; the front end
// feeds the audio device from fastsound_hop in real time. The sound plays
// about 0.12 s behind the picture, at whatever speed the emulation runs.
#ifndef FASTSOUND_H
#define FASTSOUND_H

#include <stdint.h>

#define FASTSOUND_HOP 1024      // samples fastsound_hop makes

// Start over (going unthrottled): silent until there's sound to stretch
void fastsound_reset(void);

// The emulation's next n samples
void fastsound_add(const int16_t* samples, int n);

// The next FASTSOUND_HOP samples to play, at rate samples a second
void fastsound_hop(int16_t* out, int rate);

#endif
