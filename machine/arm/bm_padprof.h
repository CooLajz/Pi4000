/* bm_padprof.h - Pi4000 v1.76: controller setups under names of one's own
 * (F11 -> Controller): one for shooters with autofire, one for racing without.
 * What belongs to one: fire, fire 2, jump and autofire, the autofire rate,
 * the Amiga port, and the CD32 pad's switch. The menu button
 * does not: whoever has only the controller would lose the menu with it. Nor
 * does what "Assign all" learned (bm_padmap.h): that is the controller's, not
 * the game's.
 *
 * bm-amiga.ini: padset1= to padset8=: "ab-d1000 Name", a letter for each
 * button as in padmap1=, then rate, port 1, CD32 pad and whether the numbers are
 * the names' (after a controller setup) or the controller's own; pad_setup= is
 * the name of the one chosen. Included by bm_cfg.c.
 * SPDX-License-Identifier: MIT
 */
#define PP_N      8
#define PP_NAME   20                    /* bytes of UTF-8 */
#define PP_ROWS   4
struct padprof { char name[PP_NAME + 1]; uint8_t b[PP_ROWS], rate, port1, cd32, named; };
static struct padprof pps[PP_N];
static int pp_n, pp_cur = -1;           /* how many, and the one chosen; -1: none */
static volatile int *const pp_row[PP_ROWS] = {
    &bm_pad_fire, &bm_pad_fire2, &bm_pad_up, &bm_pad_auto };

int bm_pp_count(void) { return pp_n; }
int bm_pp_current(void) { return pp_cur; }
const char *bm_pp_name(int i) { return i >= 0 && i < pp_n ? pps[i].name : ""; }

static void pp_take(struct padprof *p)                 /* what is set now */
{
    for (int i = 0; i < PP_ROWS; i++) { int v = *pp_row[i]; p->b[i] = (uint8_t)(v >= 1 && v <= 32 ? v : 0); }
    p->rate = (uint8_t)(bm_pad_rate >= 0 && bm_pad_rate <= 2 ? bm_pad_rate : 1);
    p->port1 = bm_pad_port1 != 0; p->cd32 = bm_pad_cd32 != 0; p->named = pm_named != 0;
}
/* a setup as it reads with the numbers in force now: it may have been saved
   before the controller got its names, or after */
static void pp_now(const struct padprof *p, struct padprof *o)
{
    *o = *p;
    o->named = pm_named != 0;
    if (o->named == p->named) return;
    if (p->named) {                                    /* names -> the controller's own */
        uint8_t src[BM_PADSET_N];
        pm_base(bm_ps_kind, src);
        for (int i = 0; i < PP_ROWS; i++) if (o->b[i] >= 1 && o->b[i] <= PM_BUTTONS) o->b[i] = src[o->b[i] - 1];
        return;
    }
    const struct padmap *m = pm_find(pm_first_key);
    for (int i = 0; !m && i < PM_MAPS; i++) if (padmaps[i].key) m = &padmaps[i];
    int stay = p->b[0] == 1 && p->b[1] == 2;           /* cross and circle, as bm_padset_put has it */
    for (int i = 0; i < PP_ROWS; i++) {
        int n = p->b[i], k = 0, taken = 0;
        if (!n || !m || (stay && i < 2)) continue;
        for (int q = 0; q < BM_PADSET_N; q++) if (m->src[q] == n) { taken = 1; if (q < PM_BUTTONS && !k) k = q + 1; }
        if (!taken && n > PM_BUTTONS) k = n;
        o->b[i] = (uint8_t)(k ? k : i < 2 ? i + 1 : 0);
    }
}
static int pp_same(const struct padprof *a, const struct padprof *b)
{ return !memcmp(a->b, b->b, PP_ROWS) && a->rate == b->rate && a->port1 == b->port1 && a->cd32 == b->cd32; }
/* the chosen one was changed by hand since */
int bm_pp_changed(void)
{
    struct padprof a, b;
    if (pp_cur < 0) return 0;
    pp_take(&a); pp_now(&pps[pp_cur], &b);
    return !pp_same(&a, &b);
}
/* the next one, in force at once; 0: the chosen one again, as it was saved */
void bm_pp_step(int dir)
{
    if (!pp_n) return;
    pp_cur = pp_cur < 0 ? (dir >= 0 ? 0 : pp_n - 1) : (pp_cur + pp_n + dir) % pp_n;
    struct padprof p;
    pp_now(&pps[pp_cur], &p);
    for (int i = 0; i < PP_ROWS; i++) *pp_row[i] = p.b[i];
    bm_pad_rate = p.rate; bm_pad_port1 = p.port1; bm_pad_cd32 = p.cd32;
    kprintf("[BM-CFG] controller setup \"%s\"\n", pps[pp_cur].name);
}
/* as on the first day; what "Assign all" learned stays, and the menu button */
void bm_pad_default(void)
{
    bm_pad_fire = 1; bm_pad_fire2 = 2; bm_pad_up = bm_pad_auto = 0; bm_pad_rate = 1; bm_pad_port1 = bm_pad_cd32 = 0;
    if (pm_named) pm_rows();
    else {
        bm_pad_green = 3; bm_pad_yellow = 4; bm_pad_rew = 5; bm_pad_ffw = 6; bm_pad_play = 8;
        bm_pad_l2 = 12; bm_pad_r2 = 13; bm_pad_sel = bm_pad_home = 0;
    }
    pp_cur = -1;
}

static void pp_text(const struct padprof *p, char *t)
{
    int n = 0;
    for (int i = 0; i < PP_ROWS; i++) { int s = p->b[i]; t[n++] = (char)(!s ? '-' : s <= 26 ? 'a' + s - 1 : 'A' + s - 27); }
    t[n++] = (char)('0' + p->rate); t[n++] = (char)('0' + p->port1); t[n++] = (char)('0' + p->cd32); t[n++] = (char)('0' + p->named);
    t[n++] = ' ';
    for (int i = 0; p->name[i]; i++) t[n++] = p->name[i];
    t[n] = 0;
}
static int pp_parse(const char *t, struct padprof *p)
{
    struct padprof r;
    memset(&r, 0, sizeof r);
    for (int i = 0; i < PP_ROWS; i++, t++) {
        if (*t == '-') r.b[i] = 0;
        else if (*t >= 'a' && *t <= 'z') r.b[i] = (uint8_t)(*t - 'a' + 1);
        else if (*t >= 'A' && *t <= 'F') r.b[i] = (uint8_t)(*t - 'A' + 27);
        else return 0;
    }
    if (!r.b[0]) r.b[0] = 1;                           /* fire never without a button */
    for (int i = 0; i < 4; i++) if (t[i] < '0' || t[i] > (i ? '1' : '2')) return 0;
    r.rate = (uint8_t)(t[0] - '0'); r.port1 = (uint8_t)(t[1] - '0'); r.cd32 = (uint8_t)(t[2] - '0'); r.named = (uint8_t)(t[3] - '0');
    if (t[4] != ' ' || !t[5]) return 0;
    t += 5;
    int n = 0;
    while (t[n] && n < PP_NAME) { r.name[n] = t[n]; n++; }
    *p = r;
    return 1;
}
static void pp_load(void)
{
    char k[8] = "padset1", c[64];
    pp_n = 0; pp_cur = -1;
    for (int i = 0; i < PP_N; i++) {
        k[6] = (char)('1' + i);
        kv_get(ini_text, k, c, sizeof c);
        if (pp_parse(c, &pps[pp_n])) pp_n++;
    }
    kv_get(ini_text, "pad_setup", c, sizeof c);
    for (int i = 0; i < pp_n; i++) if (!strcmp(pps[i].name, c)) pp_cur = i;
}
static void pp_to_ini(void)
{
    char k[8] = "padset1", c[64];
    for (int i = 0; i < PP_N; i++) {
        k[6] = (char)('1' + i);
        if (i >= pp_n && !kv_has(ini_text, k)) continue;
        if (i < pp_n) pp_text(&pps[i], c); else { c[0] = '-'; c[1] = 0; }
        kv_set(ini_text, &ini_len, INI_CAP, k, c);
    }
    if (pp_n || kv_has(ini_text, "pad_setup")) kv_set(ini_text, &ini_len, INI_CAP, "pad_setup", pp_cur >= 0 ? pps[pp_cur].name : "");
}
int bm_pp_find(const char *name)
{
    for (int i = 0; i < pp_n; i++) if (!strcmp(pps[i].name, name)) return i;
    return -1;
}
/* what is set now, under this name; one of the same name is replaced. On the
   card at once, with the controller's rows. -1 no name, -2 all places taken,
   below that: not written */
int bm_pp_save(const char *name)
{
    char nm[PP_NAME + 1];
    int n = 0;
    while (*name == ' ') name++;
    while (name[n] && n < PP_NAME) { nm[n] = name[n]; n++; }
    if (name[n]) while (n > 0 && ((uint8_t)name[n] & 0xc0) == 0x80) n--;      /* no half letter at the end */
    while (n > 0 && nm[n - 1] == ' ') n--;
    nm[n] = 0;
    if (!n) return -1;
    int i = bm_pp_find(nm);
    if (i < 0) { if (pp_n >= PP_N) return -2; i = pp_n; }
    memset(&pps[i], 0, sizeof pps[i]);
    memcpy(pps[i].name, nm, sizeof nm);
    pp_take(&pps[i]);
    if (i == pp_n) pp_n++;
    pp_cur = i;
    return pads_store();
}
int bm_pp_delete(void)                                 /* the chosen one; what is set stays set */
{
    if (pp_cur < 0) return -1;
    for (int i = pp_cur; i + 1 < pp_n; i++) pps[i] = pps[i + 1];
    pp_n--;
    pp_cur = -1;
    return pads_store();
}
/* v2.04 (bm_conf.h): setup i chosen in this text of bm-amiga.ini, with its rows
   in force from the next start */
static void pp_to_text(int i, char *t, uint32_t *len)
{
    static const char *const row[PP_ROWS] = { "pad_fire", "pad_fire2", "pad_up", "pad_auto" };
    struct padprof p;
    char b[16];
    pp_now(&pps[i], &p);
    for (int k = 0; k < PP_ROWS; k++) { itoa_s(b, p.b[k]); kv_set(t, len, INI_CAP, row[k], b); }
    itoa_s(b, p.rate); kv_set(t, len, INI_CAP, "pad_rate", b);
    kv_set(t, len, INI_CAP, "pad_port", p.port1 ? "port1" : "port2");
    kv_set(t, len, INI_CAP, "pad_cd32", p.cd32 ? "on" : "off");
    kv_set(t, len, INI_CAP, "pad_setup", pps[i].name);
}
