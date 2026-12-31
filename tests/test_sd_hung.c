/* v2.04 (issue #62): a card that hangs while it writes. The real machine/arm/bm_sd.c
 * and bm_sd_emmc2.h (Pi 4) against a made-up SDHCI controller with a card behind it
 * (run-host-tests.sh replaces the register accesses and the clock). As in
 * VelocityNL's log: from some write on the card says "I am writing" for ever, does
 * not come back when it is started again, and works once its power was off. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
static uint64_t t_us = 1000;
static uint64_t fake_now(void) { return t_us += 1; }
#define CARD 4096u
static uint8_t card[CARD * 512], model[CARD * 512], blk[512];
static uint32_t reg[32], intr, cid = 0x1234;
static int st, power = 1, hung, hang_after = -1, hang_in = -1, app, cuts, inits, multis, power_works = 1;
static uint64_t busy_until; static uint32_t busy_us = 300, once;     /* once: the next write keeps it busy for this long */
static int dir, left; static uint32_t lba, pos;
static int busy(void) { if (hung) return 1; if (st == 7 && t_us >= busy_until) st = 4; return st == 7; }
int aga_fw_gpio_set(uint32_t gpio, uint32_t v)
{
    if (gpio != 134) { printf("gpio %u?\n", gpio); exit(1); }
    if (!power_works) return -1;
    if (!v) { cuts++; hung = 0; st = 0; dir = 0; }
    power = (int)v; return 0;
}
static uint32_t fake_rd(uint32_t off)
{
    if (off == 0x24) return dir || busy() ? 2u : 0;                    /* data line in use */
    if (off == 0x40) return 100u << 8;
    if (off == 0x2c) return reg[11] | 2u;                              /* clock stable, resets done */
    if (off == 0x30) {
        uint32_t v = intr;
        if (dir == 1) v |= 1u << 5;
        if (dir == 2 && left && !busy()) v |= 1u << 4;
        if (dir == 2 && !left && !busy()) { dir = 0; intr |= 2u; v = intr; }
        return v;
    }
    return reg[off / 4];
}
static void done(int data) { intr |= 1u | (data ? 2u : 0); }
static void none(void) { intr |= 1u << 15 | 1u << 16; }
static void program(void) { st = 7; busy_until = t_us + (once ? once : busy_us); once = 0; if (hang_after == 0) { hung = 1; hang_after = -1; } else if (hang_after > 0) hang_after--; }
static void fake_wr(uint32_t off, uint32_t v)
{
    if (off == 0x30) { intr &= ~v; return; }
    if (off == 0x2c) { if (v & (7u << 24)) { dir = 0; if (v & (1u << 24)) inits++; } v &= ~(7u << 24); }
    reg[off / 4] = v;
    if (off != 0x0c) return;
    uint32_t c = v >> 24, a = reg[2];
    if (!power) { none(); return; }
    if (c != 13 && c != 12 && c != 0 && hung && c != 8 && c != 55 && c != 41) { none(); return; }
    switch (c) {
    case 0: if (!hung) st = 0; done(0); break;
    case 8: reg[4] = 0x1aa; done(0); break;
    case 55: app = 1; reg[4] = 0; done(0); return;
    case 41: reg[4] = hung ? 0x00ff8000 : 0xc0ff8000; done(0); break;  /* log: "start again: -12" */
    case 2: reg[4] = cid; reg[5] = 5; reg[6] = 6; reg[7] = 7; done(0); break;
    case 3: reg[4] = 0x10000; done(0); break;
    case 9: reg[4] = 0; reg[5] = 3u << 8; reg[6] = 0; reg[7] = 1u << 22; done(0); break;
    case 7: st = 4; done(1); break;
    case 6: case 16: done(0); break;
    case 13: (void)busy(); reg[4] = (uint32_t)(hung ? 7 : st) << 9; done(0); break;
    case 12: if (hung) { intr |= 1u; break; } if (st == 5) st = 4; if (st == 6) program(); done(1); break;
    case 17: case 18: case 24: case 25:
        if (busy() || st != 4 || a >= CARD) { none(); return; }
        left = c == 18 || c == 25 ? (int)(reg[1] >> 16) : 1; if (left > 1) multis++;
        lba = a; pos = 0; dir = c < 20 ? 1 : 2; st = dir == 1 ? 5 : 6; memcpy(blk, card + a * 512, 512); done(0);
        break;
    default: printf("command %u?\n", c); exit(1);
    }
    app = 0;
}
static uint32_t fake_in(void)
{
    uint32_t v; memcpy(&v, blk + pos, 4); pos += 4;
    if (pos == 512) { pos = 0; if (--left) memcpy(blk, card + ++lba * 512, 512); else { dir = 0; st = 4; intr |= 2u; } }
    return v;
}
static void fake_out(uint32_t v)
{
    memcpy(blk + pos, &v, 4); pos += 4;
    if (pos == 512) {
        memcpy(card + lba++ * 512, blk, 512); pos = 0;
        if (hang_in == 0) { hung = 1; hang_in = -1; } else if (hang_in > 0) hang_in--;
        if (!--left) program();
    }
}
uint32_t get_clock_rate(uint32_t id) { (void)id; return 100000000u; }
static int quiet = 1;
#define kprintf(...) do { if (!quiet) printf(__VA_ARGS__); } while (0)
#include "bm_sd_host.c"
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); return 1; } } while (0)
static uint8_t b[64 * 512];
static int put(uint32_t l, uint32_t n)
{
    for (uint32_t i = 0; i < n * 512; i++) b[i] = (uint8_t)rand();
    int r = bm_sd_write(l, n, b);
    if (!r) memcpy(model + l * 512, b, n * 512);
    return r;
}
static int same(void) { static uint8_t r[CARD * 512]; return !bm_sd_read(0, CARD, r) && !memcmp(r, model, sizeof r); }
static int all(void)
{
    uint64_t t; int c0;
    memset(card, 0, sizeof card); memset(model, 0, sizeof model); s_multi_off = s_multi_fails = 0; inits = multis = 0;
    CHECK(bm_sd_init() == 0);
    for (uint32_t l = 0; l < CARD; l += 64) CHECK(!put(l, 64));
    CHECK(same() && inits == 1 && multis >= 64);
    /* a card that really works: up to nine seconds are waited for, its power stays on */
    c0 = cuts; once = 8900000; CHECK(!put(7, 1)); once = 8900000; CHECK(!put(40, 20)); CHECK(!once);
    CHECK(inits == 1 && cuts == c0 && same());
    /* it hangs after one block: about eleven seconds, its power off once, nothing lost */
    hang_after = 0; t = t_us; c0 = cuts; CHECK(!put(9, 1));
    CHECK(cuts == c0 + 1 && t_us - t < 14000000 && !s_hung && !bm_sd_gone && !bm_sd_busy && same());
    printf("  one block:            %.1f s\n", (t_us - t) / 1e6);
    /* after the last of several blocks, and in the middle of them: waited for once, not twice */
    hang_after = 0; t = t_us; c0 = cuts; CHECK(!put(100, 64)); CHECK(cuts == c0 + 1 && t_us - t < 18000000 && same());
    hang_in = 20; t = t_us; c0 = cuts; CHECK(!put(200, 64)); CHECK(cuts == c0 + 1 && t_us - t < 18000000);
    printf("  in the middle of 64:  %.1f s\n", (t_us - t) / 1e6);
    CHECK(same() && !s_multi_off);
    /* many small writes, now and then it hangs */
    for (int k = 0; k < 300; k++) { if (k % 25 == 5) { if (rand() & 1) hang_after = rand() % 3; else hang_in = rand() % 9; } CHECK(!put((uint32_t)(rand() % (CARD - 8)), 1 + (uint32_t)(rand() % 8))); }
    hang_after = hang_in = -1; CHECK(same());
    /* the firmware does not switch: errors, no endless waiting; when it does again, the card is back */
    power_works = 0; hang_after = 0; t = t_us; CHECK(put(5, 1)); CHECK(t_us - t < 40000000 && bm_sd_gone);
    t = t_us; for (int k = 0; k < 1000; k++) CHECK(put(5, 1)); CHECK(t_us - t < 2000000);
    power_works = 1; t_us += 3000000; CHECK(!put(5, 1) && !bm_sd_gone && same());
    return 0;
}
int main(int argc, char **argv)
{
    (void)argv; if (argc > 1) quiet = 0;
    for (int k = 0; k < 20; k++) { srand((unsigned)k); if (k) freopen("/dev/null", "w", stdout); if (all()) { fprintf(stderr, "round %d\n", k); return 1; } }
    fprintf(stderr, "ok\n");
    return 0;
}
