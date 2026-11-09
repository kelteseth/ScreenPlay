# GPU Usage

Shows how busy the GPU is as a scrolling chart of the last minute, with the
current load and the GPU model on top. Below it, one row per graphics adapter
lists its own load and video memory. With an integrated and a discrete GPU, the
big number follows whichever is busier.

Uses `ScreenPlaySysInfo` (`GPU`). Some drivers do not report their load (Intel
GPUs on Linux, for one); the widget then shows a note. Integrated GPUs share
system memory, so they often have no video memory to show.
