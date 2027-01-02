/* Pi4000: the Pi 500's USB driver (machine/arm/bm_xhci.c + pi500_xhci.h) alone
 * on QEMU's "virt" board with two xHCI controllers on its PCI bus. Started by
 * scripts/test-pi500-usb-qemu.sh. No MMU, big endian like the kernel.
 *
 * Not in here: the RP1, its PCIe port, the DWC3's own settings and the order in
 * which it wants the halves of a 64 bit register (wr64): QEMU wants the other.
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <stdarg.h>
#include <stddef.h>

__asm__(".section .start, \"ax\"; .globl _start; _start:"
        "movz x0, #0x0800; movk x0, #0x33d0, lsl #16; msr SCTLR_EL1, x0; isb;"     /* big endian */
        "movz x0, #0x4400, lsl #16; mov sp, x0; bl test_main; 1: wfe; b 1b; .previous");

static void out(char c)
{
    while (*(volatile uint32_t *)0x09000018ul & __builtin_bswap32(1u << 5)) ;
    *(volatile uint32_t *)0x09000000ul = __builtin_bswap32((uint8_t)c);
}
void kprintf(const char *f, ...)
{
    va_list a; va_start(a, f);
    for (; *f; f++) {
        if (*f != '%') { out(*f); continue; }
        int w = 0; char pad = ' ';
        if (*++f == '0') pad = '0';
        while (*f >= '0' && *f <= '9') w = w * 10 + *f++ - '0';
        if (*f == 's') { for (const char *s = va_arg(a, const char *); *s; s++) out(*s); continue; }
        uint64_t v = *f == 'p' ? (uint64_t)va_arg(a, void *) : va_arg(a, uint32_t);
        char t[24]; int n = 0, b = *f == 'x' || *f == 'p' ? 16 : 10;
        if (*f == 'd' && (int32_t)v < 0) { out('-'); v = (uint32_t)-(int32_t)v; }
        do t[n++] = "0123456789abcdef"[v % b]; while (v /= b);
        while (w-- > n) out(pad);
        while (n) out(t[--n]);
    }
    va_end(a);
}
void *memset(void *d, int c, size_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *p = d; const uint8_t *q = s;
    if (p < q) while (n--) *p++ = *q++; else while (n--) p[n] = q[n];
    return d;
}

/* what the rest of the kernel has */
uintptr_t aga_chip_base = 0x45000000; uint32_t aga_chip_size = 0;
volatile uint64_t bm_m68k_start_tick;
volatile int aga_usb_audio_present;
void aga_usb_audio_run(int on) { (void)on; }
uint32_t aga_usb_audio_rate(void) { return 48000; }
uint32_t aga_usb_audio_fill(void) { return 0; }
uint32_t aga_usb_audio_take(int16_t *d, uint32_t n) { (void)d; (void)n; return 0; }
int bm_osd_audio_usb(void) { return 0; }
int frf_vcia_wheel_pair(uint8_t c) { kprintf("WHEEL %02x\n", c); return 1; }
volatile int bm_caps_on;
void frf_vcia_keyboard_raw(uint8_t r) { if (r == 0x62) bm_caps_on = !bm_caps_on; kprintf("RAW %02x\n", r); }
void aga_virtual_mouse_update(int x, int y, unsigned b) { kprintf("MOUSE %d %d %u\n", x, y, b); }
volatile int bm_kbjoy_layout;
volatile int bm_rctrl_ramiga;
void frf_vcia_osd_hotkey(void) { kprintf("MENU\n"); }
void bm_pi_reboot(void) { kprintf("REBOOT\n"); for (;;) ; }

int memcmp(const void *a, const void *b, size_t n) { const uint8_t *p = a, *q = b; for (; n--; p++, q++) if (*p != *q) return *p - *q; return 0; }
volatile int bm_pad_port1, bm_gpio_joy_mode, bm_joy4;
uint32_t bm_pad_setup(uint32_t k, int kind, int f, uint32_t raw, uint16_t *j) { (void)k; (void)kind; (void)f; (void)j; return raw; }
uint32_t bm_pad_map(uint32_t raw, int f, int *u, int *a) { (void)f; *u = *a = 0; return raw; }
void aga_virtual_joy_set(int p, uint16_t j, int f) { kprintf("JOY %d %04x %d\n", p, j, f); }
void aga_virtual_pad_auto(int p, int a) { (void)p; (void)a; }
void aga_virtual_pad_buttons(int p, uint32_t b) { (void)p; (void)b; }

#define AGA_PI5 1
#define PI500_XHCI_BOARD 1
#define DMA_BUS 0
static int board_up(void);
static uintptr_t controller_at(unsigned n);
static int controller_up(uintptr_t b) { (void)b; return 0; }
/* a Greaseweazle, when QEMU is given one: the Amiga reads the disk from end to end */
static uint8_t real_bits_[2 * 20480], real_store[13312];
static int real_t = -1, real_n;
uint8_t *bm_real_bits(void) { return real_bits_; }
int bm_real_want(int *motor) { *motor = real_t >= 0; return real_t; }
void bm_real_media(int in) { kprintf("DISK %d\n", in); real_t = in ? 0 : -1; real_n = 0; }
uint8_t *bm_real_room(int t) { return t == real_t ? real_store : 0; }
int gw_sectors(const uint8_t *b, unsigned n, int track, int *seen);
void bm_real_track(int t, unsigned nbits, int good)
{
    int seen, ok = gw_sectors(real_store, nbits, t, &seen);
    if (good && ok == 11) real_n++; else kprintf("BAD TRACK %d: %u bits, %d of 11\n", t, nbits, ok);
    if (++real_t == 160) { kprintf("TRACKS %d\n", real_n); real_t = -1; }
}
#include "../../machine/arm/bm_xhci.c"

static int board_up(void)                    /* what a PC's BIOS does: find, place, switch on */
{
    unsigned n = 0;
    for (uint32_t d = 0; d < 32; d++) {
        uintptr_t c = 0x3f000000ul + (d << 15);
        if (rd(c + 8) >> 8 != 0x0c0330u) continue;
        wr(c + 0x10, 0x10000000u + n * 0x10000u); wr(c + 0x14, 0);
        wr(c + 4, 6);
        n++;
    }
    kprintf("%u xHCI controllers\n", n);
    return n == 2 ? 0 : -1;
}
static uintptr_t controller_at(unsigned n) { return 0x10000000ul + n * 0x10000u; }

/* v2.05: another core asks for sectors of a USB stick, as core 2 does on the Pi:
   what the stick's file holds, written, read back, and after it was pulled */
static uint8_t sb[200 * 512] __attribute__((aligned(64)));
static uint8_t pat(uint32_t i, uint32_t k) { return (uint8_t)(i * 7u + (i >> 9) * 13u + k); }
static int is_pat(uint32_t lba, uint32_t n, uint32_t k)
{
    for (uint32_t i = 0; i < n * 512u; i++) if (sb[i] != pat(lba * 512u + i, k)) return 0;
    return 1;
}
void asker_main(void)
{
    int bad = 0, w = bm_usb_boot_wait();
    __atomic_store_n(&bm_m68k_start_tick, 1, __ATOMIC_RELEASE);
    uint32_t g = bm_usb.gen;
    kprintf("STICK %d %u\n", w, bm_usb.blocks);
    for (uint32_t l = 0; l < 4000; l += 199) if (bm_usb_io(0, l, 199, sb, BM_USB_RD) || !is_pat(l, 199, 0)) bad |= 1;
    for (uint32_t n = 1; n <= 200; n += 33) {
        for (uint32_t i = 0; i < n * 512u; i++) sb[i] = pat((1000 + n) * 512u + i, 99);
        if (bm_usb_io(g, 1000 + n, n, sb, BM_USB_WR)) bad |= 2;
        for (uint32_t i = 0; i < n * 512u; i++) sb[i] = 0;
        if (bm_usb_io(g, 1000 + n, n, sb, BM_USB_RD) || !is_pat(1000 + n, n, 99)) bad |= 4;
    }
    if (bm_usb_io(g, 0, 0, 0, BM_USB_SYNC)) bad |= 8;
    if (bm_usb_io(g + 1, 500, 1, sb, BM_USB_WR) != -1 || bm_usb_io(g, bm_usb.blocks - 1, 2, sb, BM_USB_WR) != -1) bad |= 16;
    kprintf("STICK DONE %d\n", bad);
    uint32_t ok = 0;
    while (!bm_usb_io(g, 2000, 128, sb, BM_USB_RD)) { ok++; for (uint64_t e = now() + hz() / 50; now() < e; ) ; }
    kprintf("STICK GONE after %s\n", ok ? "many reads" : "none");
    while (bm_usb_io(0, 2000, 1, sb, BM_USB_RD)) for (uint64_t e = now() + hz() / 50; now() < e; ) ;
    kprintf("STICK BACK old %d new %d\n", bm_usb_io(g, 2000, 1, sb, BM_USB_WR), bm_usb_io(bm_usb.gen, 0, 4, sb, BM_USB_RD) || !is_pat(0, 4, 0));
    for (;;) __asm__ volatile("wfe");
}
__asm__(".globl asker_entry; asker_entry: movz x0, #0x4500, lsl #16; mov sp, x0; mrs x1, sctlr_el1; orr x1, x1, #(1 << 25); msr sctlr_el1, x1; isb; bl asker_main; 1: b 1b");
extern void asker_entry(void);
static void asker_start(void)
{
    register uint64_t x0 __asm__("x0") = 0xc4000003u, x1 __asm__("x1") = 2, x2 __asm__("x2") = (uintptr_t)asker_entry, x3 __asm__("x3") = 0;
    __asm__ volatile("hvc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "memory");
    kprintf("core 2: %d\n", (int)x0);
}

void test_main(void)
{
    pi500_usb_start();
    kprintf("SHOW\n");
    for (uint64_t e = now() + 4 * hz(); now() < e; ) pi500_usb_show();
    kprintf("RUN\n");
    asker_start();                                   /* sets bm_m68k_start_tick */
    bm_xhci_main();
}
