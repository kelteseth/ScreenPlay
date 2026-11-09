# CPU Cores

Shows the load of every logical processor as a row of slim bars, plus the
overall CPU usage and model name. Bars use the theme accent and only shift
towards red near full load. Per-core percentages and core numbers are shown
while there is room for them.

Uses `ScreenPlaySysInfo` (`SysInfo.cpu.perCoreUsage`). If the system does not
report per-core load, the widget shows a note.
