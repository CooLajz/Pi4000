# The menu in other languages

The menu speaks English, German, French, Italian and Spanish. Any other
language, or your own wording, can come from a text file. By katrav2.

## Choosing one

**F11 → Menu → Language** goes through all of them. **Save** keeps it:
`bm-amiga.ini` then says for example `lang=fr`.

## Your own file

1. Take one of [image/lang](../image/lang) as a start, for example
   `fr.txt`, or make an empty one (below).
2. Put it into `amiga/sys/lang` on the drive PI4000, from the PC or over the
   network share; make the folder if it is not there. The file's name is the language's code: `nl.txt`.
   A file named like a built-in language (`fr.txt`) replaces that one.
3. Restart the Pi: the files are read when it starts. Eight languages fit
   besides English and German.

## What is translated

Everything the menus write on the screen with a fixed text: the names of the
rows, most values, the hints at the bottom, the help pages, the update window
and the messages of WLAN, Bluetooth and the drives.

Not translated, they stay English:

- texts put together while the menu runs, when the whole of them is not in
  the file: for example a value with a number in it;
- texts with the version number in them;
- names: files, folders, networks, controllers and your setups stay as they are;
- the first start's screen (the card's data partition is made then, before
  any file can be read) and the file page in the browser.

The keyboard layout for typing (WLAN password, names) stays the English one
(US) with every language but German.

## Writing a file

The file is plain text in UTF-8, one text a line:

```
# a comment
language = "Français"
"Floppy drives" = "Lecteurs disquette"
"Enter = yes" = "Entrée = oui"
" free / " = " libre / "
```

- On the left the English text exactly as the menu shows it, spaces included;
  on the right the translation. `\"` is a quote, `\\` a backslash.
- An empty translation, or a text that is not in the file, stays English.
- A text is looked up as a whole: "Off" does not change "Off (restart)".
- The menu's font has the letters of Latin-1 with accents that French,
  Italian, Spanish, German and others need (é è ê à ç ô ì ò ù ñ ü ß ¿ ¡ ...);
  others show as `?`. Capitals with an accent are tight: the font has no room
  above them.
- Long translations may not fit: the column of the values is narrow.

**All texts to translate:** `tools/lang/extract.py > xx.txt` writes every
English text of the menu with an empty translation. After a new version,
`tools/lang/extract.py image/lang/fr.txt > fr-new.txt` keeps the translations
there are and adds the new texts empty. If a new version changes an
English text, its old translation no longer applies and that text is English
again until it is translated anew.

Corrections and new languages are welcome: please open an issue with the file.

How it works: `machine/arm/bm_lang.h`. The languages of `image/lang` are built into
the kernel (`scripts/gen-default-cfg.py`). Tests on the PC: `tests/test_lang.c`, `tests/test_lang_cfg.c`.
A picture of the menu in a language: `OSD_LANGFILE=image/lang/fr.txt
tools/tests/osd/run_osd_preview.sh` (needs `qemu-aarch64`).
