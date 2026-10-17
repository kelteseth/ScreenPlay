# Twitch Live

Lists the Twitch channels that are live right now, with game, title and viewer
count: the channels named in `channels` in `main.qml` plus every channel the
logged-in account follows. Click a stream to open it.

Uses `ScreenPlayIntegrations` (`Twitch`), which polls the Twitch Helix API
once a minute. The first start asks you to log in: open the link, confirm the
code, done. The login is shared by every Twitch widget.