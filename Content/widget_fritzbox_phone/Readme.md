# FRITZ!Box Phone

Turns this computer into a phone of your FRITZ!Box. It rings for incoming
calls, calls out from a keypad, and calls back anyone from the box's call
list with a click. During a call it shows how long it has been going, lets
you mute the microphone and send keypad tones, for example to an answering
machine's menu.

Set it up in two steps:

1. Add your FRITZ!Box in ScreenPlay ▸ Settings ▸ Accounts, and click Phone
   on it. Pick an IP phone of the box and enter its password; the dialog
   explains how to create one in the FRITZ!Box.
2. Pick your headset in ScreenPlay ▸ Settings ▸ Phone, and try it there.

On Windows, allow ScreenPlay through the firewall when asked; without that
the FRITZ!Box cannot ring this computer.

Uses `ScreenPlayIntegrations`: `SipPhone` registers at the box as its IP
phone over SIP and sends the call's audio as G.722 (HD voice) where the box
offers it and as G.711 otherwise, `FritzBox` reads the call
list and phone book over TR-064, and `PhoneAudio` holds the microphone and
speaker picked in ScreenPlay.
