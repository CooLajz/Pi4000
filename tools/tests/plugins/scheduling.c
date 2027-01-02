/* The same pure service tests run on the host and in a disposable Pi build.
 * The inventory is synthetic. No pins, buses or sockets are opened.
 * SPDX-License-Identifier: MIT */
#include "dispatch.h"
#include <string.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
#define PIN(n) (1u << (n))
#define GPIO(n) ((p4_resource){P4_OUTPUT, 0, (n)})
#define I2C(n) ((p4_resource){P4_I2C, 1, (n)})
#define SPI(n) ((p4_resource){P4_SPI, 0, (n)})

static p4_dispatch owner;
static p4_live live[P4_PACKAGES];
static p4_conflict conflict;
static const p4_adapter adapter = {.profile = "test.owner"};

static void reset(void)
{
    memset(&owner, 0, sizeof owner);
    memset(live, 0, sizeof live);
    owner.board.header = 0x0ffffffcu;
    owner.board.occupied = PIN(14) | PIN(15) | PIN(17) | PIN(22);
    owner.board.bus[0].kind = P4_SPI;
    owner.board.bus[0].pins = PIN(9) | PIN(10) | PIN(11);
    owner.board.bus[1].kind = P4_I2C;
    owner.board.bus[1].pins = PIN(2) | PIN(3);
    owner.board.kernel.service[0] = (p4_resource){P4_LISTENER, 0, 80};
    for (unsigned i = 0; i < P4_PACKAGES; ++i) {
        live[i].binding = (p4_binding){&adapter, 3, 1};
        live[i].digest[0] = (uint8_t)(i + 1);
        for (unsigned j = 0; j < 2; ++j)
            live[i].settings.by_service[j] = (m2_target){1 + 2 * i + j, 1};
    }
}

static uint64_t open_slot(unsigned i, p4_resource a, p4_resource b)
{
    p4_claims set = {.service = {a, b}};
    return p4_open(&owner, i, &live[i], &set, 3, &conflict);
}

static uint64_t start(unsigned i, p4_resource a)
{
    uint64_t session = open_slot(i, a, (p4_resource){0});
    return p4_ready(&owner, session, 0) ? session : 0;
}

static int reservations(void)
{
    reset();
    p4_job j;
    CHECK(!open_slot(0, GPIO(5), GPIO(17)));
    CHECK(conflict.service == 1 && conflict.owner == P4_KERNEL);
    CHECK(!start(0, GPIO(14)) && !start(0, GPIO(22)));
    owner.board.occupied |= PIN(2);
    CHECK(!start(0, I2C(0x1a)) && conflict.owner == P4_KERNEL);
    owner.board.occupied &= ~PIN(2);
    CHECK(!start(0, GPIO(32)) && !start(0, I2C(0x78)));
    CHECK(!start(0, (p4_resource){P4_I2C, P4_BUSES, 10}));
    CHECK(!start(0, (p4_resource){P4_LISTENER, 0, 80}) && conflict.owner == P4_KERNEL);
    CHECK(!open_slot(0, I2C(0x1a), GPIO(2)) && conflict.owner == 0);
    uint64_t a = start(1, GPIO(5));
    CHECK(a && !start(0, (p4_resource){P4_INPUT, 0, 5}) && conflict.owner == 1);
    CHECK(!p4_reserve(&owner.board, owner.held, 1, &(p4_claims){0}, 0, &conflict));
    CHECK(!start(0, GPIO(5)) && conflict.owner == 1);
    uint64_t b = start(2, I2C(0x1a));
    CHECK(b && !start(0, GPIO(3)) && conflict.owner == 2);
    CHECK(!open_slot(0, GPIO(6), I2C(0x1a)) && conflict.owner == 2);
    CHECK(start(3, GPIO(6)) && start(4, I2C(0x40)));
    CHECK(start(5, SPI(8)) && start(6, SPI(7)));
    CHECK(!start(0, SPI(8)) && !start(0, GPIO(10)) && !start(0, GPIO(7)));
    CHECK(!start(0, SPI(11)) && !start(0, SPI(2)));
    /* A failed initializer must settle its hardware before reuse. */
    uint64_t failed = open_slot(0, GPIO(12), GPIO(13));
    CHECK(failed && p4_submit(&owner, failed, 0, P4_ORDERED, 1, 0, 10) == P4_DENIED);
    p4_stop(&owner, failed, 1);
    CHECK(!p4_ready(&owner, failed, 1) && !start(7, GPIO(12)));
    CHECK(p4_poll(&owner, 1, &j) == P4_CLEANUP && j.session == failed);
    CHECK(!p4_closed(&owner, failed, 0) && owner.clients[0].phase == P4_HELD);
    CHECK(!start(7, GPIO(13)) && p4_closed(&owner, failed, 1));
    CHECK(open_slot(7, GPIO(12), GPIO(13)));
    return 0;
}

static int queues(void)
{
    reset();
    p4_job j;
    uint64_t a = start(0, GPIO(12)), b = start(1, GPIO(13));
    CHECK(a && b);
    CHECK(p4_submit(&owner, a, 16, P4_LATEST, 1, 0, 100) == P4_DENIED);
    CHECK(p4_submit(&owner, a, 0, P4_LATEST, 1, 0, 0) == P4_DENIED);
    CHECK(p4_submit(&owner, a, 0, P4_LATEST, 1, 0, 100) == P4_QUEUED);
    CHECK(p4_submit(&owner, a, 0, P4_LATEST, 2, 0, 100) == P4_REPLACED);
    for (unsigned n = 3; n < 6; ++n)
        CHECK(p4_submit(&owner, a, 0, P4_ORDERED, n, 0, 100) == P4_QUEUED);
    CHECK(p4_submit(&owner, a, 0, P4_LATEST, 9, 0, 100) == P4_FULL);
    CHECK(owner.clients[0].peak == P4_DEPTH && owner.clients[0].full == 1);
    CHECK(p4_submit(&owner, b, 0, P4_ORDERED, 7, 0, 100) == P4_QUEUED);
    CHECK(p4_poll(&owner, 1, &j) == P4_BEGIN_IO && j.session == a && j.request.value == 2);
    uint64_t old = j.ticket;
    CHECK(p4_complete(&owner, a, old, 1));
    CHECK(p4_poll(&owner, 1, &j) == P4_BEGIN_IO && j.session == b);
    CHECK(p4_complete(&owner, b, j.ticket, 1));
    for (unsigned n = 3; n < 6; ++n) {
        CHECK(p4_poll(&owner, 2, &j) == P4_BEGIN_IO && j.request.value == n);
        CHECK(!p4_complete(&owner, a, old, 2));
        CHECK(p4_complete(&owner, a, j.ticket, 2));
    }
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 0, 3, 5) == P4_QUEUED);
    CHECK(p4_submit(&owner, b, 1, P4_ORDERED, 0, 3, 50) == P4_QUEUED);
    live[1].settings.by_service[1].generation++;
    CHECK(p4_poll(&owner, 8, &j) == P4_IDLE && owner.clients[0].expired == 1);
    CHECK(owner.clients[1].cancelled == 1 && owner.clients[1].phase == P4_LIVE);
    CHECK(p4_submit(&owner, b, 0, P4_ORDERED, 0, 8, 50) == P4_QUEUED);
    live[1].settings.by_service[0].object++;
    CHECK(p4_poll(&owner, 9, &j) == P4_CLEANUP && j.session == b);
    CHECK(p4_closed(&owner, b, 1));
    return 0;
}

/* A third device can keep moving the global cursor back to slot zero
 * while the bus is busy. Bus arbitration must still alternate A and B. */
static int fair_bus(void)
{
    reset();
    p4_job j;
    uint64_t a = start(0, I2C(0x1a)), b = start(1, I2C(0x40)), c = start(2, SPI(8));
    CHECK(a && b && c);
    for (unsigned n = 0; n < 32; ++n) {
        uint64_t expected = n % 2 ? b : a;
        CHECK(p4_submit(&owner, a, 0, P4_LATEST, n, n, 10) <= P4_REPLACED);
        CHECK(p4_submit(&owner, b, 0, P4_LATEST, n, n, 10) <= P4_REPLACED);
        CHECK(p4_submit(&owner, c, 0, P4_ORDERED, n, n, 10) == P4_QUEUED);
        CHECK(p4_poll(&owner, n, &j) == P4_BEGIN_IO && j.session == expected);
        uint64_t ticket = j.ticket;
        CHECK(p4_poll(&owner, n, &j) == P4_BEGIN_IO && j.session == c);
        CHECK(p4_complete(&owner, c, j.ticket, n));
        CHECK(p4_poll(&owner, n, &j) == P4_IDLE);
        CHECK(p4_complete(&owner, expected, ticket, n));
    }
    return 0;
}

static int cancellation(void)
{
    reset();
    p4_job j;
    uint64_t a = start(0, I2C(0x1a)), b = start(1, I2C(0x40)), c = start(2, SPI(8));
    CHECK(a && b && c);
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 50, 0, 10) == P4_QUEUED);
    CHECK(p4_submit(&owner, b, 0, P4_ORDERED, 1, 0, 1000) == P4_QUEUED);
    CHECK(p4_submit(&owner, c, 0, P4_ORDERED, 2, 0, 50) == P4_QUEUED);
    CHECK(p4_poll(&owner, 0, &j) == P4_BEGIN_IO && j.session == a);
    uint64_t first = j.ticket;
    CHECK(p4_poll(&owner, 1, &j) == P4_BEGIN_IO && j.session == c);
    CHECK(p4_complete(&owner, c, j.ticket, 1));
    CHECK(p4_poll(&owner, 9, &j) == P4_IDLE);
    CHECK(p4_poll(&owner, 10, &j) == P4_CANCEL_IO && j.ticket == first);
    CHECK(!p4_closed(&owner, a, 1) && !start(3, I2C(0x1a)));
    CHECK(p4_poll(&owner, 300, &j) == P4_IDLE && owner.clients[0].phase == P4_HELD);
    CHECK(!p4_complete(&owner, a, first, 301));
    CHECK(p4_poll(&owner, 301, &j) == P4_BEGIN_IO && j.session == b);
    CHECK(p4_complete(&owner, b, j.ticket, 301));
    CHECK(p4_poll(&owner, 302, &j) == P4_CLEANUP && j.session == a);
    CHECK(p4_closed(&owner, a, 1));
    uint64_t again = start(0, I2C(0x1a));
    CHECK(again && again != a && !p4_complete(&owner, a, first, 303));
    p4_stop(&owner, a, 304);
    CHECK(owner.clients[0].phase == P4_LIVE);
    for (unsigned i = 0; i < P4_DEPTH; ++i)
        CHECK(p4_submit(&owner, again, 0, P4_ORDERED, i, 304, 10) == P4_QUEUED);
    p4_stop_all(&owner, 305);
    CHECK(p4_submit(&owner, again, 0, P4_ORDERED, 5, 305, 10) == P4_DENIED);
    CHECK(owner.clients[0].cancelled == P4_DEPTH && !start(3, GPIO(5)));
    for (unsigned i = 0; i < 3; ++i) {
        CHECK(p4_poll(&owner, 305, &j) == P4_CLEANUP);
        CHECK(p4_closed(&owner, j.session, 1));
    }
    CHECK(p4_poll(&owner, 306, &j) == P4_IDLE);
    return 0;
}

static int revoke(void)
{
    reset();
    p4_job j;
    uint64_t a = open_slot(0, GPIO(5), GPIO(6));
    CHECK(a && p4_ready(&owner, a, 0));
    CHECK(p4_submit(&owner, a, 1, P4_ORDERED, 1, 0, 10) == P4_QUEUED);
    CHECK(p4_poll(&owner, 0, &j) == P4_BEGIN_IO);
    uint64_t ticket = j.ticket;
    live[0].binding.available = 1;
    CHECK(p4_poll(&owner, 1, &j) == P4_CANCEL_IO && j.ticket == ticket);
    live[0].binding.available = 3;
    CHECK(!p4_complete(&owner, a, ticket, 1));
    CHECK(p4_submit(&owner, a, 1, P4_ORDERED, 1, 1, 10) == P4_DENIED);
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 1, 1, 10) == P4_QUEUED);
    CHECK(p4_poll(&owner, 1, &j) == P4_BEGIN_IO);
    live[0].digest[0]++;
    CHECK(!p4_complete(&owner, a, j.ticket, 2));
    CHECK(p4_poll(&owner, 2, &j) == P4_CLEANUP && p4_closed(&owner, a, 1));
    CHECK(!p4_closed(&owner, a, 1));
    owner.sessions.last = UINT64_MAX;
    CHECK(!start(0, GPIO(5)));
    return 0;
}

static int limits(void)
{
    reset();
    p4_job j;
    p4_claims set = {.service = {GPIO(5), GPIO(17)}};
    CHECK(!p4_open(&owner, 0, &live[0], &set, 2, &conflict));
    uint64_t a = p4_open(&owner, 0, &live[0], &set, 1, &conflict);
    CHECK(a && p4_ready(&owner, a, 0) && !owner.held[0].service[1].kind);
    CHECK(p4_submit(&owner, a, 1, P4_ORDERED, 1, 0, 100) == P4_DENIED);
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 1, 0, P4_MAX_WAIT_MS + 1) == P4_DENIED);
    for (unsigned i = 0; i < P4_DEPTH; ++i)
        CHECK(p4_submit(&owner, a, 0, P4_ORDERED, i, 0, 1) == P4_QUEUED);
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 1, 1, 2) == P4_QUEUED);
    CHECK(owner.clients[0].expired == P4_DEPTH);
    owner.last_ticket = UINT64_MAX - 1;
    CHECK(p4_poll(&owner, 1, &j) == P4_BEGIN_IO && j.ticket == UINT64_MAX);
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 1, 3, 5) == P4_DENIED);
    CHECK(!p4_complete(&owner, a, j.ticket, 3));
    CHECK(p4_poll(&owner, 3, &j) == P4_CLEANUP && p4_closed(&owner, a, 1));
    a = start(0, GPIO(5));
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 1, UINT64_MAX - 1, 2) == P4_DENIED);
    CHECK(p4_submit(&owner, a, 0, P4_ORDERED, 1, UINT64_MAX - 1, 1) == P4_QUEUED);
    CHECK(p4_poll(&owner, UINT64_MAX - 1, &j) == P4_IDLE && owner.shutdown);
    CHECK(p4_poll(&owner, UINT64_MAX, &j) == P4_CLEANUP && p4_closed(&owner, a, 1));
    CHECK(p4_stopped(&owner));
    return 0;
}

/* A stalled WebDAV response shares the scheduler with the LED, a display
 * refresh and the fan. Only work items are modeled here, no protocols. */
static int combined(void)
{
    reset();
    p4_job j;
    p4_resource port = {P4_LISTENER, 0, 8443};
    uint64_t dav = start(0, port);
    uint64_t peers[] = {start(1, GPIO(5)), start(2, (p4_resource){0}), start(3, I2C(0x1a))};
    CHECK(dav && !start(4, port) && conflict.owner == 0);
    CHECK(p4_submit(&owner, dav, 0, P4_ORDERED, 0, 0, 1000) == P4_QUEUED);
    CHECK(p4_poll(&owner, 0, &j) == P4_BEGIN_IO && j.session == dav);
    uint64_t ticket = j.ticket;
    for (unsigned i = 0; i < P4_DEPTH; ++i)
        CHECK(p4_submit(&owner, dav, 0, P4_ORDERED, i, 0, 1000) == P4_QUEUED);
    CHECK(p4_submit(&owner, dav, 0, P4_ORDERED, 5, 0, 1000) == P4_FULL);
    for (unsigned ms = 1; ms <= 100; ++ms) {
        for (unsigned i = 0; i < 3; ++i)
            CHECK(p4_submit(&owner, peers[i], 0, P4_LATEST, ms, ms, 20) == P4_QUEUED);
        for (unsigned i = 0; i < 3; ++i) {
            CHECK(p4_poll(&owner, ms, &j) == P4_BEGIN_IO && j.session == peers[i]);
            CHECK(p4_complete(&owner, j.session, j.ticket, ms));
        }
    }
    CHECK(!p4_stopped(&owner));
    p4_stop_all(&owner, 101);
    p4_stop_all(&owner, 102);
    CHECK(p4_poll(&owner, 102, &j) == P4_CANCEL_IO && j.ticket == ticket);
    CHECK(owner.clients[0].cancelled == P4_DEPTH + 1);
    for (unsigned i = 0; i < 3; ++i) {
        CHECK(p4_poll(&owner, 102, &j) == P4_CLEANUP);
        CHECK(p4_closed(&owner, j.session, 1));
    }
    CHECK(p4_poll(&owner, 351, &j) == P4_IDLE && !p4_stopped(&owner));
    CHECK(owner.clients[0].phase == P4_HELD && owner.held[0].service[0].number == 8443);
    CHECK(!p4_complete(&owner, dav, ticket, 352));
    CHECK(p4_poll(&owner, 352, &j) == P4_CLEANUP && j.session == dav);
    CHECK(!p4_stopped(&owner) && p4_closed(&owner, dav, 1));
    CHECK(p4_stopped(&owner) && !start(4, port));
    return 0;
}

int scheduling_checks(void)
{
    int rc = reservations();
    if (!rc) rc = queues();
    if (!rc) rc = fair_bus();
    if (!rc) rc = cancellation();
    if (!rc) rc = revoke();
    if (!rc) rc = limits();
    if (!rc) rc = combined();
    return rc;
}

#ifdef BM_FAT_HOST_TEST
#include <stdio.h>
int main(void)
{
    int rc = scheduling_checks();
    if (rc) fprintf(stderr, "Scheduling check failed on line %d\n", rc);
    else printf("OK: reservations, queues, bus fairness, revocation, drain, 300 peer jobs, owner=%zu bytes\n",
                sizeof owner);
    return rc != 0;
}
#endif
