# Now Playing

Shows the track that is playing, with cover art, a progress bar and
previous / play-pause / next buttons. When nothing plays it shows a compact
idle state with a hint where to start music.

Uses `ScreenPlaySysInfo` (`NowPlaying`):

- **Windows:** any app that reports a media session (Spotify, browsers, the
  Media Player app, ...).
- **Linux:** any MPRIS player, preferring one that is playing.
- **macOS:** Music and Spotify, asked over Apple Events. macOS asks once for
  permission to control them. The system-wide now-playing info is closed to
  apps not signed by Apple since macOS 15.4.
