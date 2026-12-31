GRAPHICS CARD (RTG) AT EVERY START (Pi4000)
===========================================

Picasso96 is installed with the card "uaegfx", but the Pi4000 modes are
missing in Prefs/ScreenMode? Then the system does not load the driver when it
starts. AmigaVision is like that, as it has a startup file of its own.
RTG-Install adds the driver there.

HOW TO
------
1. Install Picasso96 and choose the card "uaegfx".
2. Make the folder "tools" a drive: F11 -> Drives -> a free DH -> [tools],
   then Save (restarts).
3. On the Workbench, open the drive "tools", in it
   "rtg-amigavision".
4. Double-click "RTG-Install", then restart the Amiga.
5. Choose a Pi4000 mode in Prefs/ScreenMode and save it.

WHAT IT DOES
------------
AmigaVision: a small block in Saves:custom-startup, which an update of
AmigaVision leaves alone. The drive Saves: (AmigaVision-Saves.hdf) must be
there.
Other systems that do not load it: the same block in S:User-Startup.
Workbench 3.1, 3.2 and others load the driver by themselves: nothing is
changed.
Starting it twice does no harm.

TO REMOVE IT
------------
Delete the lines from ";BEGIN Pi4000-RTG" to ";END Pi4000-RTG".
