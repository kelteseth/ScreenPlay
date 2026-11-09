# Home Assistant

Shows the Home Assistant entities on your list and their live state. Lights,
switches, fans, covers, locks and media players get a toggle, scenes, scripts
and buttons a run button, and sensors show their value with its unit.

Add your server in ScreenPlay ▸ Settings ▸ Accounts: its address (for
example `http://homeassistant.local:8123`, or your Nabu Casa URL) and a
long-lived access token, which you create on your Home Assistant profile page
under Security. With several servers, pick one in the widget's settings on
the Configure page.

Pick the entities in the widget's settings on the Configure page: type part
of a name and click a match, or press Enter for the first one. An entity id
the server has not reported yet, like `light.kitchen`, can be typed out in
full. An area (like "Living room") switches all of its lights at once, like
the light toggle on its card in Home Assistant, and leaves its plugs alone.
An area without lights switches its switches and fans instead.

Uses `ScreenPlayIntegrations` (`HomeAssistant`), which keeps a WebSocket
connection to the server open, so changes show up right away. It reconnects
by itself when the server restarts or the PC wakes from sleep.
