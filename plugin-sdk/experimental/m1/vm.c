/* Experimental, deliberately restricted WebAssembly profile. SPDX-License-Identifier: MIT */
#include "vm.h"
#include <string.h>

/* Exactly one exported function tick(i32)->i32. No imports, memory,
 * tables, globals, custom sections, start function or extra locals.
 * All section/body lengths in this profile fit a one-byte ULEB128. */
static const uint8_t prefix[] = {
    0,97,115,109,1,0,0,0, 1,6,1,96,1,127,1,127, 3,2,1,0,
    7,8,1,4,'t','i','c','k',0,0, 10
};

static int binary(uint8_t op)
{
    return op == 0x6a || op == 0x6b || op == 0x71 || op == 0x72 || op == 0x73;
}

int m1_load(m1_program *out, const uint8_t *b, size_t n)
{
    out->size = 0;
    size_t i = sizeof prefix;
    if (n > M1_MAX || n < i + 7 || memcmp(b, prefix, i) ||
        b[i] != n-i-1 || b[i+1] != 1 || b[i+2] != n-i-3 || b[i+3] != 0)
        return M1_FORMAT;
    i += 4;
    size_t first = i;
    unsigned depth = 0;
    int loop = 0;
    while (i < n) {
        uint8_t op = b[i++];
        if (op == 0x20 || op == 0x41) {
            if (i == n || b[i++] > (op == 0x20 ? 0 : 63) || ++depth > M1_STACK)
                return M1_FORMAT;
        } else if (binary(op)) {
            if (depth < 2) return M1_FORMAT;
            depth--;
        } else if (op == 0x03) {
            if (loop || depth || i == n || b[i++] != 0x40) return M1_FORMAT;
            loop = 1;
        } else if (op == 0x0c) {
            if (!loop || depth || i == n || b[i++] != 0) return M1_FORMAT;
        } else if (op == 0x0b && loop) {
            if (depth) return M1_FORMAT;
            loop = 0;
        } else if (op == 0x0b && i == n && depth == 1) {
            memcpy(out->bytes, b + first, n - first);
            out->size = n - first;
            return M1_OK;
        } else return M1_FORMAT;
    }
    return M1_FORMAT;
}

/* Only execute a private copy validated by m1_load, never the SD buffer. */
int m1_run(const m1_program *p, uint32_t value, uint32_t *answer)
{
    uint32_t stack[M1_STACK];
    size_t pc = 0, loop = 0, sp = 0;
    if (p->size > M1_MAX) return M1_FORMAT;
    for (unsigned fuel = M1_FUEL; fuel; --fuel) {
        if (pc >= p->size) return M1_FORMAT;
        uint8_t op = p->bytes[pc++];
        switch (op) {
        case 0x20: case 0x41:
            if (sp >= M1_STACK || pc == p->size) return M1_FORMAT;
            stack[sp++] = op == 0x20 ? value : p->bytes[pc];
            pc++;
            break;
        case 0x03: loop = ++pc; break;
        case 0x0c: if (!loop) return M1_FORMAT; pc = loop; break;
        case 0x0b:
            if (loop) { loop = 0; break; }
            if (sp != 1 || pc != p->size) return M1_FORMAT;
            *answer = stack[0];
            return M1_OK;
        default: {
            if (sp < 2 || !binary(op)) return M1_FORMAT;
            uint32_t y = stack[--sp], x = stack[sp-1];
            stack[sp-1] = op == 0x6a ? x+y : op == 0x6b ? x-y :
                          op == 0x71 ? x&y : op == 0x72 ? x|y : x^y;
            break;
        }
        }
    }
    return M1_LIMIT;
}
