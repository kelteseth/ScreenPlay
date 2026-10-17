# Twitch Alert

Shows an alert card when a channel on your list goes live: thumbnail, game and
title, with rings spreading out from the thumbnail and a short chime (turn it
off with "Play a sound"). Click the card to open the stream, or dismiss it
with ×. The alert goes away by itself when the channel goes offline again.
Below the card are your channels, live ones first.

Add a channel by typing its name (or pasting its twitch.tv link) and pressing
Enter. Remove one with the × that shows up when you hover over it. Turn on
"Also alert for everyone I follow" to get alerts for every channel the account
follows. The list is saved in `widget_twitch_alert.ini`.

Twitch does not let apps read the notification bell settings, so the widget
keeps its own list instead.

Uses `ScreenPlayIntegrations` (`Twitch`), which polls the Twitch Helix API
once a minute, so an alert can come up to a minute late. Channels that are
already live when the widget starts, or when you add them, don't trigger an
alert. The Twitch account comes from ScreenPlay ▸ Settings ▸ Accounts; with
several accounts, pick one in the widget's settings on the Configure page.
