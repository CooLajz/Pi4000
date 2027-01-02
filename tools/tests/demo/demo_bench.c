/* Pi4000: a whole A500-style Amiga on the PC, for chipset bugs in demos and
 * games: Musashi (68000 at 7 MHz) + Pi4000's own chipset core
 * (machine/core) + two small CIAs + the floppy. No Kickstart: it boots a
 * trackloader's bootblock straight from the ADF (most demos never call the
 * OS), like Kickstart would after reading it.
 *
 *   demo_bench disk.adf outdir [frames] [every] [first]
 *
 * Writes outdir/fNNNNN.ppm every `every` frames from `first` on.
 * Switches (environment):
 *   DEMO_BLITLOG=f0,f1  every blit of frames f0..f1 with its registers
 *   DEMO_BPL=1          the bitplane pointers each frame shows
 *   DEMO_PC=1           68k PC/SR/INTENA/INTREQ once a frame
 *   DEMO_DIS=1 [DEMO_DISAT=hex DEMO_DISN=n]  disassembly at the end
 *   DEMO_SMC=1          code the program rewrites; DEMO_DIV=1 divisions
 *   DEMO_SPEED=n        the CPU n times a 7 MHz 68000
 *   DEMO_BLITX=pct      blits the 68k starts take pct % of the real blitter's
 *                       time (on the Pi the beam runs 2-4x while it catches up)
 *   DEMO_BLITADD=cck    ... and this much more
 *   DEMO_DISK2=f,file   puts another disk into DF0 at frame f
 *   DEMO_IRQLAG=cck     interrupts reach the CPU that much later
 *   DEMO_FAST=1, DEMO_SLOW=1  8 MB at $200000, 512 KB at $C00000
 *   DEMO_AGA=1          AGA Denise instead of ECS
 *   DEMO_CPU=68020|68030|68040  that CPU, with a 32-bit address bus
 *   DEMO_EXEC=1         a made-up exec.library: every call returns 0, AllocMem
 *                       gives $100000 (TEK - Rampage asks for memory)
 *   DEMO_EXE=1          the first argument is an Amiga program instead of an ADF,
 *                       loaded to $20000 (use with DEMO_EXEC=1)
 *   DEMO_SLAVE=file     a WHDLoad slave, the first argument is its disk image
 *   DEMO_FIRE=f0,f1..   fire button of port 2, ten frames from each of these
 *   DEMO_RIGHT=f0,f1    joystick in port 2 to the right in these frames
 *   DEMO_OPS=f0,f1      disassembly of all code run in frames f0..f1
 * First use (v1.44): Spaceballs - State of the Art (issue #6). Its pictures
 * come out right at every CPU speed and on every CPU type here. On the Pi
 * the blitter's timing measured right too; the cause was the polygon
 * clipper, which writes numbers into its own instructions just before it
 * runs them (DEMO_SMC: ~80,000 times in 1300 frames). DEMO_SMC also checks
 * that the JIT's rule for that (M68k_Translator.c smc_scan) sees each one.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "m68k.h"
#include "aga/chipset.h"

extern int aga_disk_ndrives;

#define CHIP_SIZE (2u << 20)
static uint8_t chip[CHIP_SIZE];
static aga_t *aga;
static uint8_t smc_hot[CHIP_SIZE / 2];          /* DEMO_SMC: words the JIT rule calls patched */
static unsigned smc_uncovered;
static uint8_t executed[CHIP_SIZE / 2];        /* DEMO_SMC: words run as code */
static unsigned smc_count; static int frame_no;
static unsigned div_over, div_zero, div_all;
static unsigned char ops_seen[CHIP_SIZE / 2];   /* DEMO_OPS=f0,f1: code run in those frames */
static int ops_f0 = -1, ops_f1 = -1;
/* DEMO_SLAVE=file (issue #57): a WHDLoad slave in place of a bootblock, with
   its disk image as the first argument. Only the calls simple slaves use. */
#define RES 0x1F8000u            /* the jump table: every entry an RTS */
#define SLV 0x1E0000u
static uint8_t whd_disk[4u << 20]; static unsigned whd_len;
static unsigned r32(unsigned a) { return (unsigned)chip[a] << 24 | chip[a + 1] << 16 | chip[a + 2] << 8 | chip[a + 3]; }
static unsigned r16(unsigned a) { return chip[a] << 8 | chip[a + 1]; }
static void whd_call(unsigned o)
{
    unsigned d0 = m68k_get_reg(NULL, M68K_REG_D0), d1 = m68k_get_reg(NULL, M68K_REG_D1);
    unsigned a0 = m68k_get_reg(NULL, M68K_REG_A0), a1 = m68k_get_reg(NULL, M68K_REG_A1);
    if (o == 0x28) {                                  /* DiskLoad: offset, length, disk, to */
        fprintf(stderr, "resload DiskLoad f%d %06x +%x -> %06x\n", frame_no, d0, d1, a0);
        for (unsigned i = 0; i < d1 && a0 + i < CHIP_SIZE; i++) chip[a0 + i] = d0 + i < whd_len ? whd_disk[d0 + i] : 0;
        m68k_set_reg(M68K_REG_D0, ~0u);
    } else if (o == 0x30) {                           /* CRC16: length, from */
        unsigned c = 0;
        for (unsigned i = 0; i < d0; i++) { c ^= chip[a0 + i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xA001 : 0); }
        m68k_set_reg(M68K_REG_D0, c);
    } else if (o == 0x64) {                           /* Patch: list, to */
        unsigned p = a0;
        for (;;) {
            unsigned c = r16(p), t; p += 2;
            if (!(c & 0x3FFF)) break;
            if (c & 0x8000) { t = a1 + r16(p); p += 2; } else { t = a1 + r32(p); p += 4; }
            unsigned v = r16(p); p += 2;
            switch (c & 0x3FFF) {
            case 1: p -= 2; chip[t] = 0x4E; chip[t + 1] = 0x75; break;
            case 2: case 3: { unsigned j = a0 + (int16_t)v; chip[t] = 0x4E; chip[t + 1] = (c & 0x3FFF) == 2 ? 0xF9 : 0xB9;
                              chip[t + 2] = j >> 24; chip[t + 3] = j >> 16; chip[t + 4] = j >> 8; chip[t + 5] = j; break; }
            case 6: chip[t] = v; break;
            case 7: chip[t] = v >> 8; chip[t + 1] = v; break;
            case 8: chip[t] = v >> 8; chip[t + 1] = v; chip[t + 2] = chip[p]; chip[t + 3] = chip[p + 1]; p += 2; break;
            default: fprintf(stderr, "resload Patch: command %x not known\n", c); return;
            }
        }
    } else if (o != 0x20 && o != 0x34) fprintf(stderr, "resload +%02x f%d d0 %x\n", o, frame_no, d0);
}
/* DEMO_EXE=1 (issue #116): a program with its hunks one after another, like
   LoadSeg. Returns where it starts, 0 if the file is none. */
static unsigned exe_load(const uint8_t *d, unsigned len, unsigned at)
{
#define L(x) ((x) + 4 <= len ? (unsigned)d[x] << 24 | d[(x) + 1] << 16 | d[(x) + 2] << 8 | d[(x) + 3] : 0u)
    unsigned base[64], n = L(8), p = 20 + n * 4, h = 0, a = at;
    if (L(0) != 0x3F3 || L(4) || !n || n > 64) return 0;
    for (unsigned i = 0; i < n; i++) { base[i] = a; a += (L(20 + i * 4) & 0x3FFFFFFF) * 4 + 8; }
    if (a > CHIP_SIZE) return 0;
    while (p < len && h < n) {
        unsigned t = L(p) & 0x3FFFFFFF, c = L(p + 4) & 0x3FFFFFFF; p += 4;
        if (t == 0x3E9 || t == 0x3EA) { p += 4; for (unsigned i = 0; i < c * 4 && p + i < len; i++) chip[base[h] + i] = d[p + i]; p += c * 4; }
        else if (t == 0x3EB) p += 4;
        else if (t == 0x3EC) {
            while ((c = L(p))) {
                unsigned to = L(p + 4); p += 8;
                for (; c--; p += 4) { unsigned x = base[h] + L(p), v; if (to >= n || x + 4 > CHIP_SIZE) return 0;
                    v = r32(x) + base[to]; chip[x] = v >> 24; chip[x + 1] = v >> 16; chip[x + 2] = v >> 8; chip[x + 3] = v; }
            }
            p += 4;
        } else if (t == 0x3F2) h++;
        else return 0;
    }
#undef L
    return base[0];
}
void demo_instr_hook(unsigned pc)
{
    if (whd_len && pc >= RES && pc < RES + 0x100) whd_call(pc - RES);
    if (pc < CHIP_SIZE) executed[pc >> 1] = 1;
    if (pc < CHIP_SIZE && getenv("DEMO_SMC")) {     /* every word of the instruction, operands too */
        char buf[100]; unsigned n = m68k_disassemble(buf, pc, M68K_CPU_TYPE_68000);
        for (unsigned i = 2; i < n && pc + i < CHIP_SIZE; i += 2) executed[(pc + i) >> 1] = 1;
        /* Pi4000's JIT rule (M68k_Translator.c smc_scan): an instruction that
           names an address within 2 KB of itself marks it "patched" */
        unsigned op = (chip[pc] << 8) | chip[pc + 1];
        if ((op & 0xFFFE) != 0x4EB8 && (op & 0xFFFE) != 0x4EF8)
            for (unsigned i = 2; i + 2 < n; i += 2) {
                unsigned t = (unsigned)((chip[pc+i] << 24) | (chip[pc+i+1] << 16) | (chip[pc+i+2] << 8) | chip[pc+i+3]);
                if (t >= 0x400 && t < CHIP_SIZE && t + 0x800 > pc && t < pc + 0x800)
                    for (unsigned x = t & ~1u; x < t + 4 && x < CHIP_SIZE; x += 2) smc_hot[x >> 1] = 1;
            }
    }
    if (pc < CHIP_SIZE && frame_no >= ops_f0 && frame_no <= ops_f1) ops_seen[pc >> 1] = 1;
    if (pc < CHIP_SIZE && getenv("DEMO_DIV")) {
        unsigned op = (chip[pc] << 8) | chip[pc + 1];
        if ((op & 0xF1F8) == 0x81C0 || (op & 0xF1F8) == 0x80C0) {          /* divs.w Dn,Dm / divu.w Dn,Dm */
            int sgn = (op & 0x0100) != 0;
            int dm = (op >> 9) & 7, dn = op & 7;
            uint32_t dd = m68k_get_reg(NULL, M68K_REG_D0 + dm);
            uint16_t dv = (uint16_t)m68k_get_reg(NULL, M68K_REG_D0 + dn);
            div_all++;
            if (!dv) { div_zero++; if (div_zero < 20) fprintf(stderr, "DIV0 f%d PC %06x\n", frame_no, pc); }
            else if (sgn) {
                int64_t q = (int64_t)(int32_t)dd / (int16_t)dv;
                if (q > 32767 || q < -32768) { div_over++; if (div_over < 40) fprintf(stderr, "DIVS overflow f%d PC %06x %d / %d\n", frame_no, pc, (int32_t)dd, (int16_t)dv); }
            } else {
                uint64_t q = (uint64_t)dd / dv;
                if (q > 65535) { div_over++; if (div_over < 40) fprintf(stderr, "DIVU overflow f%d PC %06x %u / %u\n", frame_no, pc, dd, dv); }
            }
        }
    }
}
static unsigned cpu_buf_writes;
static void smc_check(unsigned a, int n)
{
    if (a >= 0x5a000 && a < 0x6cb10 && frame_no > 300 && frame_no < 700) {
        cpu_buf_writes++;
        if (getenv("DEMO_BUFW") && cpu_buf_writes < 50) fprintf(stderr, "CPU writes %06x at PC %06x f%d v%d\n", a, m68k_get_reg(NULL, M68K_REG_PPC), frame_no, aga_get_vpos(aga));
    }
    if (a >= CHIP_SIZE) return;
    for (int i = 0; i < n; i += 2)
        if (executed[(a + i) >> 1]) {
            smc_count++;
            if (!smc_hot[(a + i) >> 1]) { smc_uncovered++; if (getenv("DEMO_SMC") && smc_uncovered < 20) fprintf(stderr, "SMC NOT COVERED f%d PC %06x writes %06x\n", frame_no, m68k_get_reg(NULL, M68K_REG_PPC), a + i); }
            if (getenv("DEMO_SMC") && smc_count < 400)
                fprintf(stderr, "SMC f%d PC %06x writes %06x\n", frame_no, m68k_get_reg(NULL, M68K_REG_PPC), a + i);
            executed[(a + i) >> 1] = 0;
        }
}
static int ipl;
static int64_t beam_clock;      /* colour clocks run */

/* ---- CIA ------------------------------------------------------------------ */
typedef struct {
    uint8_t pra, prb, ddra, ddrb, icr, imask, cra, crb;
    uint16_t ta, tb, ta_latch, tb_latch;
    uint32_t tod, tod_alarm, tod_latch; int tod_latched, tod_stop;
    uint8_t sdr;
} cia_t;
static cia_t ciaa, ciab;

static void update_ipl(void)
{
    /* a CIA holds its INT line while ICR bit 7 is up: Paula's PORTS/EXTER */
    if ((ciaa.icr & 0x80) || (ciab.icr & 0x80)) {
        unsigned r = aga_read(aga, 0x1E, 2);
        if ((ciaa.icr & 0x80) && !(r & 0x0008)) aga_write(aga, 0x9C, 0x8008, 2);
        if ((ciab.icr & 0x80) && !(r & 0x2000)) aga_write(aga, 0x9C, 0xA000, 2);
    }
    int l = aga_get_ipl(aga);
    /* DEMO_IRQLAG=cck: the CPU hears of a higher level that much later (the
       Pi's JIT looks for interrupts between blocks of code) */
    static int lag = -1, up; static int64_t since;
    if (lag < 0) lag = getenv("DEMO_IRQLAG") ? atoi(getenv("DEMO_IRQLAG")) : 0;
    if (lag && l > ipl) {
        if (up != l) { up = l; since = beam_clock; }
        if (beam_clock - since < lag) return;
    }
    up = 0;
    if (l != ipl) { ipl = l; m68k_set_irq(l); }
}
/* CIA interrupts reach Paula as PORTS (2) and EXTER (6) */
static void cia_irq(cia_t *c, int bit)
{
    c->icr |= bit;
    if (c->imask & bit) {
        c->icr |= 0x80;
        aga_write(aga, 0x9C, c == &ciaa ? 0x8008 : 0xA000, 2);
    }
}
static void cia_tick(cia_t *c, int n)
{
    while (n-- > 0) {
        if ((c->cra & 1) && !(c->cra & 0x20)) {
            if (c->ta == 0) {
                cia_irq(c, 1);
                c->ta = c->ta_latch;
                if (c->cra & 8) c->cra &= ~1;
                if ((c->crb & 1) && (c->crb & 0x60) == 0x40) {   /* B counts A */
                    if (c->tb == 0) { cia_irq(c, 2); c->tb = c->tb_latch; if (c->crb & 8) c->crb &= ~1; }
                    else c->tb--;
                }
            } else c->ta--;
        }
        if ((c->crb & 1) && !(c->crb & 0x60)) {
            if (c->tb == 0) { cia_irq(c, 2); c->tb = c->tb_latch; if (c->crb & 8) c->crb &= ~1; }
            else c->tb--;
        }
    }
}
static void cia_tod(cia_t *c)
{
    if (c->tod_stop) return;
    c->tod = (c->tod + 1) & 0xFFFFFF;
    if (c->tod == c->tod_alarm) cia_irq(c, 4);
}
/* DEMO_FIRE=f0,f1,..: the fire button of port 2 held for ten frames from each */
static int fire_now(void)
{
    const char *e = getenv("DEMO_FIRE");
    while (e && *e) { int f = atoi(e); if (frame_no >= f && frame_no < f + 10) return 1; e = strchr(e, ','); if (e) e++; }
    return 0;
}
static uint8_t cia_read(cia_t *c, int r)
{
    switch (r) {
    case 0: {
        uint8_t v = c->pra | ~c->ddra;
        if (c == &ciaa) {
            uint8_t b;
            v = (v & ~0xFC) | (fire_now() ? 0x40 : 0xC0);  /* port 2's: DEMO_FIRE */
            if (aga_disk_cia_pra(aga, &b)) v = (v & ~0x3C) | (b & 0x3C); else v |= 0x3C;
            v |= 0;
        }
        return v;
    }
    case 1: return c->prb | ~c->ddrb;
    case 2: return c->ddra; case 3: return c->ddrb;
    case 4: return c->ta & 0xFF; case 5: return c->ta >> 8;
    case 6: return c->tb & 0xFF; case 7: return c->tb >> 8;
    case 8: { uint32_t t = c->tod_latched ? c->tod_latch : c->tod; c->tod_latched = 0; return t & 0xFF; }
    case 9: return ((c->tod_latched ? c->tod_latch : c->tod) >> 8) & 0xFF;
    case 10: c->tod_latch = c->tod; c->tod_latched = 1; return (c->tod >> 16) & 0xFF;
    case 12: return c->sdr;
    case 13: { uint8_t v = c->icr; c->icr = 0; update_ipl(); return v; }
    case 14: return c->cra; case 15: return c->crb;
    }
    return 0xFF;
}
static void cia_write(cia_t *c, int r, uint8_t v)
{
    switch (r) {
    case 0: c->pra = v; break;
    case 1: c->prb = v; if (c == &ciab) aga_disk_cia_prb(aga, (uint8_t)(c->prb | ~c->ddrb)); break;
    case 2: c->ddra = v; break;
    case 3: c->ddrb = v; if (c == &ciab) aga_disk_cia_prb(aga, (uint8_t)(c->prb | ~c->ddrb)); break;
    case 4: c->ta_latch = (c->ta_latch & 0xFF00) | v; break;
    case 5: c->ta_latch = (uint16_t)((c->ta_latch & 0xFF) | (v << 8));
            if (!(c->cra & 1)) c->ta = c->ta_latch;
            if (c->cra & 8) { c->ta = c->ta_latch; c->cra |= 1; } break;
    case 6: c->tb_latch = (c->tb_latch & 0xFF00) | v; break;
    case 7: c->tb_latch = (uint16_t)((c->tb_latch & 0xFF) | (v << 8));
            if (!(c->crb & 1)) c->tb = c->tb_latch;
            if (c->crb & 8) { c->tb = c->tb_latch; c->crb |= 1; } break;
    case 8: if (c->crb & 0x80) c->tod_alarm = (c->tod_alarm & ~0xFF) | v; else { c->tod = (c->tod & ~0xFF) | v; c->tod_stop = 0; } break;
    case 9: if (c->crb & 0x80) c->tod_alarm = (c->tod_alarm & ~0xFF00) | (v << 8); else c->tod = (c->tod & ~0xFF00) | (v << 8); break;
    case 10: if (c->crb & 0x80) c->tod_alarm = (c->tod_alarm & ~0xFF0000) | (v << 16); else { c->tod = (c->tod & ~0xFF0000) | (v << 16); c->tod_stop = 1; } break;
    case 12: c->sdr = v; break;
    case 13: if (v & 0x80) c->imask |= v & 0x7F; else c->imask &= ~v;
             if (c->icr & c->imask & 0x7F) c->icr |= 0x80; update_ipl(); break;
    case 14: if (v & 0x10) c->ta = c->ta_latch; c->cra = v & ~0x10; break;
    case 15: if (v & 0x10) c->tb = c->tb_latch; c->crb = v & ~0x10; break;
    }
}

/* ---- memory --------------------------------------------------------------- */
static int is_chip(uint32_t a) { return a < CHIP_SIZE; }
/* DEMO_FAST=1: 8 MB fast RAM at $200000; DEMO_SLOW=1: 512 KB at $C00000 */
static uint8_t fast[8u << 20], slow[512u << 10];
static uint8_t *other(uint32_t a)
{
    static int f = -1, s = -1;
    if (f < 0) { f = getenv("DEMO_FAST") != 0; s = getenv("DEMO_SLOW") != 0; }
    if (f && a >= 0x200000 && a < 0xA00000) return fast + (a - 0x200000);
    if (s && a >= 0xC00000 && a < 0xC80000) return slow + (a - 0xC00000);
    return 0;
}
static unsigned io_r8(uint32_t a)
{
    if ((a & 0xFFF000) == 0xBFE000) return (a & 1) ? cia_read(&ciaa, (a >> 8) & 15) : 0xFF;
    if ((a & 0xFFF000) == 0xBFD000) return (a & 1) ? 0xFF : cia_read(&ciab, (a >> 8) & 15);
    if ((a & 0xFFF000) == 0xDFF000) { unsigned v = aga_read(aga, a & 0x1FE, 2); return (a & 1) ? v & 0xFF : v >> 8; }
    return 0;
}
static int cpu32;   /* DEMO_CPU=68020/68030/68040: a 32-bit address bus, nothing above 16 MB */
unsigned m68k_read_memory_8(unsigned a)  { if (cpu32 && a > 0xFFFFFF) return 0; a &= 0xFFFFFF; if (is_chip(a)) return chip[a]; if (other(a)) return *other(a); return io_r8(a); }
unsigned m68k_read_memory_16(unsigned a)
{
    if (cpu32 && a > 0xFFFFFF) return 0;
    a &= 0xFFFFFF;
    if (is_chip(a)) return (chip[a] << 8) | chip[a + 1];
    if (other(a)) return (*other(a) << 8) | *other(a + 1);
    if ((a & 0xFFF000) == 0xDFF000) { unsigned v = aga_read(aga, a & 0x1FF, 2); update_ipl(); return v; }
    return (io_r8(a) << 8) | io_r8(a + 1);
}
unsigned m68k_read_memory_32(unsigned a) { return (m68k_read_memory_16(a) << 16) | m68k_read_memory_16(a + 2); }
unsigned m68k_read_disassembler_8(unsigned a) { return m68k_read_memory_8(a); }
unsigned m68k_read_disassembler_16(unsigned a) { return m68k_read_memory_16(a); }
unsigned m68k_read_disassembler_32(unsigned a) { return m68k_read_memory_32(a); }

static void io_w8(uint32_t a, unsigned v)
{
    if ((a & 0xFFF000) == 0xBFE000) { if (a & 1) cia_write(&ciaa, (a >> 8) & 15, v); return; }
    if ((a & 0xFFF000) == 0xBFD000) { if (!(a & 1)) cia_write(&ciab, (a >> 8) & 15, v); return; }
    if ((a & 0xFFF000) == 0xDFF000) { aga_write(aga, a & 0x1FF, v, 1); update_ipl(); return; }
}
void m68k_write_memory_8(unsigned a, unsigned v)  { if (cpu32 && a > 0xFFFFFF) return; a &= 0xFFFFFF; if (is_chip(a)) { smc_check(a & ~1u, 1); chip[a] = v; } else if (other(a)) *other(a) = v; else io_w8(a, v); }
void m68k_write_memory_16(unsigned a, unsigned v)
{
    if (cpu32 && a > 0xFFFFFF) return;
    a &= 0xFFFFFF;
    if (is_chip(a)) { smc_check(a, 2); chip[a] = v >> 8; chip[a + 1] = v; return; }
    if (other(a)) { *other(a) = v >> 8; *other(a + 1) = v; return; }
    if ((a & 0xFFF000) == 0xDFF000) {
        if ((a & 0x1FF) == 0x58 && getenv("DEMO_BLITLOG")) {
            int f0 = 0, f1 = 0; sscanf(getenv("DEMO_BLITLOG"), "%d,%d", &f0, &f1);
            if (frame_no >= f0 && frame_no <= f1)
                fprintf(stderr, "blit f%d v%3d h%3d PC %06x con %04x %04x A %06x B %06x C %06x D %06x mod %d %d %d %d fw %04x lw %04x adat %04x bdat %04x size %dx%d\n",
                    frame_no, aga_get_vpos(aga), aga_get_hpos(aga), m68k_get_reg(NULL, M68K_REG_PPC),
                    aga_peek_reg(aga, 0x40), aga_peek_reg(aga, 0x42),
                    (aga_peek_reg(aga, 0x50) << 16) | aga_peek_reg(aga, 0x52), (aga_peek_reg(aga, 0x4C) << 16) | aga_peek_reg(aga, 0x4E),
                    (aga_peek_reg(aga, 0x48) << 16) | aga_peek_reg(aga, 0x4A), (aga_peek_reg(aga, 0x54) << 16) | aga_peek_reg(aga, 0x56),
                    (int16_t)aga_peek_reg(aga, 0x64), (int16_t)aga_peek_reg(aga, 0x62), (int16_t)aga_peek_reg(aga, 0x60), (int16_t)aga_peek_reg(aga, 0x66),
                    aga_peek_reg(aga, 0x44), aga_peek_reg(aga, 0x46), aga_peek_reg(aga, 0x74), aga_peek_reg(aga, 0x72),
                    (v & 0x3F) ? (v & 0x3F) : 64, (v >> 6) ? (v >> 6) : 1024);
        }
        aga_write(aga, a & 0x1FF, v & 0xFFFF, 2); update_ipl(); return;
    }
    io_w8(a, v >> 8); io_w8(a + 1, v & 0xFF);
}
void m68k_write_memory_32(unsigned a, unsigned v) { m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v & 0xFFFF); }

/* ---- hooks ---------------------------------------------------------------- */
static void hk_ipl(void *u, int l) { (void)u; (void)l; update_ipl(); }
static void hk_index(void *u, int d) { (void)u; (void)d; cia_irq(&ciab, 0x10); update_ipl(); }
static const char *outdir; static int every = 50, first = 0, frames_max = 3000;
static void hk_frame(void *u)
{
    (void)u;
    frame_no++;
    if (getenv("DEMO_BPL")) fprintf(stderr, "frame %d shows BPL1PT %06x BPL2PT %06x\n", frame_no, aga_peek_bplpt(aga, 0), aga_peek_bplpt(aga, 1));
    cia_tod(&ciaa);
    if (frame_no >= first && (frame_no - first) % every == 0) {
        char fn[512]; snprintf(fn, sizeof fn, "%s/f%05d.ppm", outdir, frame_no);
        FILE *f = fopen(fn, "wb");
        if (f) {
            const uint32_t *fb = aga_framebuffer(aga);
            fprintf(f, "P6\n%d %d\n255\n", AGA_OUT_W, AGA_OUT_H * 2);
            for (int y = 0; y < AGA_OUT_H * 2; y++)
                for (int x = 0; x < AGA_OUT_W; x++) {
                    uint32_t p = fb[(y / 2) * AGA_OUT_W + x];
                    fputc(p >> 16, f); fputc(p >> 8, f); fputc(p, f);
                }
            fclose(f);
        }
    }
}
/* DEMO_RIGHT=f0,f1: the joystick in port 2 pushed right in these frames */
static int right_f0 = -1, right_f1;
static uint16_t hk_read(void *u, uint32_t reg)
{
    (void)u;
    if (reg == 0x00C && right_f0 >= 0 && frame_no >= right_f0 && frame_no < right_f1) return 0x0003;
    return reg == 0x016 ? 0xFF00 : reg == 0x018 ? 0x3000 : 0;
}
static void hk_log(void *u, const char *m) { (void)u; if (getenv("DEMO_CORELOG")) fprintf(stderr, "[core] %s\n", m); }

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: demo_bench disk.adf outdir [frames] [every] [first]\n"); return 2; }
    outdir = argv[2];
    if (argc > 3) frames_max = atoi(argv[3]);
    if (argc > 4) every = atoi(argv[4]);
    if (argc > 5) first = atoi(argv[5]);
    static uint8_t adf[901120];
    FILE *f = fopen(argv[1], "rb");
    if (f && getenv("DEMO_SLAVE")) { whd_len = (unsigned)fread(whd_disk, 1, sizeof whd_disk, f); rewind(f); }
    size_t got = f ? fread(adf, 1, sizeof adf, f) : 0;
    if (!f || (got != sizeof adf && !whd_len && !getenv("DEMO_EXE"))) { fprintf(stderr, "no ADF\n"); return 1; }
    fclose(f);

    aga_config_t cfg = { .ntsc = 0, .blit_immediate = 0, .collisions = 0, .render = 1 };
    aga = aga_create(chip, CHIP_SIZE, &cfg);
    aga_hooks_t h; memset(&h, 0, sizeof h);
    h.ipl_changed = hk_ipl; h.frame_done = hk_frame; h.disk_index = hk_index;
    if (getenv("DEMO_RIGHT") && sscanf(getenv("DEMO_RIGHT"), "%d,%d", &right_f0, &right_f1) == 2) h.ext_read = hk_read;
    aga_set_hooks(aga, &h);
    aga_set_log(aga, hk_log, NULL);
    aga_set_ecs(aga, 1);                       /* an OCS demo: ECS Denise, as Pi4000's menu offers */
    if (getenv("DEMO_AGA")) aga_set_ecs(aga, 0);
    aga_reset(aga);
    aga_disk_insert(aga, 0, adf, sizeof adf, 1);
    ciaa.pra = 0xFF; ciaa.ddra = 0x03; ciab.prb = 0xFF; ciab.ddrb = 0xFF;
    aga_disk_cia_prb(aga, 0xFF);

    /* Kickstart's part: bootblock (2 sectors) to $40000... the code is
       position independent; called at +12 with A1 = an IOStdReq, A6 = exec */
    uint32_t bb = 0x7C000;
    memcpy(chip + bb, adf, 1024);
    uint32_t ssp = 0x7BFF0;
    chip[0] = ssp >> 24; chip[1] = ssp >> 16; chip[2] = ssp >> 8; chip[3] = ssp;
    uint32_t pc = bb + 12;
    chip[4] = pc >> 24; chip[5] = pc >> 16; chip[6] = pc >> 8; chip[7] = pc;
    if (whd_len) {
        FILE *g = fopen(getenv("DEMO_SLAVE"), "rb");
        if (!g || fseek(g, 32, SEEK_SET) || !fread(chip + SLV, 1, 0x8000, g)) { fprintf(stderr, "no slave\n"); return 1; }
        fclose(g);
        for (unsigned i = 0; i < 0x100; i += 2) { chip[RES + i] = 0x4E; chip[RES + i + 1] = 0x75; }
        pc = SLV + r16(SLV + 0x18);
        chip[4] = pc >> 24; chip[5] = pc >> 16; chip[6] = pc >> 8; chip[7] = pc;
    }
    unsigned exe = 0;
    if (getenv("DEMO_EXE") && !(exe = exe_load(adf, (unsigned)got, 0x20000))) { fprintf(stderr, "no program\n"); return 1; }
    m68k_init();
    if (getenv("DEMO_OPS")) sscanf(getenv("DEMO_OPS"), "%d,%d", &ops_f0, &ops_f1);
    m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    if (getenv("DEMO_CPU")) {
        int t = atoi(getenv("DEMO_CPU"));
        m68k_set_cpu_type(t == 68020 ? M68K_CPU_TYPE_68020 : t == 68030 ? M68K_CPU_TYPE_68030 : M68K_CPU_TYPE_68040);
        cpu32 = 1;
    }
    m68k_pulse_reset();
    m68k_set_reg(M68K_REG_A1, 0x7B000);
    m68k_set_reg(M68K_REG_A6, 0x7A000);
    if (getenv("DEMO_EXEC")) {
        uint32_t ex = 0x1F0000;
        for (int o = 6; o <= 0x300; o += 6) { chip[ex - o] = 0x70; chip[ex - o + 1] = 0; chip[ex - o + 2] = 0x4E; chip[ex - o + 3] = 0x75; }   /* moveq #0,d0; rts */
        static const uint8_t al[6] = { 0x20, 0x3C, 0x00, 0x10, 0x00, 0x00 };                                                                   /* move.l #$100000,d0 */
        memcpy(chip + ex - 0xC6, al, 6); chip[ex - 0xC0] = 0x4E; chip[ex - 0xBF] = 0x75;
        chip[4] = ex >> 24; chip[5] = ex >> 16; chip[6] = ex >> 8; chip[7] = ex;
        m68k_set_reg(M68K_REG_A6, ex);
    }
    if (exe) m68k_set_reg(M68K_REG_PC, exe);
    /* Kickstart's strap runs the bootblock in a task: user mode, interrupts on */
    m68k_set_reg(M68K_REG_SR, 0x0000);
    m68k_set_reg(M68K_REG_ISP, 0x1EFFF0);      /* setting SR does not keep it */
    m68k_set_reg(M68K_REG_USP, 0x7AFF0);
    if (whd_len) { m68k_set_reg(M68K_REG_SR, 0x2700); m68k_set_reg(M68K_REG_SP, 0x7FF00); m68k_set_reg(M68K_REG_A0, RES); }
    /* DMA on as Kickstart leaves it: master, disk, copper, bitplanes, blitter */
    aga_write(aga, 0x96, 0x83F0 | 0x0010, 2);

    static uint8_t adf2[901120]; int swap_at = -1;
    if (getenv("DEMO_DISK2")) {
        char fn[400];
        FILE *g = sscanf(getenv("DEMO_DISK2"), "%d,%399s", &swap_at, fn) == 2 ? fopen(fn, "rb") : 0;
        if (!g || fread(adf2, 1, sizeof adf2, g) != sizeof adf2) { fprintf(stderr, "no second ADF\n"); return 1; }
        fclose(g);
    }
    int lines = 0;
    while (frame_no < frames_max) {
        if (swap_at >= 0 && frame_no >= swap_at) { swap_at = -1; aga_disk_insert(aga, 0, adf2, sizeof adf2, 1); }
        int cpl = aga_cycles_per_line(aga);
        static int speed = -1;
        if (speed < 0) speed = getenv("DEMO_SPEED") ? atoi(getenv("DEMO_SPEED")) : 1;   /* x 68000 at 7 MHz */
        /* CPU and chipset take turns every 8 colour clocks, as on the Pi (issue
           #58: with whole lines, a copper list full of blits ran out of time) */
        static int bx = -1, badd = -1, rest;
        static int64_t clock_, due = -1;
        if (bx < 0) { bx = getenv("DEMO_BLITX") ? atoi(getenv("DEMO_BLITX")) : 100; badd = getenv("DEMO_BLITADD") ? atoi(getenv("DEMO_BLITADD")) : 0; }
        for (rest += cpl; rest >= 8; rest -= 8) {
            static int owed;                 /* an instruction runs over its slice: taken off the next */
            owed += 16 * speed;
            if (owed > 0) owed -= m68k_execute(owed);
            aga_run_cycles(aga, 8);
            clock_ += 8; beam_clock += 8;
            if (aga_blit_host_timed(aga)) {
                if (due < 0) { int64_t d = (int64_t)aga_blit_duration(aga) * bx / 100 + badd; due = clock_ + (d > 32 ? d : 32); }
                else if (clock_ >= due) { aga_blit_complete(aga); due = -1; }
            } else due = -1;
            update_ipl();
        }
        lines++;
        cia_tick(&ciaa, cpl / 5);
        cia_tick(&ciab, cpl / 5);
        cia_tod(&ciab);
        update_ipl();
        if (getenv("DEMO_PC") && lines % 312 == 0)
            fprintf(stderr, "frame %d PC %06x SR %04x ipl %d intena %04x intreq %04x dsklen? blits %u\n", frame_no,
                    m68k_get_reg(NULL, M68K_REG_PC), m68k_get_reg(NULL, M68K_REG_SR), ipl,
                    aga_read(aga, 0x1C, 2), aga_read(aga, 0x1E, 2), aga_blit_count(aga));
    }
    if (getenv("DEMO_OPS")) {
        char buf[100];
        for (unsigned a = 0; a < CHIP_SIZE; a += 2)
            if (ops_seen[a >> 1]) { m68k_disassemble(buf, a, M68K_CPU_TYPE_68000); fprintf(stderr, "op %06x  %s\n", a, buf); }
    }
    if (getenv("DEMO_DIS")) {
        unsigned pc = getenv("DEMO_DISAT") ? strtoul(getenv("DEMO_DISAT"),0,16) : m68k_get_reg(NULL, M68K_REG_PC) - 16; char buf[100];
        for (int i = 0; i < (getenv("DEMO_DISN") ? atoi(getenv("DEMO_DISN")) : 12); i++) { int n = m68k_disassemble(buf, pc, M68K_CPU_TYPE_68000); fprintf(stderr, "%06x  %s\n", pc, buf); pc += n; }
    }
    fprintf(stderr, "frames %d, blits %u, PC %06x, code rewritten %u times (%u not seen by the JIT rule), code words seen %u, CPU writes into the picture buffers %u, divisions %u (overflow %u, by zero %u)\n", frame_no, aga_blit_count(aga), m68k_get_reg(NULL, M68K_REG_PC), smc_count, smc_uncovered, ({unsigned n=0; for (unsigned i=0;i<CHIP_SIZE/2;i++) n+=executed[i]; n;}), cpu_buf_writes, div_all, div_over, div_zero);
    return 0;
}

/* DEMO_COPLOG: which registers the copper writes (built with copper_dbg.c) */
static unsigned cop_counts[256];
void demo_cop_note(aga_t *a, uint32_t reg, uint16_t v)
{
    (void)a; (void)v;
    cop_counts[(reg >> 1) & 255]++;
    if (getenv("DEMO_COPLOG") && reg >= 0x40 && reg <= 0x74 && frame_no > 300 && frame_no < 302)
        fprintf(stderr, "cop f%d v%d h%d: %03x = %04x\n", frame_no, aga_get_vpos(aga), aga_get_hpos(aga), reg, v);
}
