# Bambu Lab Printer

Shows the print job of a Bambu Lab 3D printer: progress, layer, time left and
when it will be done, plus the nozzle, bed and chamber temperatures and the
filament loaded in the AMS. The active spool has a green ring.

Add your printer in ScreenPlay ▸ Settings ▸ Accounts. Printers on your
network show up there on their own; otherwise enter the printer's IP address
and serial number. The access code is on the printer's screen, in its
network (WLAN) settings. With several printers,
pick one in the widget's settings on the Configure page.

Uses `ScreenPlayIntegrations` (`BambuLab`), which talks to the printer
directly over its local MQTT connection; no Bambu account or cloud is
involved. The widget only reads the printer's status.
