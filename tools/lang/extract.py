#!/usr/bin/env python3
"""Pi4000: the English texts of the menu, for a language file (machine/arm/bm_lang.h).

    tools/lang/extract.py > template.txt          every text, the translations empty
    tools/lang/extract.py image/lang/fr.txt       the same, with fr.txt's translations
                                                  kept and the new texts added empty

Where the texts are found: the English side of `en ? "..." : "..."` (the menu
code's way to say a text in English or German), the English tables (the rows'
names, the help pages, the update's errors ...), the WLAN's and Bluetooth's
messages. Texts with the version number in them are left out: they change with
every version. SPDX-License-Identifier: MIT"""
import glob, os, re, sys

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
STR = r'"(?:[^"\\]|\\.)*"'
SEQ = rf'{STR}(?:\s*{STR})*'
COND = r'(?:osd_en\(\)|lang_en|\ben|\be|bm_osd_lang_en\(\))'
PAIR = re.compile(rf'{COND}\s*\?\s*({SEQ}|{STR}\s*BM_VERSION[^:]*)\s*:')
TABLE = re.compile(r'\*const\s+(en|ken|ren|enl|hen|ten|enm|e_)\s*(?:\[[^\]]*\])+\s*=\s*\{(.*?)\};?\s*(?:static|\n\s*(?:const|int|s =|\w))', re.S)
LABELS = re.compile(r'static const char \*const osd_label\[OI_N\] = \{(.*?)\n\};', re.S)
WLAN = re.compile(rf'\bL\(({STR}),')
BT = re.compile(rf'\bsay\({STR},\s*({STR}),')
# shown, but not in one of the forms above
MORE = ["Enter", "Pause - Shift+F11 goes on", "Running", "Update finished", "Please restart the Pi",
        "search done", "nothing found", "connected, pairing...", "connected", "Screenshot: error"]

def unc(lit):
    """the text of C string literals put together"""
    out = ''
    for m in re.finditer(STR, lit):
        s = m.group(0)[1:-1]
        s = re.sub(r'\\x([0-9A-Fa-f]{2})', lambda x: chr(int(x.group(1), 16)), s)
        s = re.sub(r'\\([0-7]{1,3})', lambda x: chr(int(x.group(1), 8)), s)
        s = s.replace('\\"', '"').replace('\\\\', '\\').replace('\\n', '\n')
        out += s
    return out

def texts():
    seen, out = set(), []
    def add(t, where):
        if t and t not in seen and not t.isspace() and t not in ('en', '{"en":true}'):
            seen.add(t); out.append((t, where))
    for f in sorted(glob.glob(os.path.join(TOP, 'machine/arm/*.[ch]'))):
        s = open(f, encoding='latin-1').read()
        name = os.path.basename(f)
        if name in ('bm_net.c', 'bm_mkfs.c'): continue          # not shown in the menu: the share's answers, the first start
        m = LABELS.search(s)
        if m:
            for x in re.finditer(STR, m.group(1)): add(unc(x.group(0)), name + ': menu rows')
        for m in PAIR.finditer(s):
            if 'BM_VERSION' not in m.group(1): add(unc(m.group(1)), name)
        for m in TABLE.finditer(s):
            for x in re.finditer(STR, m.group(2)): add(unc(x.group(0)), name + ': ' + m.group(1))
        if name == 'bm_wlan.c':
            for m in WLAN.finditer(s): add(unc(m.group(1)), name)
        if name == 'bm_bt.c':
            for m in BT.finditer(s): add(unc(m.group(1)), name)
    for t in MORE: add(t, 'more')
    return out

def q(t):
    return '"' + t.replace('\\', '\\\\').replace('"', '\\"') + '"'

def old_file(path):
    have, name = {}, ''
    for line in open(path, encoding='utf-8'):
        line = line.strip()
        m = re.match(r'language\s*=\s*"(.*)"\s*$', line)
        if m: name = m.group(1)
        m = re.match(r'"((?:[^"\\]|\\.)*)"\s*=\s*"((?:[^"\\]|\\.)*)"\s*$', line)
        if m:
            k = m.group(1).replace('\\"', '"').replace('\\\\', '\\')
            v = m.group(2).replace('\\"', '"').replace('\\\\', '\\')
            have[k] = v
    return name, have

def main():
    name, have = old_file(sys.argv[1]) if len(sys.argv) > 1 else ('', {})
    print('# Pi4000: the menu in another language. Save as amiga/sys/lang/<code>.txt (UTF-8),')
    print('# then F11 > Menu > Language. On the left the English text exactly as the menu shows it,')
    print('# spaces included; right its translation. An empty one stays English.')
    print('# Made by tools/lang/extract.py; machine/arm/bm_lang.h says more.')
    print('language = %s' % q(name or 'My language'))
    last = None
    for t, where in texts():
        if where != last: print('\n# %s' % where); last = where
        print('%s = %s' % (q(t), q(have.get(t, ''))))

main()
