# Wi-Fi

The Wi-Fi network you are connected to and its signal strength, as a fan of
arcs plus the percentage and dBm.

Uses `ScreenPlaySysInfo` (`WiFi`): the WLAN API on Windows, CoreWLAN on macOS
and NetworkManager on Linux (falling back to `/proc/net/wireless`, which has
no network name). Windows 11 24H2 and macOS only reveal the network name to
apps with location access; without it the widget shows the signal only.
