# FRITZ!Box Calls

Shows the calls of a FRITZ!Box: an incoming call while it rings, with the
caller's name from the box's phone book, the call being made and how long it
has been going, and the latest calls with missed ones in red.

Add your FRITZ!Box in ScreenPlay ▸ Settings ▸ Accounts. The FRITZ!Box user
needs "Voice messages, faxes and call list". To see calls as they ring, dial
`#96*5*` once on a phone connected to the box; that turns on its call
monitor (`#96*4*` turns it off again).

Uses `ScreenPlayIntegrations` (`FritzBox`): the call list and phone books
come over TR-064, live calls from the call monitor on port 1012. The widget
only reads; it cannot place or end calls.
