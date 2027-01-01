# Games on the graphics card (RTG)

Tips for 3D games on Pi4000's graphics card, tried on a real Pi 400 with
Kickstart 3.1, Picasso96 2.0 and AHI 4.18. Most of them come from Amigamerlin
([#101](https://github.com/simplemusic-repo/Pi4000/issues/101),
[#102](https://github.com/simplemusic-repo/Pi4000/issues/102)) - thank you!

Before you start: install Picasso96 with the board "uaegfx" and put the
Workbench on one of the `Pi4000:` modes.

## DoomAttack

Works in AGA and RTG, with music.

- **A small picture on a big screen:** the screen mode and the game's resolution
  are two settings. In DoomAttackPrefs, page Video, set Resolution X/Y and choose
  a screen mode of the same size.
- **No music:** the music plugin is not chosen. In DoomAttackPrefs take
  `DoomAttackSupport/plugin/DAMusic_DoomSndLibrary.plugin`.

## Duke Nukem 3D (JFDuke3D 1.3, `duke3d.040`)

Works in RTG with the shareware files and with the registered version 1.3D.

- **From shareware to the full version:** delete the loose files `DEFS.CON`,
  `GAME.CON` and `USER.CON` of the shareware. As long as they are there, they are
  used instead of the ones inside `DUKE3D.GRP`.

## AmiQuake and AmiQuake 2 (RTG, by NovaCoder)

- **Back to the Workbench at once, or "No available video device":** set
  **F11 → Display → RTG 32 bit** to **ARGB only** (Beta, v2.06), Save, and restart the
  Amiga. Without it Picasso96 gives these games a BGRA mode, and they only work
  with ARGB. On older versions of Pi4000 the small patch in
  [#102](https://github.com/simplemusic-repo/Pi4000/issues/102) does the same.
- Afterwards the Workbench may have lost its screen mode: choose the `Pi4000:` mode
  again in Prefs/ScreenMode. Amigamerlin tried all this with v2.06 on a Pi 400, both
  games with their original files.
- Give them a large stack (`Stack 500000`) and more disk buffers
  (`AddBuffers DH1: 6000`, with your own drive).

## OpenGL ES and MiniGL (ogles3, PiStorm3D)

These draw in BGRA. Leave **RTG 32 bit** on **ARGB + BGRA**, or take **BGRA only** if
a program still opens an ARGB screen.
