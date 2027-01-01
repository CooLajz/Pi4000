# USB sticks

A USB stick can be used in two ways, also at the same time:

1. **Its disk images are used like those on the SD card** (v2.05): hard disks
   (`.hdf`), CDs and floppies. The Amiga can start from such a hard disk.
2. **It is a drive of its own on the Amiga, `USB0:`** (v1.57), to copy files
   from it.

Pi 4, Pi 400 and Pi 500. Not on the Pi 3 and the Zero 2 W yet.

## Hard disks, CDs and floppies from the stick (Beta, v2.05)

Put the images onto a FAT32 or exFAT stick, in the same folders as on the
card, or simply at the top of the stick:

| Images | Folder on the stick | Where to choose them |
|---|---|---|
| Hard disks (`.hdf`) | `amiga/hdf`, or one folder deeper; or the top | F11 → Drives → DH0–DH15 |
| CDs (`.iso`, `.cue`, `.bin`, `.chd`) | `amiga/iso`, or one folder deeper; or the top | F11 → Drives → CD0 |
| Floppies (`.adf`) | `amiga/adf` with its folders; without that folder: the top | F12 → **[USB stick]** |

In F11 they are in the same list as those on the card, with **`USB:`** in
front: `USB: Workbench.hdf`. In F12 the stick is the first entry, like a
folder; Backspace goes back to the card.

**Starting the Amiga from the stick:** choose the image for DH0, Save,
restart. The SD card stays in the Pi: Pi4000 itself, the Kickstarts and the
settings are on it. The stick can then be moved to another Pi with Pi4000, with
the whole Amiga system on it.

- **Hard disks on the stick can be written to**, like those on the card.
  Floppies and CDs on the stick are read only.
- If something on the stick is set as a drive, the start waits for the stick
  for some seconds. Without a stick the Amiga starts with what is on the card,
  and F11 shows `USB: Workbench.hdf (missing)`. The setting stays: plug the
  stick in and restart.
- **Do not pull the stick while the Amiga uses a hard disk on it.** As on a
  real Amiga, what is being written at that moment is lost, and the file system
  in the image can be damaged. If it does happen: plug the *same* stick in
  again, and the drive goes on. A different stick is never written to in its
  place.
- Before pulling the stick wait a few seconds after the last write, or switch
  the Pi off with F11.
- F11 → Configurations remembers images on the stick too.
- Hard disks made of a folder (`amiga/hdd`) work on the card only.
- A stick is often slower than a good SD card, above all when writing.

> **New and not tried on a real Pi yet.** Tested on the PC and in QEMU. Use a
> copy of your hard disk image at first.

## The stick as a drive: USB0:

Pi4000 shows the stick on the Amiga as **USB0:**. Its
volume carries the stick's name (its label), and the Workbench shows an icon
for it as soon as it is mounted – like a disk put into a drive.

## Mounting and ejecting

**F11 → Drives → USB stick**

| The row shows | Enter (or ← →) |
|---|---|
| `no stick` | – |
| `7.4 GB: mount` | mounts the stick: USB0: appears on the Workbench |
| `MYSTICK: eject` | ejects it: the volume goes, the stick can be pulled |
| `MYSTICK: in use` | – a hard disk or CD on the stick is in use, so it cannot be ejected |
| `no FAT32/exFAT` | – the stick has another file system |

**F11 → Drives → USB automatic: On** mounts a stick by itself as soon as it
is plugged in. It is saved with *Save* (`usbauto=on` in `bm-amiga.ini`).

> **Always eject the stick in the menu before pulling it out.** Pulled while
> the Amiga reads from it, a copy breaks off. (Pi4000 notices a pulled stick
> and lets go of USB0: by itself – nothing hangs.)

## What works

- FAT32 and exFAT – as sticks come from the shop or a PC; with a partition
  table or without (formatted as a whole)
- `USB0:` is read-only for now: copying *from* the stick to the Amiga's drives works,
  writing to `USB0:` answers "disk is write-protected"
- one stick at a time; on the Pi 4 in any of its USB sockets, also behind a hub

Not supported: FAT16 (sticks up to 2 GB formatted that way – reformat as
FAT32), sticks with an Amiga file system (FFS, PFS3), card readers with
several slots (the first card only), sector sizes other than 512 bytes.

## Something is wrong?

Switch on F11 → System → Log and plug the stick in: `amiga/sys/log.txt` shows
lines beginning with `[USB]` – what the stick is, its size, and why it could
not be mounted.
