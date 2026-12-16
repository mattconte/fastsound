# fastsound — an emulator's sound, sped up

When an emulator runs unthrottled, it makes sound faster than the audio device plays it. This library plays that sound sped up to keep pace with the emulation, with its pitch kept: music at 10 times the speed still sounds in tune, only faster.

It was written for emulators of the NES and the Atari 2600, which run unthrottled while a key is toggled.

## Building

```sh
make                # build/libfastsound.a and fastsound_test
make test           # build and run the checks
make libfastsound   # just build/libfastsound.a
make clean
```

It's plain C99 and libm. To use it in a program, add `src/` to its include path and link `build/libfastsound.a` and libm, or compile `src/fastsound.c` along with the program.

## Using it

The emulation hands over each frame's sound as it makes it (16-bit samples, mono or interleaved stereo), and the program feeds the audio device from the library, in real time:

```c
if (unthrottled && !was_unthrottled) {
    fastsound_reset(1);                     // mono (2: stereo); silent until some sound is buffered
}
if (unthrottled) {
    run_frame();
    fastsound_add(frame_samples, frame_sample_count);
    // keep the device's queue topped up
    while (SDL_GetQueuedAudioSize(dev) / sizeof(int16_t) < QUEUE_TARGET) {
        int16_t hop[FASTSOUND_HOP];
        fastsound_hop(hop, sample_rate);
        SDL_QueueAudio(dev, hop, sizeof(hop));
    }
}
```

`fastsound_add` and `fastsound_hop` count frames: a frame is one sample in mono, two (left, right) in stereo, so a stereo hop is `2 * FASTSOUND_HOP` samples.

There's one instance, kept in `fastsound.c`'s statics (its ring of sound is 4 MB).

## How it works

The samples go into a ring as they're made. `fastsound_hop` plays them by WSOLA (waveform similarity overlap-add):

- **Grains:** each hop of output (1024 frames) is the second half of the last grain plus the first half of the next. The grains are 2048 frames, Hann windowed, so the windows sum to 1.
- **In phase:** the next grain's nominal start moves on by the speed times a hop. The grain is taken from within 512 frames of it, where it best continues the last one (normalized cross-correlation over 1024 frames, of the channels' sum in stereo, searched coarsely and then finely), so the waveform joins without a click and the pitch is kept.
- **The speed follows the emulation:** it's the sound buffered ahead of the grain over 0.12 s, so it settles wherever the emulation runs, the sound about 0.12 s behind the picture (plus the device's queue).
- **Stalls:** if the emulation stops (paused, or slower than real time), what's buffered plays out, then the last grain fades and it stays silent until 0.12 s has built up again.

The sizes are at the top of `src/fastsound.c`.

## Tests

`fastsound_test` runs headless. It feeds a 440 Hz tone at 1, 2.5 and 10 times real time, and in stereo 440 Hz on the left and 660 Hz on the right, and checks the following:

- The pitch is kept, within 1% (in stereo, each channel's).
- The level is kept, within 10%.
- There are no clicks: no step between samples bigger than the tone's own.
- It's silent before any sound is added, and when the emulation stalls it plays out what's buffered and then goes silent.

`fastsound_test --write <prefix>` also writes `<prefix>.wav` to judge by ear: a tune at normal speed, then the same tune at 3 times the speed.

## License

MIT; see [LICENSE](LICENSE).
