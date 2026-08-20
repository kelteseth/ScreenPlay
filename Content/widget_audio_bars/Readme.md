# Audio Spectrum Bars

A real-time spectrum analyzer widget. It captures the system audio output and
draws 64 frequency bands, with a beat-reactive flash and a soft reflection.

Uses the `ScreenPlayAudio` module (`AudioVisualizer`). Audio loopback capture is
currently Windows-only; on other platforms the bars stay flat and a hint is
shown.
