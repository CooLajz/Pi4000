/* #85: the menu's languages in the real bm_cfg.c: those of the kernel, files of
 * amiga/sys/lang beside and instead of them, and what bm-amiga.ini keeps.
 * SPDX-License-Identifier: MIT */
#include "bm_cfg_host.c"
#include <assert.h>
#include <stdio.h>
static const struct { const char *name, *text; } card[] = {
    { "FR.TXT", "\xEF\xBB\xBFlanguage = \"Mon fran\xC3\xA7""ais\"\r\n\"Off\" = \"Coup\xC3\xA9\"\r\n" },    /* somebody's own, with Notepad's mark: instead of the kernel's */
    { "nl.txt", "language = \"Nederlands\"\n\"Off\" = \"Uit\"\n" }, { "._nl.txt", "rubbish" }, { "de.txt", "\"Off\" = \"x\"\n" },
    { "empty.txt", "# nothing\n" }, { "readme.doc", "x" }, { "averyverylongname.txt", "\"Off\" = \"x\"\n" } };
static int have = 1;
int bm_fat_list(const char *p, int (*cb)(const bm_file_t *, void *), void *v)
{
    if (!have || strcmp(p, "amiga/sys/lang")) return -1;
    for (unsigned i = 0; i < sizeof card / sizeof *card; i++) { bm_file_t f; memset(&f, 0, sizeof f); strcpy(f.name, card[i].name); f.size = (uint32_t)strlen(card[i].text); cb(&f, v); }
    return 0;
}
int bm_fat_find(const char *p, bm_file_t *f)
{
    for (unsigned i = 0; i < sizeof card / sizeof *card; i++) if (!strcmp(p + 15, card[i].name)) { memset(f, 0, sizeof *f); strcpy(f->name, card[i].name); f->size = (uint32_t)strlen(card[i].text); return 0; }
    return -1;
}
int bm_fat_read(const bm_file_t *f, void *b, uint32_t n)
{
    for (unsigned i = 0; i < sizeof card / sizeof *card; i++) if (!strcmp(f->name, card[i].name)) memcpy(b, card[i].text, n < f->size ? n : f->size);
    return (int)f->size;
}
#define IS(code, txt) (lang_pick(code), !strcmp(bm_lang_tr("Off"), txt))
int main(void)
{
    lang_load(); lang_load();
    assert(nlangs == 4);                                                      /* es fr it, and nl */
    assert(IS("en", "Off") && bm_osd_lang_en() && IS("de", "Off") && !bm_osd_lang_en());
    assert(IS("it", "No") && bm_osd_lang_en() && !strcmp(bm_osd_lang_name(), "Italiano"));
    assert(IS("fr", "Coup\xE9") && !strcmp(bm_osd_lang_name(), "Mon fran\xE7""ais") && !strcmp(bm_lang_tr("Restart?"), "Restart?"));
    assert(IS("NL", "Uit"));
    /* a language whose file is gone: English, and the choice is kept until another is made */
    assert(IS("pl", "Off") && !strcmp(bm_osd_lang_name(), "English") && !strcmp(lang_want, "pl"));
    bm_osd_lang_step(1); assert(!strcmp(lang_want, "de") && !bm_osd_lang_en());
    for (int i = 0; i < 4; i++) { bm_osd_lang_step(1); assert(lang_sel == 2 + i && !strcmp(lang_want, langs[i].code)); }
    bm_osd_lang_step(1); assert(!strcmp(lang_want, "en") && !lang_sel);
    /* v2.04 (issue #90): and back again, from English to the last one */
    for (int i = 3; i >= 0; i--) { bm_osd_lang_step(-1); assert(lang_sel == 2 + i && !strcmp(lang_want, langs[i].code)); }
    bm_osd_lang_step(-1); assert(!strcmp(lang_want, "de")); bm_osd_lang_step(-1); assert(!strcmp(lang_want, "en") && !lang_sel);
    puts("ok");
    return 0;
}
