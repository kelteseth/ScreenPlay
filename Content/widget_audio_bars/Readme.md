# Audio Spectrum Bars

A compact real-time spectrum analyzer. It captures the system audio output and
draws 32 frequency bands as rounded bars mirrored around a centre line, in the
theme's accent colour. Bars brighten briefly on each detected beat and rest in
a low arc while nothing is playing.

Uses the `ScreenPlaySysInfo` module (`AudioVisualizer`). Loopback capture works on
Windows (WASAPI), on macOS 14.2 or newer (Core Audio process tap, which asks for
the audio recording permission on first use) and on Linux (PipeWire). Elsewhere
the bars stay at rest and a hint is shown.
