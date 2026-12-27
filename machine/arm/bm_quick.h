/* bm_quick.h - Pi4000 v1.77: quick start (F11 -> System -> Quick start, on
 * unless switched off; bm-amiga.ini quickstart=).
 *
 * The first start on a Pi is a normal one: the firmware looks for boards on
 * top of the Pi and for a PoE fan, a silent monitor is waited for up to 2 s, and
 * the Amiga is switched on when the USB devices are there. What was found is
 * noted, with the Pi's serial number (bm-amiga.ini hw=). From the next start on
 * nothing that is known is looked for again: with nothing on top of the Pi the
 * firmware leaves that search out (two lines in config.txt), the monitor gets
 * half a second, and the Amiga starts while USB comes up.
 * The card in another Pi: normal once, noted anew. Switched off: normal always,
 * and forgotten, so that switching it on again looks again - after a fan was
 * put on, for example.
 *
 * Only called while core 0 is alone with the card: it goes to the boot
 * partition and back. Included by bm_cfg.c. SPDX-License-Identifier: MIT */
#ifndef AGA_PI5
#define QS_NOTE "# Pi4000 quick start: nothing is on top of this Pi, not looked for (F11, System)"
static const char *const qs_line[3] = { QS_NOTE, "force_eeprom_read=0", "disable_poe_fan=1" };
#endif
static int qs_on = 1;                    /* the setting */
static int qs_fast;                      /* this start is a quick one */
extern void bm_board_look(char *serial, int n, int *extra);      /* bm_log.c: the device tree */

int  bm_osd_quick(void) { return qs_on; }
void bm_osd_quick_set(int on) { qs_on = !!on; }
int  bm_quick_fast(void) { return qs_fast; }

#ifdef AGA_PI5                           /* the Pi 500's firmware is set in other ways */
static void quick_start(void) {}
#else
/* the lines in config.txt, there (1) or not (0): returns 1 when the text was
   changed. They go above the first [section], where they count for every Pi;
   taken out are only those below the note - the same lines set by hand stay. */
static int qs_has(const char *t) { return strstr(t, QS_NOTE) != 0; }
static int qs_edit(char *t, uint32_t *len, uint32_t cap, int want)
{
    char *at = strstr(t, QS_NOTE);
    if ((at != 0) == !!want) return 0;
    if (!want) {
        char *e = at;
        for (int i = 0; i < 3; i++) {
            uint32_t n = (uint32_t)strlen(qs_line[i]);
            if (strncmp(e, qs_line[i], n) || (e[n] && e[n] != '\r' && e[n] != '\n')) break;
            e += n;
            if (*e == '\r') e++;
            if (*e == '\n') e++;
        }
        memmove(at, e, (size_t)(t + *len - e) + 1u);
        *len -= (uint32_t)(e - at);
        return 1;
    }
    char b[200];
    uint32_t n = 0;
    const char *nl = strstr(t, "\r\n") ? "\r\n" : "\n";
    for (int i = 0; i < 3; i++) {
        for (const char *s = qs_line[i]; *s; s++) b[n++] = *s;
        for (const char *s = nl; *s; s++) b[n++] = *s;
    }
    uint32_t p = 0;
    while (p < *len && t[p] != '[') {                  /* a line that begins with [ */
        while (p < *len && t[p] != '\n') p++;
        if (p < *len) p++;
    }
    if (p >= *len) return 0;                           /* no section: not our config.txt */
    if (*len + n + 1u > cap) return 0;
    memmove(t + p + n, t + p, *len - p + 1u);
    memcpy(t + p, b, n);
    *len += n;
    return 1;
}
static int qs_config(int want, int *had)               /* 0: done or nothing to do */
{
    bm_file_t f;
    int rc = -1;
    *had = 0;
    if (bm_fat_mount(1) == 0 && bm_fat_find("config.txt", &f) == 0 && f.size < 12000u) {
        uint32_t len = (uint32_t)f.size, cap = len + 256u;
        char *t = bm_alloc(cap);
        if (t && bm_fat_read(&f, t, len) == (int)len) {
            t[len] = 0;
            *had = qs_has(t);
            rc = want < 0 ? 0 : qs_edit(t, &len, cap, want) ? bm_fat_rewrite(&f, t, len) : 0;
        }
        if (t) bm_free(t);
    }
    bm_fat_mount(2);
    return rc;
}
static void qs_store(const char *hw)
{
    bm_file_t f;
    kv_set(ini_text, &ini_len, INI_CAP, "hw", hw);
    if (!bm_fat_find("amiga/dat/bm-amiga.ini", &f)) bm_fat_rewrite(&f, ini_text, ini_len);
}

/* once a start, before anyone else uses the card */
static void quick_start(void)
{
    char c[64], id[40], want[48];
    int extra = 0, had;
    qs_fast = 0;
    if (!ini_text) return;                             /* no settings: nothing known */
    kv_get(ini_text, "quickstart", c, sizeof c);
    qs_on = !(ieq(c, "off") || ieq(c, "aus") || ieq(c, "0"));
    kv_get(ini_text, "hw", c, sizeof c);
    if (!qs_on) {
        if (c[0] && c[0] != '-') { qs_config(0, &had); qs_store("-"); }
        kprintf("[BM-CFG] quick start: off\n");
        return;
    }
    bm_board_look(id, sizeof id, &extra);
    int n = (int)strlen(id);
    if (!strncmp(c, id, (size_t)n) && c[n] == ' ') {   /* known: "<serial> none" or "<serial> board" */
        qs_fast = 1;
        qs_config(!strcmp(c + n + 1, "none"), &had);   /* also after a config.txt was replaced */
        kprintf("[BM-CFG] quick start: this Pi is known (on top: %s)\n", c + n + 1);
        return;
    }
    if (qs_config(-1, &had)) return;
    if (had) {                                         /* another Pi's: the firmware did not look this time */
        qs_config(0, &had);
        kprintf("[BM-CFG] quick start: another Pi - it is looked at in the next start\n");
        return;
    }
    memcpy(want, id, (size_t)n);
    strcpy(want + n, extra ? " board" : " none");
    qs_config(!extra, &had);
    qs_store(want);
    kprintf("[BM-CFG] quick start: first start on this Pi, on top: %s - quick from the next one\n", want + n + 1);
}
#endif
