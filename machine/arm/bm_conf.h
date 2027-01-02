/* bm_conf.h - Pi4000 v2.04: whole configurations of the Amiga under names of
 * one's own (F11 -> Configurations): one for Workbench, one for A500 games.
 *
 * Each is a file, amiga/config/setups/NAME.uae: a copy of A4000.uae and, as
 * "bm_ini_KEY=" lines, those settings of bm-amiga.ini that belong to a machine
 * (cf_keys). What belongs to the Pi and its user - WLAN, Bluetooth, language,
 * sound output, volumes, mouse, Pi clock, log - stays as it is.
 *
 * Pi4000 itself still starts with A4000.uae and nothing else. Changing over
 * copies the file there once the Amiga's drives are quiet, and restarts the
 * Pi. A4000.uae's bm_setup= says where it came from. A configuration changes
 * only when it is saved again under its name, or when "Save" is told to
 * (v2.09, bm_cf_update_restart). Included by bm_cfg.c.
 * SPDX-License-Identifier: MIT
 */
#define CF_MAX   16
#define CF_NAME  24                              /* bytes, Latin-1 as in bm_fat.c */
#define CF_DIR   "amiga/config/setups"
#define CF_PRE   "bm_ini_"
static char cf_names[CF_MAX][NAME_N];            /* without ".uae" */
static volatile int cf_n;
static int  cf_run = -1, cf_diff;                /* the one A4000.uae came from; changed since */
static char cf_miss[PATH_N];                     /* cf_check: what is not on the card */
static char cf_go[NAME_N];                       /* changing over to this one (bm_off_service) */
static volatile int cf_err;                      /* the last change over: 0, else what went wrong */

static const char *const cf_keys[] = { "cpu", "chipspeed", "identify", "turbo", "realfloppy", "stereo", "pseudostereo",
                                       "stereodelay", "filter", "smoothscroll", "cd0auto", "usbauto", "rtg32", "joy4",
                                       "pad_setup", "pad_named", "pad_fire", "pad_fire2", "pad_up", "pad_auto", "pad_rate", "pad_port", "pad_cd32" };
#define CF_KEYS ((int)(sizeof cf_keys / sizeof cf_keys[0]))
#define CF_PAD  14                               /* from here on the controller's */
_Static_assert(CF_KEYS == CF_PAD + 9, "pad_setup is no. CF_PAD");
/* Which of a file's controller lines count: 1 its setup, by the name in v and
   as that setup is now; 0 the rows as they are written; -1 none, as the numbers
   of the buttons have meant others since ("Assign all"), or it has none */
static int cf_pad(const char *t, char *v)
{
    char b[8];
    kv_get(t, CF_PRE "pad_setup", v, 64);
    if (v[0] && bm_pp_find(v) >= 0) return 1;
    kv_get(t, CF_PRE "pad_named", b, sizeof b);
    return b[0] && atoi_s(b) == (pm_named != 0) ? 0 : -1;
}

static void cf_path(char *p, int n, const char *name)
{
    scopy(p, CF_DIR "/", n); sappend(p, name, n); sappend(p, ".uae", n);
}
/* takes the lines out whose key begins with pre */
static void kv_drop(char *t, uint32_t *len, const char *pre)
{
    const int pl = (int)strlen(pre);
    uint32_t o = 0;
    for (uint32_t i = 0; i < *len; ) {
        uint32_t e = i, q = i;
        while (e < *len && t[e] != '\n') e++;
        if (e < *len) e++;
        while (q < e && (t[q] == ' ' || t[q] == '\t')) q++;
        if (!(q + (uint32_t)pl <= e && ieqn(t + q, pre, pl))) { memmove(t + o, t + i, e - i); o += e - i; }
        i = e;
    }
    *len = o; t[o] = 0;
}
static int cf_cb(const bm_file_t *f, void *v)
{
    (void)v;
    int l = (int)strlen(f->name), i = cf_n;
    if (f->is_dir || l < 5 || !ieq(f->name + l - 4, ".uae") || f->name[0] == '.' || f->name[0] == '_' || f->size > CFG_CAP - 1024u) return 0;
    char nm[NAME_N];
    scopy(nm, f->name, sizeof nm); nm[l - 4] = 0;
    for (; i > 0; i--) {                                    /* in order of their names */
        const char *a = nm, *b = cf_names[i - 1];
        while (*a && lc(*a) == lc(*b)) { a++; b++; }
        if ((unsigned char)lc(*a) >= (unsigned char)lc(*b)) break;
        scopy(cf_names[i], cf_names[i - 1], NAME_N);
    }
    scopy(cf_names[i], nm, NAME_N);
    cf_n++;
    return cf_n >= CF_MAX;
}
static int cf_find(const char *name) { for (int i = 0; i < cf_n; i++) if (ieq(cf_names[i], name)) return i; return -1; }
static char *cf_read(const char *name, uint32_t *len)       /* bm_free() it */
{
    char p[PATH_N];
    bm_file_t f;
    cf_path(p, sizeof p, name);
    if (bm_fat_find(p, &f) || f.is_dir || f.size > CFG_CAP - 1024u) return NULL;
    char *t = bm_alloc(CFG_CAP);
    if (!t) return NULL;
    if (bm_fat_read(&f, t, f.size) != (int)f.size) { bm_free(t); return NULL; }
    t[f.size] = 0; *len = f.size;
    return t;
}
/* the drives of a .uae, whatever their order */
static uint32_t cf_drives(const char *t)
{
    uint32_t sum = 0;
    for (const char *p = t; *p; ) {
        const char *e = p, *q = p;
        while (*e && *e != '\n') e++;
        while (*q == ' ' || *q == '\t') q++;
        if (ieqn(q, "hardfile", 8) || ieqn(q, "filesystem2=", 12)) {
            uint32_t h = 2166136261u;
            for (; q < e && *q != '\r'; q++) h = (h ^ (uint8_t)lc(*q)) * 16777619u;
            sum += h;
        }
        p = *e ? e + 1 : e;
    }
    return sum;
}
/* what the menu shows now against the file. Not the disks in DF0-DF3 and CD0,
   which change while playing, nor the volume. A line the file does not have is
   no difference: it may be somebody's own .uae. */
static int cf_differs(const char *name, const int disp[BMD_N])
{
    uint32_t n;
    char *t = cf_read(name, &n), a[PATH_N], b[PATH_N];
    if (!t) return 0;
    const cfg_t *c = &cfgs[cur_cfg];
    msys_t m;
    sys_from_text(&m, t);
    int d = m.kick != msys.kick || m.ecs != msys.ecs || m.ntsc != msys.ntsc || m.chip_kb != msys.chip_kb || m.z2_mb != msys.z2_mb;
    d |= cf_drives(t) != cf_drives(c->text);
    d |= kv_int(t, "nr_floppies", nfloppy) != nfloppy || kbjoy_from_text(t) != bm_kbjoy_layout;
    for (int i = 0; disp && i < BMD_N; i++) d |= i != BMD_VOLUME && kv_int(t, disp_keys[i], disp[i]) != disp[i];
    const int pad = cf_pad(t, a);
    if (pad == 1) d |= bm_pp_current() != bm_pp_find(a) || bm_pp_changed();
    for (int i = 0; i < (pad ? CF_PAD : CF_KEYS); i++) {
        char k[40];
        path2(k, sizeof k, CF_PRE, cf_keys[i]);
        if (!kv_has(t, k) || (i == CF_PAD && bm_pp_current() < 0)) continue;       /* a setup since deleted */
        kv_get(t, k, a, sizeof a);
        ini_live(cf_keys[i], b);
        d |= !ieq(a, b);
    }
    bm_free(t);
    return d;
}
/* the list for the menu, read when the area is looked at */
void bm_cf_scan(const int disp[BMD_N])
{
    cf_n = 0; cf_run = -1; cf_diff = 0;
    if (!bm_osd_sd_ok() || cur_cfg < 0) return;
    bm_fat_list(CF_DIR, cf_cb, NULL);
    char v[NAME_N];
    kv_get(cfgs[cur_cfg].text, "bm_setup", v, sizeof v);
    if (v[0]) cf_run = cf_find(v);
    if (cf_run >= 0) cf_diff = cf_differs(cf_names[cf_run], disp);
}
int bm_cf_count(void) { return cf_n; }
const char *bm_cf_name(int i) { return i >= 0 && i < cf_n ? cf_names[i] : ""; }
int bm_cf_running(void) { return cf_run; }
int bm_cf_changed(void) { return cf_diff; }
int bm_cf_find(const char *name) { return cf_find(name); }
int bm_cf_error(void) { return cf_err; }

static int cf_store(const char *nm, const int disp[BMD_N]);
/* Everything as "Save" does it, and a copy under this name. No restart: what
   needs one waits for it, as the menu says. 0, -1 no name, -2 all places
   taken, below that: not written */
int bm_cf_save(const char *name, const int disp[BMD_N])
{
    char nm[CF_NAME + 1];
    int n = 0;
    while (*name == ' ' || *name == '.' || *name == '_') name++;      /* such files are hidden */
    for (; *name && n < CF_NAME; name++) if ((uint8_t)*name >= 32 && !strchr("\\/:*?\"<>|", *name)) nm[n++] = *name;
    while (n > 0 && (nm[n - 1] == ' ' || nm[n - 1] == '.')) n--;
    nm[n] = 0;
    if (!n) return -1;
    if (!bm_osd_sd_ok() || cur_cfg < 0) return -3;
    if (cf_find(nm) < 0 && cf_n >= CF_MAX) return -2;
    return cf_store(nm, disp);
}
/* v2.09 (issue #117): "Save" for the configuration that runs as well, and a
   restart if the system changed, as bm_osd_save_restart. Its file's own name,
   which may be longer than one typed here. Below 0: not written */
int bm_cf_update_restart(const int disp[BMD_N])
{
    char nm[NAME_N];
    if (!bm_osd_sd_ok() || cur_cfg < 0 || cf_run < 0) return -3;
    scopy(nm, cf_names[cf_run], sizeof nm);                 /* cf_store reads the list again */
    int rc = cf_store(nm, disp);
    if (rc || !bm_osd_needs_restart()) return rc;
    kprintf("[BM-CFG] restarting\n");
    bm_pi_reboot();
}
static int cf_store(const char *nm, const int disp[BMD_N])
{
    char p[PATH_N];
    cfg_t *c = &cfgs[cur_cfg];
    char *t = bm_alloc(CFG_CAP);
    if (!t) return -4;
    char was[NAME_N];
    kv_get(c->text, "bm_setup", was, sizeof was);
    kv_set(c->text, &c->len, CFG_CAP, "bm_setup", nm);
    int rc = save_all(disp);
    if (!rc) {
        uint32_t len = c->len;
        memcpy(t, c->text, len + 1);
        kv_drop(t, &len, "bm_setup");
        kv_drop(t, &len, CF_PRE);
        for (int i = 0; i < CF_KEYS; i++) {
            char k[40], v[64];
            path2(k, sizeof k, CF_PRE, cf_keys[i]);
            ini_live(cf_keys[i], v);
            kv_set(t, &len, CFG_CAP, k, v);
        }
        bm_file_t f;
        cf_path(p, sizeof p, nm);
        if (len > CFG_CAP - 1024u) rc = -8;
        else if (bm_fat_find(p, &f)) {
            char fn[NAME_N + 8];
            path2(fn, sizeof fn, nm, ".uae");
            if (bm_fat_find(CF_DIR, &f)) bm_fat_create("amiga/config", "setups", 1, &f);
            if (bm_fat_create(CF_DIR, fn, 0, &f)) rc = -9;
        }
        if (!rc && bm_fat_rewrite(&f, t, len)) rc = -10;
        kprintf("[BM-CFG] configuration \"%s\": %d\n", nm, rc);
    }
    if (rc) kv_set(c->text, &c->len, CFG_CAP, "bm_setup", was);
    bm_free(t);
    bm_cf_scan(disp);
    return rc;
}
int bm_cf_delete(int i)
{
    char p[PATH_N];
    if (i < 0 || i >= cf_n) return -1;
    cf_path(p, sizeof p, cf_names[i]);
    int rc = bm_fat_delete(p);
    kprintf("[BM-CFG] configuration \"%s\" deleted: %d\n", cf_names[i], rc);
    return rc;
}
/* is all of it on the card? The first thing that is not, "" when nothing is missing */
const char *bm_cf_check(int i)
{
    uint32_t n;
    char *t = i >= 0 && i < cf_n ? cf_read(cf_names[i], &n) : NULL, v[PATH_N];
    bm_file_t f;
    cf_miss[0] = 0;
    if (!t) { scopy(cf_miss, bm_cf_name(i), sizeof cf_miss); return cf_miss; }
    kv_get(t, "kickstart_rom_file", v, sizeof v);
    if (v[0] && v[0] != ':' && !ieq(v, "aros") && kick_resolve(v, t) == -2) {
        char p[PATH_N + 12];
        const char *b = v;
        for (const char *q = v; *q; q++) if (*q == '/' || *q == '\\' || *q == ':') b = q + 1;
        path2(p, sizeof p, "amiga/rom/", b);
        if (bm_fat_find(p, &f)) scopy(cf_miss, p, sizeof cf_miss);
    }
    for (const char *p = t; *p && !cf_miss[0]; ) {
        const char *e = p, *q = p, *path;
        int pn, kind = 0;
        while (*e && *e != '\n') e++;
        while (*q == ' ' || *q == '\t') q++;
        for (int u = 0; u < BM_HD_N && !kind; u++) kind = hdf_line_is(q, u, &path, &pn);
        if (kind) {                                         /* as bm_hd.c finds it */
            const char *dir = kind == 2 ? "amiga/hdd/" : "amiga/hdf/";
            int b = 0;
            if (!(pn > 10 && ieqn(path, dir, 10))) for (int k = 0; k < pn; k++) if (path[k] == '/' || path[k] == '\\' || path[k] == ':') b = k + 1;
            char w[PATH_N];
            scopy(v, path + b, pn - b + 1 < (int)sizeof v ? pn - b + 1 : (int)sizeof v);
            if (pn > 10 && ieqn(path, dir, 10)) scopy(w, v, sizeof w); else path2(w, sizeof w, dir, v);
            if (bm_fat_find(w, &f) || !!f.is_dir != (kind == 2)) scopy(cf_miss, w, sizeof cf_miss);
        }
        p = *e ? e + 1 : e;
    }
    bm_free(t);
    return cf_miss;
}
const char *bm_cf_missing(void) { return cf_miss; }
/* change over: core 2 does it once the Amiga's drives are quiet, as when switching off */
void bm_cf_start(int i)
{
    if (off_state || i < 0 || i >= cf_n) return;
    scopy(cf_go, cf_names[i], sizeof cf_go);
    cf_err = 0;
    bm_osd_shutdown();
}
int bm_cf_going(void) { return cf_go[0] != 0; }
/* the file becomes A4000.uae and its bm_ini_ lines go to bm-amiga.ini. Both
   texts are made first; A4000.uae is written last, it is what decides. */
static int cf_apply(const char *name)
{
    uint32_t n;
    char *t = cf_read(name, &n);
    if (!t) return -3;
    char *ini = ini_text ? bm_alloc(INI_CAP) : NULL;
    if (!ini) { bm_free(t); return -4; }
    cfg_t *c = &cfgs[cur_cfg];
    uint32_t in = ini_len;
    char k[40], v[PATH_N];
    int rc = 0;
    memcpy(ini, ini_text, in + 1);
    const int pad = cf_pad(t, v);
    if (pad == 1) pp_to_text(bm_pp_find(v), ini, &in);
    if (!pad) kv_set(ini, &in, INI_CAP, "pad_setup", "");
    for (int i = 0; i < (pad ? CF_PAD : CF_KEYS); i++) {
        path2(k, sizeof k, CF_PRE, cf_keys[i]);
        if (!kv_has(t, k) || i == CF_PAD || i == CF_PAD + 1) continue;             /* pad_setup, pad_named */
        kv_get(t, k, v, sizeof v);
        kv_set(ini, &in, INI_CAP, cf_keys[i], v);
    }
    kv_drop(t, &n, CF_PRE);
    if (kv_has(c->text, disp_keys[BMD_VOLUME])) {           /* how loud is the room's affair */
        kv_get(c->text, disp_keys[BMD_VOLUME], v, sizeof v);
        kv_set(t, &n, CFG_CAP, disp_keys[BMD_VOLUME], v);
    }
    kv_set(t, &n, CFG_CAP, "bm_setup", name);
    char p[PATH_N];
    bm_file_t f, g;
    path2(p, sizeof p, "amiga/config/", c->file);
    bm_fat_invalidate();
    if (bm_fat_find(p, &f)) rc = -5;
    else if (bm_fat_find("amiga/dat/bm-amiga.ini", &g)) rc = -6;
    else if (bm_fat_rewrite(&g, ini, in)) rc = -7;
    else if (bm_fat_find(p, &f) || bm_fat_rewrite(&f, t, n)) rc = -8;
    if (rc <= -7) bm_fat_rewrite(&g, ini_text, ini_len);    /* back, as far as the card lets us */
    if (rc == -8) bm_fat_rewrite(&f, c->text, c->len);
    if (!rc) {
        msys_t m;
        sys_from_text(&m, t);
        sync_hdmi(m.ntsc);                                  /* now, or the next start would restart once more */
    }
    bm_free(ini); bm_free(t);
    return rc;
}
/* bm_off_service, the drives quiet and the floppies written: restarts, or says why not */
static void cf_change(void)
{
    int rc = cf_apply(cf_go);
    kprintf("[BM-CFG] changing over to configuration \"%s\": %d\n", cf_go, rc);
    if (!rc) {
        extern void bm_log_flush(void) __attribute__((weak));
        if (bm_log_flush) bm_log_flush();
        bm_pi_reboot();
    }
    cf_go[0] = 0;
    cf_err = rc;
    off_state = 0;
}
