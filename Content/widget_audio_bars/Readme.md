# Audio Spectrum Bars

A real-time spectrum analyzer widget. It captures the system audio output and
draws 64 frequency bands, with a beat-reactive flash and a soft reflection.

Uses the `ScreenPlaySysInfo` module (`AudioVisualizer`). Loopback capture works on
Windows (WASAPI), on macOS 14.2 or newer (Core Audio process tap, which asks for
the audio recording permission on first use) and on Linux (PipeWire). Elsewhere
the bars stay flat and a hint is shown.
