#!/usr/bin/env python3
"""Pi4000: the folder amiga/hdd/tools/rtg-amigavision of the image - switches the graphics
card on at every start, for systems whose own startup does not load Picasso96's
monitor driver (AmigaVision). An AmigaDOS script to double-click.

    make_folder.py OUT_DIR          (OUT_DIR: image/hdd/tools)

Writes OUT_DIR/rtg-amigavision/...  Amiga text files: LF only.
"""
import os, shutil, struct, sys

out = os.path.join(sys.argv[1], "rtg-amigavision")
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)


def text(path, s):
    with open(os.path.join(out, path), "w", newline="\n") as f:
        f.write(s.lstrip("\n"))


# ---- Workbench icons (.info): a project icon, 2 bitplanes ------------------
def icon(path, pixels, default_tool, tooltypes=(), stack=8192):
    h = len(pixels)
    w = max(len(r) for r in pixels)
    rowb = (w + 15) // 16 * 2
    planes = [bytearray(rowb * h), bytearray(rowb * h)]
    for y, row in enumerate(pixels):
        for x, ch in enumerate(row):
            c = " #.o".index(ch)          # 0 grey, 1 black, 2 white, 3 blue
            for p in range(2):
                if c >> p & 1:
                    planes[p][y * rowb + x // 8] |= 0x80 >> (x % 8)
    d = struct.pack(">HH", 0xE310, 1)
    # struct Gadget: next, left, top, w, h, flags, activation, type,
    # render, select, text, mutex, special, id, userdata (1 = OS 2 icon)
    d += struct.pack(">IhhhhHHHIIIIIHI", 0, 0, 0, w, h, 0x0004, 0x0003, 0x0001,
                     1, 0, 0, 0, 0, 0, 1)
    d += struct.pack(">BB", 4, 0)                       # WBPROJECT
    d += struct.pack(">II", 1 if default_tool else 0, 1 if tooltypes else 0)
    d += struct.pack(">ii", -0x80000000, -0x80000000)   # no position
    d += struct.pack(">IIi", 0, 0, stack)
    assert len(d) == 78
    d += struct.pack(">hhhhhIBBI", 0, 0, w, h, 2, 1, 3, 0, 0)
    d += bytes(planes[0]) + bytes(planes[1])

    def s(t):
        b = t.encode("latin-1") + b"\0"
        return struct.pack(">I", len(b)) + b
    if default_tool:
        d += s(default_tool)
    if tooltypes:
        d += struct.pack(">I", (len(tooltypes) + 1) * 4)
        for t in tooltypes:
            d += s(t)
    with open(os.path.join(out, path), "wb") as f:
        f.write(d)


SCREEN = [
    " ############################## ",
    " #............................# ",
    " #.##########################.# ",
    " #.#oooooooooooooooooooooooo#.# ",
    " #.#oo..ooooooooooooooo...oo#.# ",
    " #.#oo.o.oooooooooooo..ooooo#.# ",
    " #.#oo..oooo.ooo.ooo...ooooo#.# ",
    " #.#oo.ooooo.ooo.ooo.ooo.ooo#.# ",
    " #.#oo.ooooooooooooo..o..ooo#.# ",
    " #.#oooooooooooooooooooooooo#.# ",
    " #.#...........ooooooooooooo#.# ",
    " #.#oooooooooooooooooooooooo#.# ",
    " #.##########################.# ",
    " #............................# ",
    " ############################## ",
    "           ##......##           ",
    "        ################        ",
    "                                ",
]
PAGE = [
    " ################    ",
    " #..............##   ",
    " #..............#.#  ",
    " #..################",
    " #.................#",
    " #..############...#",
    " #.................#",
    " #..##########.....#",
    " #.................#",
    " #..############...#",
    " #.................#",
    " #..#########......#",
    " #.................#",
    " ###################",
]

# ---- the script ------------------------------------------------------------
text("RTG-Install", """
; Pi4000: Picasso96's driver uaegfx at every start - double-click (IconX).
; Most systems load it by themselves. AmigaVision has a startup of its own
; that does not: there the line goes into Saves:custom-startup, which its
; updates leave alone. Elsewhere into S:User-Startup.
FailAt 21
Echo "*NPi4000 RTG (Picasso96, uaegfx)*N"
If NOT EXISTS DEVS:Monitors/uaegfx
  If EXISTS SYS:Storage/Monitors/uaegfx
    Copy SYS:Storage/Monitors/uaegfx DEVS:Monitors/uaegfx QUIET
    If EXISTS SYS:Storage/Monitors/uaegfx.info
      Copy SYS:Storage/Monitors/uaegfx.info DEVS:Monitors/uaegfx.info QUIET
    EndIf
  EndIf
EndIf
If NOT EXISTS DEVS:Monitors/uaegfx
  Echo "DEVS:Monitors/uaegfx fehlt. Bitte zuerst Picasso96 installieren und"
  Echo "dort die Karte uaegfx waehlen, dann das hier noch einmal starten."
  Echo "*NDEVS:Monitors/uaegfx is missing. Please install Picasso96 first,"
  Echo "choose the card uaegfx there, then start this again."
  Skip ende
EndIf
If EXISTS S:avs-launch
  Echo "AmigaVision gefunden / found."
  Assign >NIL: EXISTS Saves:
  If WARN
    Echo "Das Laufwerk Saves: fehlt. Bitte AmigaVision-Saves.hdf einbinden"
    Echo "(F11 -> Laufwerke -> DH1), dann das hier noch einmal starten."
    Echo "*NThe drive Saves: is missing. Please add AmigaVision-Saves.hdf"
    Echo "(F11 -> Drives -> DH1), then start this again."
    Skip ende
  EndIf
  If EXISTS Saves:custom-startup
    Search >NIL: Saves:custom-startup "Monitors/uaegfx"
    If NOT WARN
      Skip schon
    EndIf
  EndIf
  If EXISTS Saves:custom-startup
    Echo >>Saves:custom-startup ""
  Else
    Echo >Saves:custom-startup "; custom-startup"
  EndIf
  Echo >>Saves:custom-startup ";BEGIN Pi4000-RTG"
  Echo >>Saves:custom-startup "If EXISTS DEVS:Monitors/uaegfx"
  Echo >>Saves:custom-startup "  DEVS:Monitors/uaegfx >NIL:"
  Echo >>Saves:custom-startup "EndIf"
  Echo >>Saves:custom-startup ";END Pi4000-RTG"
  Search >NIL: Saves:custom-startup "END Pi4000-RTG"
  If WARN
    Skip fehler
  EndIf
  Echo "Saves:custom-startup ok"
  Skip fertig
EndIf
Search >NIL: S:Startup-Sequence "LoadMonDrvs"
If NOT WARN
  Skip selbst
EndIf
Search >NIL: S:Startup-Sequence "Monitors/~("
If NOT WARN
  Skip selbst
EndIf
Search >NIL: S:Startup-Sequence "Monitors/uaegfx"
If NOT WARN
  Skip schon
EndIf
If EXISTS S:User-Startup
  Search >NIL: S:User-Startup "Monitors/uaegfx"
  If NOT WARN
    Skip schon
  EndIf
EndIf
If EXISTS S:User-Startup
  Echo >>S:User-Startup ""
Else
  Echo >S:User-Startup "; User-Startup"
EndIf
Echo >>S:User-Startup ";BEGIN Pi4000-RTG"
Echo >>S:User-Startup "If EXISTS DEVS:Monitors/uaegfx"
Echo >>S:User-Startup "  DEVS:Monitors/uaegfx >NIL:"
Echo >>S:User-Startup "EndIf"
Echo >>S:User-Startup ";END Pi4000-RTG"
Search >NIL: S:User-Startup "END Pi4000-RTG"
If WARN
  Skip fehler
EndIf
Echo "S:User-Startup ok"
Lab fertig
Echo "*NFertig. Bitte den Amiga neu starten, dann in Prefs/ScreenMode"
Echo "einen Pi4000-Modus waehlen und speichern."
Echo "*NDone. Please restart the Amiga, then choose a Pi4000 mode in"
Echo "Prefs/ScreenMode and save it."
Skip ende
Lab schon
Echo "Ist schon eingetragen - nichts geaendert."
Echo "It is in there already - nothing changed."
Skip ende
Lab selbst
Echo "Dieses System laedt den Treiber schon selbst - nichts geaendert."
Echo "Kein RTG-Modus in Prefs/ScreenMode? Dann hilft Picasso96 neu"
Echo "installieren, Karte uaegfx."
Echo "*NThis system loads the driver by itself - nothing changed."
Echo "No RTG mode in Prefs/ScreenMode? Then install Picasso96 again,"
Echo "card uaegfx."
Skip ende
Lab fehler
Echo "FEHLER: die Startdatei konnte nicht geschrieben werden."
Echo "ERROR: could not write the startup file."
Lab ende
Echo ""
Ask "Return druecken / press Return"
""")
icon("RTG-Install.info", SCREEN, "C:IconX",
     ("WINDOW=CON:40/30/600/220/Pi4000 RTG/CLOSE",), stack=8192)

# ---- read me (de, en) -------------------------------------------------------
text("LIESMICH.txt", """
GRAFIKKARTE (RTG) BEI JEDEM START (Pi4000)
==========================================

Picasso96 mit der Karte "uaegfx" ist installiert, aber in Prefs/ScreenMode
fehlen die Pi4000-Modi? Dann laedt das System den Treiber beim Start nicht.
So ist es bei AmigaVision, das eine eigene Startdatei hat. RTG-Install
traegt den Treiber dort ein.

SO GEHT'S
---------
1. Picasso96 installieren, dabei die Karte "uaegfx" waehlen.
2. Den Ordner "tools" als Laufwerk einbinden: F11 -> Laufwerke -> ein
   freies DH -> [tools], dann Speichern (Neustart).
3. Auf der Workbench das Laufwerk "tools" oeffnen, darin
   "rtg-amigavision".
4. Doppelklick auf "RTG-Install", danach den Amiga neu starten.
5. In Prefs/ScreenMode einen Pi4000-Modus waehlen und speichern.

WAS ES TUT
----------
AmigaVision: ein kleiner Block in Saves:custom-startup. Den laesst auch ein
Update von AmigaVision in Ruhe. Das Laufwerk Saves: (AmigaVision-Saves.hdf)
muss eingebunden sein.
Andere Systeme ohne eigenes Laden: derselbe Block in S:User-Startup.
Workbench 3.1, 3.2 und andere laden den Treiber selbst: dann aendert es
nichts.
Zweimal starten schadet nicht.

WIEDER WEG
----------
Die Zeilen von ";BEGIN Pi4000-RTG" bis ";END Pi4000-RTG" loeschen.
""")
text("README.txt", """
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
""")
icon("LIESMICH.txt.info", PAGE, "SYS:Utilities/MultiView")
icon("README.txt.info", PAGE, "SYS:Utilities/MultiView")
print("ok", out)
