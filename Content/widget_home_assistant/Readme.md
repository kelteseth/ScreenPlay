# Home Assistant

Shows the Home Assistant entities on your list and their live state. Lights,
switches, fans, covers, locks and media players get a toggle, scenes, scripts
and buttons a run button, and sensors show their value with its unit.

Add your server in ScreenPlay ▸ Settings ▸ Accounts: its address (for
example `http://homeassistant.local:8123`, or your Nabu Casa URL) and a
long-lived access token, which you create on your Home Assistant profile page
under Security. With several servers, pick one in the widget's settings on
the Configure page.

Add an entity or a whole area (like "Living room") by typing part of its
name and pressing Enter, or click one of the matches. An area switches all of
its lights and switches at once, like the toggle on its card in Home
Assistant. Remove one with the × that shows up when you hover over
it. The list is saved in `widget_home_assistant.ini`.

Uses `ScreenPlayIntegrations` (`HomeAssistant`), which keeps a WebSocket
connection to the server open, so changes show up right away. It reconnects
by itself when the server restarts or the PC wakes from sleep.
