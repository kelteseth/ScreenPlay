# Disk Usage

Shows every drive with a usage bar, its percentage used and its free and total
space. Bars turn red above 90 % full.

Uses `ScreenPlaySysInfo` (`Storage`). Pseudo and system volumes (tmpfs, snaps,
the macOS system snapshot) are left out, and so are read-only volumes such as
mounted installer images (set `hideReadOnly` to `false` in `main.qml` to show
them).
