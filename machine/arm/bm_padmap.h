/* bm_padmap.h - Pi4000 v1.70: which button of a controller is which
 * (F11 -> Controller setup). Every controller numbers its buttons in its own
 * way; after its setup L1 is button 5 on each of them, and the assignments of
 * F11 -> Controller (fire = button 5 ...) mean the same everywhere. A
 * controller without a setup is passed on exactly as it is.
 *
 * Included by bm_cfg.c. Written on core 3 (the menu), read on cores 1 and 2.
 * SPDX-License-Identifier: MIT
 */
/* where a button comes from: 0 nothing, 1-28 a button of the controller by its own number, then its directions */
enum { PM_SRC_L = 29, PM_SRC_R, PM_SRC_U, PM_SRC_D };
/* what it is: 0-12 buttons 1-13: south east west north L1 R1 L2 R2 select start L3 R3 home (bm_bt.c's order), then directions */
enum { PM_BUTTONS = 13, PM_L = 13, PM_R, PM_U, PM_D };
#define PM_MAPS 4

struct padmap { uint32_t key; uint8_t src[BM_PADSET_N]; };
static struct padmap padmaps[PM_MAPS];
static volatile uint32_t pm_first_key;
volatile uint32_t bm_ps_key, bm_ps_bits;       /* the controller used last, and what is held on it (bit = source - 1) */
volatile int bm_ps_kind;                       /* BM_PADKIND_* */

static struct padmap *pm_find(uint32_t key)
{
    for (int i = 0; key && i < PM_MAPS; i++) if (padmaps[i].key == key) return &padmaps[i];
    return 0;
}

/* v1.71: what bm_pad_setup() tells bm_pad_map() above the 28 buttons: how they
   are numbered (0 nobody knows, 1 an Xbox 360's, 2 by the names), and whether
   the controller has a setup */
#define PM_F_KIND(k) ((uint32_t)(k) << 28)
#define PM_F_SETUP   0x40000000u
/* the CD32 pad: red blue green yellow R1 L1 play, and the keys $5A to $5D; what
   they are for the Amiga (frf_cd32pad.h), and the buttons for each numbering */
#define PM_FIXED 11
static const uint16_t pm_bit[PM_FIXED] = { 1, 2, 8, 16, 32, 64, 128, 256, 512, 1024, 2048 };
static const uint8_t pm_fixed[4][PM_FIXED] = { { 1, 2, 3, 4, 6, 5, 8, 12, 13, 0, 0 }, { 1, 2, 3, 4, 6, 5, 8, 12, 13, 7, 11 },
                                               { 1, 2, 3, 4, 6, 5, 10, 7, 8, 9, 13 }, { 0 } };
volatile int bm_pad_own;                       /* a controller has a setup: the ports answer a program that asks for a CD32 pad */
static void pm_count(void)
{
    int n = 0;
    for (int i = 0; i < PM_MAPS; i++) n += padmaps[i].key != 0;
    bm_pad_own = n;
}

/* v2.09 (issue #118), for the log: what the buttons of the controller that is used now do */
static void pm_text(const struct padmap *m, char *t);
static void pm_say(uint32_t key)
{
    static int said;
    char t[64] = "none";
    const struct padmap *m = pm_find(key);
    if (said >= 12) return;
    said++;
    if (m) pm_text(m, t);
    kprintf("[PAD] controller %08x: fire %d, fire 2 %d, up %d, autofire %d, menu %d, port %d, CD32 %d, setup %s\n",
            (unsigned)key, bm_pad_fire, bm_pad_fire2, bm_pad_up, bm_pad_auto, bm_pad_menu, bm_pad_port1 ? 1 : 2, bm_pad_cd32, t);
}

/* a controller's buttons and directions on their way to bm_pad_map() */
uint32_t bm_pad_setup(uint32_t key, int kind, int first, uint32_t raw, uint16_t *joy)
{
    unsigned j = *joy;
    unsigned l = j >> 9 & 1u, r = j >> 1 & 1u, u = l ^ (j >> 8 & 1u), d = r ^ (j & 1u);
    uint32_t bits = (raw & 0x0fffffffu) | l << 28 | r << 29 | u << 30 | d << 31;
    if (first) pm_first_key = key;
    if (bits && key != bm_ps_key) pm_say(key);
    if (bits || key == bm_ps_key) { bm_ps_kind = kind; bm_ps_key = key; bm_ps_bits = bits; }
    const struct padmap *m = pm_find(key);
    if (!m) return (raw & 0x0fffffffu) | PM_F_KIND(kind);
    uint32_t out = 0, dirs = 0, used = 0;
    for (int i = 0; i < BM_PADSET_N; i++) {
        unsigned s = m->src[i];
        if (!s || s > 32) continue;
        used |= 1u << (s - 1);
        if (!(bits >> (s - 1) & 1u)) continue;
        if (i < PM_BUTTONS) out |= 1u << i; else dirs |= 1u << (i - PM_BUTTONS);
    }
    /* what the setup does not know: further buttons keep their numbers, the stick its directions */
    out |= bits & ~used & 0x0fffe000u;
    /* v2.09 (issue #118): and so does one of the first 13 that was left out, if
       no other button has that name. "Assign all" stopped after the stick, or
       Enter pressed in between, and the fire button was dead for the Amiga
       though the setup saw it. */
    for (int i = 0; i < PM_BUTTONS; i++) if (!m->src[i] && !(used >> i & 1u)) out |= bits & 1u << i;
    dirs |= (bits & ~used) >> 28;
    l = dirs & 1u; r = dirs >> 1 & 1u; u = dirs >> 2 & 1u; d = dirs >> 3 & 1u;
    if (l && r) l = r = 0;
    if (u && d) u = d = 0;
    *joy = (uint16_t)(l << 9 | (l ^ u) << 8 | r << 1 | (r ^ d));
    return out | PM_F_KIND(BM_PADKIND_NAMED) | PM_F_SETUP;
}

/* what a controller without a setup has where: known for the Xbox 360's and
   for Bluetooth; of any other only the numbers */
static void pm_base(int kind, uint8_t *src)
{
    static const uint8_t x360[PM_BUTTONS] = { 1, 2, 3, 4, 5, 6, 12, 13, 7, 8, 9, 10, 11 };
    for (int i = 0; i < PM_BUTTONS; i++) src[i] = kind == BM_PADKIND_X360 ? x360[i] : (uint8_t)(i + 1);
    src[PM_L] = PM_SRC_L; src[PM_R] = PM_SRC_R; src[PM_U] = PM_SRC_U; src[PM_D] = PM_SRC_D;
}
void bm_padset_get(uint8_t *src)
{
    const struct padmap *m = pm_find(bm_ps_key);
    if (m) memcpy(src, m->src, BM_PADSET_N);
    else pm_base(bm_ps_kind, src);
}
int bm_padset_has(void) { return pm_find(bm_ps_key) != 0; }
/* the first controller's buttons can be called by their names */
int bm_padset_named(void) { return pm_find(pm_first_key) || (pm_first_key && pm_first_key == bm_ps_key && bm_ps_kind == BM_PADKIND_NAMED); }

/* v1.71: the other buttons of a controller with a setup go by their names. v1.76:
   always - they have no rows in F11 -> Controller any more; which button has
   which name is said in the area CD32 pad. */
static int pm_named;
static void pm_rows(void)
{
    bm_pad_green = 3; bm_pad_yellow = 4;           /* square, triangle */
    bm_pad_rew = 5; bm_pad_ffw = 6;                /* L1, R1 */
    bm_pad_l2 = 7; bm_pad_r2 = 8; bm_pad_sel = 9; bm_pad_home = 13;   /* Amiga keys $5A - $5D */
    bm_pad_play = 10;                              /* Start */
    pm_named = 2;
}

/* The setup of the controller `key`: src, or NULL for none any more. With the
   first setup the rows of its other buttons go by the names (pm_rows). Fire and fire 2
   stay as they are, buttons 1 and 2 (cross and circle) by default; set by hand
   they, jump, autofire and the menu button stay on the button of the first
   controller they are on, and their numbers change. Without a setup again, all
   of them go back to the controller's own numbers. */
void bm_padset_put(uint32_t key, const uint8_t *src)
{
    if (!key) return;
    struct padmap *m = pm_find(key);
    if (key == pm_first_key || !pm_first_key) {
        volatile int *const v[14] = { &bm_pad_fire, &bm_pad_fire2, &bm_pad_up, &bm_pad_auto, &bm_pad_menu,
                                      &bm_pad_green, &bm_pad_yellow, &bm_pad_rew, &bm_pad_ffw, &bm_pad_play, &bm_pad_l2, &bm_pad_r2, &bm_pad_sel, &bm_pad_home };
        int stay = src && src[0] && src[1] && bm_pad_fire == 1 && bm_pad_fire2 == 2;
        for (int i = stay ? 2 : 0; i < (src ? 5 : 14); i++) {
            int n = *v[i], s, k = 0;
            if (n < 1 || n > 28) continue;
            s = m && n <= PM_BUTTONS ? m->src[n - 1] : n;            /* the button itself */
            if (!s) continue;
            if (!src) k = s <= 28 ? s : 0;
            else {
                int taken = 0;
                for (int q = 0; q < BM_PADSET_N; q++) if (src[q] == s) { taken = 1; if (q < PM_BUTTONS && !k) k = q + 1; }
                if (!taken && s > PM_BUTTONS && s <= 28) k = s;
            }
            *v[i] = k ? k : i < 2 ? i + 1 : 0;     /* gone: fire and fire 2 never without a button */
        }
        if (!src) { if (m) pm_named = 0; }
        else if (!pm_named) pm_rows();
    }
    if (!src) { if (m) m->key = 0; pm_count(); return; }
    for (int i = 0; !m && i < PM_MAPS; i++) if (!padmaps[i].key) m = &padmaps[i];
    if (!m) {                                                        /* a fifth one: the oldest goes */
        padmaps[0].key = 0;
        for (int i = 0; i + 1 < PM_MAPS; i++) padmaps[i] = padmaps[i + 1];
        m = &padmaps[PM_MAPS - 1];
    }
    m->key = 0;
    memcpy(m->src, src, BM_PADSET_N);
    __atomic_store_n(&m->key, key, __ATOMIC_RELEASE);
    pm_count();
}

/* bm-amiga.ini, padmap1= to padmap4=: "045e028e abcdefghijklmCDEF", a letter
   for each source (a = button 1 ... z, A = 27 ... F = 32), - for none */
static void pm_text(const struct padmap *m, char *t)
{
    int n = 0;
    if (m->key) {
        for (int i = 28; i >= 0; i -= 4) t[n++] = "0123456789abcdef"[m->key >> i & 15u];
        t[n++] = ' ';
        for (int i = 0; i < BM_PADSET_N; i++) { int s = m->src[i]; t[n++] = (char)(!s ? '-' : s <= 26 ? 'a' + s - 1 : 'A' + s - 27); }
    } else t[n++] = '-';
    t[n] = 0;
}
static int pm_parse(const char *t, struct padmap *m)
{
    uint32_t key = 0;
    struct padmap r;
    for (int i = 0; i < 8; i++, t++) {
        int c = *t, h = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (h < 0) return 0;
        key = key << 4 | (uint32_t)h;
    }
    if (*t++ != ' ' || !key) return 0;
    for (int i = 0; i < BM_PADSET_N; i++, t++) {
        if (*t == '-') r.src[i] = 0;
        else if (*t >= 'a' && *t <= 'z') r.src[i] = (uint8_t)(*t - 'a' + 1);
        else if (*t >= 'A' && *t <= 'F') r.src[i] = (uint8_t)(*t - 'A' + 27);
        else return 0;
    }
    if (*t) return 0;
    r.key = key;
    *m = r;
    return 1;
}
