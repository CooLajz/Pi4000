/* v2.04: whole configurations under names (bm_conf.h) with the real bm_cfg.c on
 * a made-up card: save, change over, start again, delete; what stays the Pi's;
 * a file that is missing; a card that does not write. SPDX-License-Identifier: MIT */
#include "bm_cfg_host.c"
#include <assert.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdlib.h>
static struct { char path[300]; char *d; uint32_t n; int dir; } fs[64]; static int nfs, wr_fail = -1, writes; static char order[8][40]; static int no;
static jmp_buf restarted; static int restarts;
void bm_pi_reboot(void) { restarts++; longjmp(restarted, 1); }
static int at(const char *p) { for (int i = 0; i < nfs; i++) if (fs[i].path[0] && ieq(fs[i].path, p)) return i; return -1; }
static void put(const char *p, const char *t, int dir) { int i = at(p); if (i < 0) i = nfs++; strcpy(fs[i].path, p); fs[i].n = (uint32_t)strlen(t); fs[i].d = strdup(t); fs[i].dir = dir; }
static const char *text(const char *p) { int i = at(p); assert(i >= 0); return fs[i].d; }
static void info(int i, bm_file_t *f) { memset(f, 0, sizeof *f); const char *b = strrchr(fs[i].path, '/'); strcpy(f->name, b ? b + 1 : fs[i].path); f->size = fs[i].n; f->is_dir = fs[i].dir; f->clus = (uint32_t)i + 1; }
int bm_fat_find(const char *p, bm_file_t *f) { int i = at(p); if (i < 0) return -1; info(i, f); return 0; }
int bm_fat_read(const bm_file_t *f, void *b, uint32_t n) { int i = (int)f->clus - 1; if (n > fs[i].n) n = fs[i].n; memcpy(b, fs[i].d, n); return (int)n; }
int bm_fat_rewrite(bm_file_t *f, const void *d, uint32_t n)
{
    int i = (int)f->clus - 1;
    if (wr_fail == 0) return -296;
    if (wr_fail > 0) wr_fail--;
    char *t = malloc(n + 1); memcpy(t, d, n); t[n] = 0; fs[i].d = t; fs[i].n = n; writes++; if (no < 8) strcpy(order[no++], f->name); return 0;
}
int bm_fat_create(const char *dir, const char *name, int is_dir, bm_file_t *o)
{
    char p[300]; assert(at(dir) >= 0); snprintf(p, sizeof p, "%s/%s", dir, name); if (at(p) >= 0) return -203;
    put(p, "", is_dir); if (o) info(at(p), o); return 0;
}
int bm_fat_delete(const char *p) { int i = at(p); if (i < 0) return -205; fs[i].path[0] = 0; return 0; }
int bm_fat_list(const char *p, int (*cb)(const bm_file_t *, void *), void *v)
{
    if (at(p) < 0) return -205;
    int l = (int)strlen(p);
    for (int i = 0; i < nfs; i++) if (ieqn(fs[i].path, p, l) && fs[i].path[l] == '/' && !strchr(fs[i].path + l + 1, '/')) { bm_file_t f; info(i, &f); if (cb(&f, v)) break; }
    return 0;
}
void bm_fat_invalidate(void) {} int bm_fat_mount(int n) { return n == 1 ? -1 : 0; } int bm_sd_init(void) { return 0; }
/* the rest of the machine */
int aga_composite(void) { return 0; } int aga_disk_drive_present(int d) { return 0; } void bm_board_look(char *s, int n, int *x) { *s = 0; *x = 0; } const char *bm_cd_path(int w) { return ""; }
int bm_fat_rename(const char *a, const char *b, const char *c) { return -205; } int bm_fat_space(uint64_t *t, uint64_t *f) { *t = *f = 1u << 30; return 0; }
void bm_led_configure(uint32_t r, int a, int b, int c, int d) {} void bm_rtc_boot(void) {} uint32_t frf_get_board_revision(void) { return 0; } int get_edid_block(uint32_t b, uint8_t *o) { return -1; }
volatile int bm_lan_on = 1; volatile int bm_anet_lan, bm_bt_enable, bm_cd_auto, bm_follow_on, bm_led_active_low, bm_led_power_dim, bm_log_want, bm_usb_auto, bm_rtg32; volatile uint32_t bm_data_mb, bm_first_start_mb; uint32_t frf_cpu_ips;
#define UAE "amiga/config/A4000.uae"
#define INI "amiga/dat/bm-amiga.ini"
static int disp[BMD_N];
static void start(void)                                       /* the Pi starts: from the card, nothing kept */
{
    ncfg = 0; cur_cfg = sel_cfg = -1; nrom = 0; aros_idx = aros_pair_ext = -1; hd_changed = 0; off_state = 0; ini_text = NULL; ini_len = 0; pp_n = 0; pp_cur = -1; cf_n = 0; cf_go[0] = 0;
    floppy_turbo = 1; fakeid = 0; afilter = 0; stereo_i = 0; bm_pad_fire = 1; bm_pad_fire2 = 2; bm_pad_auto = bm_pad_up = 0; first_start_pending = 0; memset(cfgs, 0, sizeof cfgs);
    if (!setjmp(restarted)) bm_cfg_boot(); else assert(0);
    int v[BMD_N], ok[BMD_N]; bm_cfg_display_get(v, ok); for (int i = 0; i < BMD_N; i++) disp[i] = ok[i] ? v[i] : 0;
    bm_kbjoy_layout = kbjoy_from_text(cfgs[cur_cfg].text); nfloppy = nfloppy_boot = kv_int(cfgs[cur_cfg].text, "nr_floppies", 4);
}
static int change(const char *name) { bm_cf_scan(disp); int i = cf_find(name); assert(i >= 0); restarts = cf_err = 0; scopy(cf_go, cf_names[i], sizeof cf_go); off_state = 1; if (!setjmp(restarted)) cf_change(); if (restarts) start(); return restarts; }
static int update(void) { restarts = 0; volatile int rc = 1; if (!setjmp(restarted)) rc = bm_cf_update_restart(disp); if (restarts) start(); return rc; }   /* 1: restarted */
static int hd(int u, const char *w) { return !strcmp(bm_hdf_drive_name(u), w); }
int main(void)
{
    static const char *const dirs[] = { "amiga/config", "amiga/dat", "amiga/rom", "amiga/hdf", "amiga/hdd", "amiga/hdd/Work", "amiga/adf", "amiga/iso", "amiga/sys", "amiga/sys/lang" };
    for (unsigned i = 0; i < sizeof dirs / sizeof *dirs; i++) put(dirs[i], "", 1);
    char *big = malloc(40001); memset(big, 'x', 40000); big[40000] = 0;
    put("amiga/hdf/WB32.hdf", big, 0); put("amiga/hdf/Games.hdf", big, 0);
    put(UAE, "; my own line\r\nkickstart_rom_file=:AROS\r\nchipset=aga\r\nntsc=false\r\nchipmem_size=4\r\nz3mem_size=128\r\nfastmem_size=0\r\nnr_floppies=4\r\nfloppy0=\r\n"
             "hardfile2=rw,DH0:amiga/hdf/WB32.hdf,0,0,0,512,0,,uae0\r\nfilesystem2=rw,DH1:Work:amiga/hdd/Work,-1\r\nbm_hdmi_volume=0\r\njoyport1=kbd2\r\n", 0);
    put(INI, "lang=de\r\nmaus=120\r\nturbo=on\r\nidentify=off\r\nbluetooth=on\r\ntakt=100\r\n", 0);
    start(); assert(sd_ok && hd(0, "WB32.hdf") && hd(1, "[Work]"));

    /* none yet; the first makes the folder. A4000.uae is "saved" with it */
    bm_cf_scan(disp); assert(!bm_cf_count() && bm_cf_running() < 0);
    assert(bm_cf_save("  ", disp) == -1 && bm_cf_save("...", disp) == -1 && at("amiga/config/setups") < 0);
    assert(bm_cf_save(" Work:bench? 3.2. ", disp) == 0);
    assert(bm_cf_count() == 1 && !strcmp(bm_cf_name(0), "Workbench 3.2") && bm_cf_running() == 0 && !bm_cf_changed());
    const char *t = text("amiga/config/setups/Workbench 3.2.uae");
    assert(strstr(t, "; my own line\r\n") && strstr(t, "bm_ini_turbo=on\r\n") && strstr(t, "bm_ini_cpu=full\r\n") && !strstr(t, "bm_setup") && !strstr(text(UAE), "bm_ini_"));

    /* another machine, set in the menu: "changed" says so, then under its own name */
    msys.ecs = 1; msys.ntsc = 1; msys.chip_kb = 1024; floppy_turbo = 0; fakeid = 1; afilter = 1; disp[BMD_SCAN] = 50; nfloppy = 2; disp[BMD_VOLUME] = 7;
    bm_cf_scan(disp); assert(bm_cf_changed());
    bm_osd_hd_scan(); for (int i = 1; i < bm_osd_hd_choices(); i++) { char b[80]; bm_osd_hd_choice_text(i, b, sizeof b); if (!strcmp(b, "Games.hdf")) bm_osd_hd_set(0, i); } bm_osd_hd_set(1, 0);
    bm_pad_fire = 4; bm_pad_auto = 1; assert(!bm_pp_save("Shooter"));
    assert(bm_cf_save("A500", disp) == 0 && bm_cf_count() == 2 && !strcmp(bm_cf_name(0), "A500") && bm_cf_running() == 0 && bm_osd_needs_restart());
    start(); assert(msys.ecs && msys.ntsc && hd(0, "Games.hdf") && hd(1, "") && nfloppy == 2 && fakeid && !floppy_turbo);
    bm_cf_scan(disp); assert(bm_cf_running() == 0 && !bm_cf_changed());
    /* a disk put in, the volume: no change */
    kv_set(cfgs[cur_cfg].text, &cfgs[cur_cfg].len, CFG_CAP, "floppy0", "amiga/adf/x.adf"); disp[BMD_VOLUME] = 3; bm_cf_scan(disp); assert(!bm_cf_changed());
    disp[BMD_SCAN] = 25; bm_cf_scan(disp); assert(bm_cf_changed()); disp[BMD_SCAN] = 50;

    /* over to the first: all of it, and what is the Pi's stays */
    kv_set(ini_text, &ini_len, INI_CAP, "maus", "150"); put(INI, ini_text, 0);
    no = 0; assert(change("workbench 3.2") == 1 && no == 2 && !strcmp(order[0], "bm-amiga.ini") && !strcmp(order[1], "A4000.uae"));
    assert(!msys.ecs && !msys.ntsc && msys.chip_kb == 2048 && hd(0, "WB32.hdf") && hd(1, "[Work]") && nfloppy == 4 && !fakeid && floppy_turbo && !afilter && disp[BMD_SCAN] == 0 && disp[BMD_VOLUME] == 7);
    assert(strstr(text(INI), "maus=150\r\n") && strstr(text(INI), "lang=de\r\n") && strstr(text(UAE), "bm_setup=Workbench 3.2\r\n") && !strstr(text(UAE), "bm_ini_"));
    bm_cf_scan(disp); assert(bm_cf_running() == 1 && !bm_cf_changed() && bm_pad_fire == 1 && !bm_pad_auto && bm_pp_current() < 0 && bm_pp_count() == 1);   /* no autofire for Workbench */
    /* back, with its controller setup, which was changed by hand meanwhile */
    bm_pad_default(); assert(!pads_store());
    assert(change("A500") == 1 && msys.ecs && disp[BMD_SCAN] == 50 && bm_pad_fire == 4 && bm_pad_auto == 1 && bm_pp_current() == 0 && afilter == 1);
    bm_cf_scan(disp); assert(!bm_cf_changed());

    /* many times over: nothing grows */
    uint32_t a = fs[at(UAE)].n, b = fs[at(INI)].n;
    for (int i = 0; i < 20; i++) { assert(change("Workbench 3.2")); assert(change("A500")); }
    assert(fs[at(UAE)].n == a && fs[at(INI)].n == b);
    /* saved again under its name: replaced, not a second one, the other untouched */
    char *w0 = strdup(text("amiga/config/setups/Workbench 3.2.uae"));
    disp[BMD_SCAN] = 75; assert(!bm_cf_save("a500", disp) && bm_cf_count() == 2 && !strcmp(w0, text("amiga/config/setups/Workbench 3.2.uae")) && strstr(text("amiga/config/setups/A500.uae"), "bm_scanlines=75"));

    /* v2.09 (issue #117): "Save" alone leaves the configuration as it was: gone after there and back... */
#define SETUP(n) "amiga/config/setups/" n ".uae"
    char *old = strdup(text(SETUP("A500")));
    disp[BMD_SCAN] = 30; assert(!save_all(disp)); start(); bm_cf_scan(disp); assert(disp[BMD_SCAN] == 30 && bm_cf_running() == cf_find("A500") && bm_cf_changed() && !strcmp(old, text(SETUP("A500"))));
    assert(change("Workbench 3.2") && change("A500") && disp[BMD_SCAN] == 75);
    /* ... with the answer yes it is kept, the other one untouched, and no restart for it */
    disp[BMD_SCAN] = 30; bm_cf_scan(disp); assert(bm_cf_changed() && update() == 0 && !restarts && !bm_cf_changed() && strstr(text(UAE), "bm_scanlines=30") && !strcmp(w0, text(SETUP("Workbench 3.2"))));
    assert(change("Workbench 3.2") && disp[BMD_SCAN] == 0 && change("A500") && disp[BMD_SCAN] == 30);
    /* one more drive, as in the report: this restarts, and is there after there and back */
    bm_osd_hd_scan(); for (int i = 1; i < bm_osd_hd_choices(); i++) { char b[80]; bm_osd_hd_choice_text(i, b, sizeof b); if (!strcmp(b, "WB32.hdf")) bm_osd_hd_set(2, i); }
    bm_cf_scan(disp); assert(bm_cf_changed() && update() == 1 && restarts == 1 && hd(2, "WB32.hdf"));
    bm_cf_scan(disp); assert(!bm_cf_changed() && change("Workbench 3.2") && hd(2, "") && change("A500") && hd(0, "Games.hdf") && hd(2, "WB32.hdf"));
    /* a file put there by hand, its name longer than one typed here: that file, not a second one */
    put(SETUP("A name of more than twenty-four letters"), text(SETUP("A500")), 0); assert(change("A name of more than twenty-four letters"));
    disp[BMD_SCAN] = 35; bm_cf_scan(disp); { int n = bm_cf_count(); assert(bm_cf_changed() && update() == 0 && bm_cf_count() == n && !bm_cf_changed() && strstr(text(SETUP("A name of more than twenty-four letters")), "bm_scanlines=35")); }
    /* the card does not write it: an error, no restart, and it goes on running as this one */
    for (int k = 0; k < 3; k++) { disp[BMD_SCAN] = 40 + k; bm_cf_scan(disp); wr_fail = k; assert(update() < 0 && !restarts); wr_fail = -1; bm_cf_scan(disp); assert(bm_cf_running() == cf_find("A name of more than twenty-four letters") && bm_cf_changed()); }
    assert(!bm_cf_delete(cf_find("A name of more than twenty-four letters"))); bm_cf_scan(disp); assert(bm_cf_running() < 0 && update() == -3);
    assert(change("A500"));
    /* what is not on the card */
    bm_cf_scan(disp); int wb = cf_find("Workbench 3.2");
    assert(!strcmp(bm_cf_check(wb), "")); fs[at("amiga/hdf/WB32.hdf")].path[0] = 0;
    assert(!strcmp(bm_cf_check(wb), "amiga/hdf/WB32.hdf")); put("amiga/hdf/WB32.hdf", big, 0); fs[at("amiga/hdd/Work")].path[0] = 0;
    assert(!strcmp(bm_cf_check(wb), "amiga/hdd/Work")); put("amiga/hdd/Work", "", 1);
    /* somebody's own .uae from WinUAE, no lines of ours */
    put("amiga/config/setups/\xDC" "bung.uae", "kickstart_rom_file=C:\\roms\\kick13.rom\nchipset=ocs\nhardfile2=rw,DH0:C:\\hd\\Games.hdf,32,1,2,512,0,,uae0\n", 0);
    put("amiga/config/setups/_info.txt", "x", 0); put("amiga/config/setups/._A500.uae", "x", 0);
    bm_cf_scan(disp); assert(bm_cf_count() == 3); int ub = cf_find("\xDC" "bung"); assert(ub >= 0 && !strcmp(bm_cf_check(ub), "amiga/rom/kick13.rom"));
    assert(change("\xDC" "bung") && msys.ecs && hd(0, "Games.hdf") && fakeid); bm_cf_scan(disp); assert(cf_run == cf_find("\xDC" "bung") && !bm_cf_changed());
    assert(change("A500"));

    /* the card does not write: nothing is half done, the menu is told, no restart */
    for (int k = 0; k < 2; k++) {
        char *u = strdup(text(UAE)), *n = strdup(text(INI));
        wr_fail = k; int r = change("Workbench 3.2"); assert(!r && bm_cf_error() && !off_state && !bm_cf_going()); wr_fail = -1;
        assert(!strcmp(u, text(UAE))); if (!k) assert(!strcmp(n, text(INI)));
        assert(change("Workbench 3.2") && change("A500") && !bm_cf_error());
    }
    wr_fail = 0; assert(bm_cf_save("new", disp) < -2); wr_fail = -1; bm_cf_scan(disp); assert(bm_cf_running() == cf_find("A500") && cf_find("new") < 0);

    /* deleted: gone, the Amiga goes on as it is */
    char *u = strdup(text(UAE)); assert(!bm_cf_delete(cf_find("A500"))); bm_cf_scan(disp); assert(bm_cf_count() == 2 && bm_cf_running() < 0 && !strcmp(u, text(UAE)));
    /* full */
    for (int i = 0; i < 14; i++) { char n[16]; snprintf(n, sizeof n, "N %d", i); assert(!bm_cf_save(n, disp)); }
    assert(bm_cf_count() == 16 && bm_cf_save("one more", disp) == -2 && !bm_cf_save("N 3", disp) && at("amiga/config/setups/one more.uae") < 0);
    puts("ok");
    return 0;
}
