# System Stats

A compact system dashboard:

- CPU load with the processor model
- Memory used / total
- GPU name
- Uptime (e.g. `2d 19h 36m`)
- The system drive and the two largest other drives, with free space
- The primary local IPv4 address and the public IPv4 address

Bars turn red above 90 %. Read-only volumes such as mounted installer images are
left out.

Uses `ScreenPlaySysInfo` (`SysInfo`, `IpAddress`). The public address is looked
up online and only shown once the lookup succeeds.
