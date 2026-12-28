/* bm_p256sig.h on the PC: RFC 6979 A.2.5 (P-256, SHA-256, "sample"), and wrong ones refused.
 * gcc -Imachine/arm tests/test_p256sig.c machine/arm/bm_crypto.c -o /tmp/t && /tmp/t */
#include <stdio.h>
#include <stdlib.h>
#include "bm_p256sig.h"
static void hx(const char *s, uint8_t *o) { for (int i = 0; i < 32; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); o[i] = (uint8_t)v; } }
int main(void)
{
    uint8_t key[64], r[32], s[32], h[32]; int bad = 0;
    bm_sha256_t c;
    hx("60FED4BA255A9D31C961EB74C6356D68C049B8923B61FA6CE669622E60F29FB6", key);
    hx("7903FE1008B8BC99A41AE9E95628BC64F2F1B20C2D7E9F5177A3C294D4462299", key + 32);
    hx("EFD48B2AACB6A8FD1140DD9CD45E81D69D2C877B56AAF991C34D0EA84EAF3716", r);
    hx("F7CB1C942D657C41D436C7A1B6E29F65F3E900DBB9AFF4064DC4AB2F843ACDA8", s);
    bm_sha256_init(&c); bm_sha256_update(&c, "sample", 6); bm_sha256_final(&c, h);
    if (!sg_verify(h, r, s, key)) bad++, puts("right one refused");
    for (int i = 0; i < 32; i++) {
        h[i] ^= 1; if (sg_verify(h, r, s, key)) bad++; h[i] ^= 1;
        r[i] ^= 4; if (sg_verify(h, r, s, key)) bad++; r[i] ^= 4;
        s[i] ^= 2; if (sg_verify(h, r, s, key)) bad++; s[i] ^= 2;
    }
    uint8_t z[32] = { 0 };
    if (sg_verify(h, z, s, key) || sg_verify(h, r, z, key)) bad++;
    puts(bad ? "FAILED" : "ok");
    return bad != 0;
}
