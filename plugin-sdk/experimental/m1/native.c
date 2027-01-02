/* Trusted comparison only. SPDX-License-Identifier: MIT */
#include <stdint.h>
__attribute__((noinline)) uint32_t m1_native(uint32_t value)
{
    return (value & 3u) ^ 3u;
}
