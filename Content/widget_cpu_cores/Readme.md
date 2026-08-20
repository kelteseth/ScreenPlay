# CPU Cores

Shows the load of every logical processor as a grid of live meters, plus the
overall CPU usage and model name. Colors run green → amber → red with load.

Uses `ScreenPlaySysInfo` (`SysInfo.cpu.perCoreUsage`). Per-core data is provided
via PDH on Windows; on other platforms the widget shows a note.
