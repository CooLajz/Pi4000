/* Fake BSC1 register bank and mailbox. No physical I/O. SPDX-License-Identifier: MIT */
#include "argon_trial.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

volatile int bm_led_pin[4], bm_gpio_joy_mode, bm_gpio_joy_req;
char bm_gpio_joy_pins[64];
static unsigned temp, flags, rev, commands[16], count, writes, reads;
static int missing, bad_map;
static uint32_t fsel, lines, regs[8];
static fan_trial t;

uintptr_t mmu_virt2phys(uintptr_t v) { return bad_map ? 0 : v + 0x0c000000ul; }
int frf_mbox_property(uint32_t *b, uint32_t n, int wait, uint32_t ms)
{
    assert(n == 64 && b[0] == n && !wait && ms == 3);
    assert(b[2] == 0x10002 && b[6] == 0x30006 && b[11] == 0x30046);
    if (missing == 1) return -1;
    b[1] = 0x80000000u;
    b[4] = b[13] = 0x80000004u;
    b[8] = missing ? 0 : 0x80000008u;
    b[5] = rev;
    b[10] = temp;
    b[14] = flags;
    return 0;
}

uint32_t p4_test_read(unsigned offset)
{
    ++reads;
    if (offset == 0x200000) return fsel;
    if (offset == 0x200034) return lines;
    assert(offset >= 0x804000 && offset <= 0x80401c && !(offset & 3));
    return regs[(offset - 0x804000) / 4];
}

void p4_test_write(unsigned offset, uint32_t v)
{
    ++writes;
    if (offset == 0x200000) {
        assert(!((v ^ fsel) & ~(63u << 6)));
        fsel = v;
        return;
    }
    assert(offset >= 0x804000 && offset <= 0x80401c && !(offset & 3));
    unsigned i = (offset - 0x804000) / 4;
    if (i == 1) { regs[1] &= ~v; return; }
    if (i == 4) {
        assert(regs[3] == 0x1a && regs[2] == 1 && count < 16);
        assert(v == 100 || v == 40 || v == 0);
        assert((fsel & (63u << 6)) == (36u << 6));
        commands[count++] = v;
    }
    if (i == 0 && (v & 128)) {
        assert(v == 0x8080 && regs[5] == 8000);
        regs[1] = 1;
    }
    regs[i] = v;
}

static void reset(void)
{
    memset(&t, 0, sizeof t);
    for (unsigned i = 0; i < 4; ++i) bm_led_pin[i] = -1;
    bm_gpio_joy_mode = bm_gpio_joy_req = 0;
    rev = 0xc03114;
    temp = 49000;
    flags = count = writes = reads = missing = bad_map = 0;
    fsel = 1u << 18;
    lines = 12;
    memcpy(regs, (uint32_t[]){0, 0x50, 5, 6, 0, 1500, 48, 64}, sizeof regs);
}

static void restored(void)
{
    assert(fsel == (1u << 18) && !regs[0] && regs[1] == 0x50);
    assert(regs[2] == 5 && regs[3] == 6 && regs[5] == 1500 && regs[6] == 48 && regs[7] == 64);
}

static void preflight(void)
{
    reset();
    assert(!fan_start(&t, 0));
    rev = 0xc03130; /* Pi 400 */
    assert(!fan_inspect(&t) && !reads);
    rev = 0xd04170; /* Pi 5 */
    assert(!fan_inspect(&t) && !reads);
    rev = 0xc03114;
    bad_map = 1;
    assert(!fan_inspect(&t) && !reads);
    bad_map = 0;
    missing = 2;
    assert(!fan_inspect(&t) && !reads);
    missing = 0;
    bm_led_pin[3] = 2;
    assert(!fan_inspect(&t) && t.result == P4_BUS_CLAIM && !reads);
    bm_led_pin[3] = -1;
    bm_gpio_joy_mode = bm_gpio_joy_req = 1;
    strcpy(bm_gpio_joy_pins, "6,7,8,9,3");
    assert(!fan_inspect(&t) && t.result == P4_BUS_CLAIM && !reads);
    strcpy(bm_gpio_joy_pins, "bmc64");
    assert(fan_inspect(&t));
    fsel |= 1u << 6;
    assert(!fan_start(&t, 0) && t.result == P4_BUS_MUX);
    fsel &= ~(1u << 6);
    lines = 4;
    assert(!fan_inspect(&t) && t.result == P4_BUS_LOW);
    lines = 12;
    regs[1] |= 1;
    assert(!fan_inspect(&t) && t.result == P4_BUS_BUSY);
    regs[1] = 0x50;
    flags = 1;
    assert(!fan_inspect(&t) && !writes);
}

static void begin(void)
{
    reset();
    assert(fan_inspect(&t) && fan_start(&t, 0) && !writes);
    assert(!fan_start(&t, 0) && !fan_inspect(&t));
}

static void tick(unsigned now)
{
    fan_step(&t, now, 0);
    if (t.bus.active) {
        assert(t.result == P4_BUS_PENDING);
        regs[1] = 0x52; /* DONE, TXD and TXE, no error */
        regs[2] = 0;
        fan_step(&t, now + 1, 0);
        assert(t.result == P4_BUS_ACK);
    }
    restored();
}

static void pattern(void)
{
    begin();
    for (unsigned ms = 0; ms <= 62000; ms += 2000) tick(ms);
    assert(count == 5 && t.writes == 5 && t.samples == 32 && t.policy_calls == 15);
    assert(!memcmp(commands, (unsigned[]){100,40,100,40,0}, 5 * sizeof *commands));
    assert(t.state == FAN_DONE && p4_stopped(&t.owner) && !fan_start(&t, 63000));
    begin();
    temp = 63000;
    for (unsigned ms = 0; ms <= 62000; ms += 2000) tick(ms);
    assert(count == 1 && t.last == 100 && t.state == FAN_DONE);
    begin();
    tick(0); tick(10000);
    missing = 1;
    tick(12000);
    assert(t.last == 100 && t.state == FAN_FAULT && p4_stopped(&t.owner));
    begin();
    tick(0); tick(32000);
    temp = 56000;
    tick(58000);
    temp = 53000;
    tick(60000); tick(62000);
    assert(t.last == 100 && t.state == FAN_DONE);
}

static void automatic(void)
{
    begin();
    tick(0); tick(32000);
    assert(t.last == 40);
    temp = 60000;
    tick(34000);
    assert(t.last == 100);
    temp = 55000;
    tick(36000);
    assert(t.last == 100);
    temp = 54999;
    tick(38000);
    assert(t.last == 40);
    flags = 4;
    tick(40000);
    assert(t.last == 100 && t.state == FAN_FAULT && p4_stopped(&t.owner));
    begin();
    tick(0);
    fan_step(&t, 1, 1);
    assert(t.state == FAN_FAULT && count == 1 && !p4_stopped(&t.owner));
    begin();
    t.owner.held[0].service[0].number++;
    fan_step(&t, 0, 0);
    assert(t.state == FAN_FAULT && !writes && t.result == P4_BUS_CLAIM);
}

static void faults(void)
{
    const unsigned status[] = {0x152, 0x252, 0x52, 0x50, 0x50};
    const p4_bus_result expected[] = {P4_BUS_NACK, P4_BUS_STRETCH, P4_BUS_INCOMPLETE,
                                      P4_BUS_TIMEOUT, P4_BUS_CANCEL};
    for (unsigned i = 0; i < 5; ++i) {
        begin();
        fan_step(&t, 0, 0);
        regs[1] = status[i];
        fan_step(&t, i == 3 ? 50 : 1, i == 4);
        assert(t.result == expected[i] && t.state == FAN_FAULT && !t.writes);
        assert(!p4_stopped(&t.owner) && t.owner.held[0].service[0].number == 0x1a);
        restored();
    }
    begin();
    fan_step(&t, 0, 0);
    fan_step(&t, 50, 0);
    assert(t.bus.active && t.result == P4_BUS_PENDING);
    fan_step(&t, 51, 0);
    assert(t.bus.active && t.result == P4_BUS_HELD && !p4_stopped(&t.owner));
    assert(t.state == FAN_FAULT && !t.writes && count == 1);
}

int main(void)
{
    preflight();
    pattern();
    automatic();
    faults();
    puts("OK: Pi 4 inventory, mailbox, BSC1, fan pattern, cooling guard, faults and teardown");
    return 0;
}
