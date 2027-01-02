/* Pi4000 M1 experiment. SPDX-License-Identifier: MIT */
#ifndef PI4000_M1_VM_H
#define PI4000_M1_VM_H
#include <stdint.h>
#include <stddef.h>

enum { M1_MAX = 128, M1_STACK = 8, M1_FUEL = 64 };
typedef struct { uint8_t bytes[M1_MAX]; size_t size; } m1_program;
enum { M1_OK, M1_FORMAT, M1_LIMIT };
int m1_load(m1_program *out, const uint8_t *bytes, size_t n);
int m1_run(const m1_program *program, uint32_t value, uint32_t *answer);
#endif
