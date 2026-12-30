/* Pi4000: the menu's languages from files (machine/arm/bm_lang.h): the file's
 * lines, quotes and escapes, UTF-8 to Latin-1, what stays English, and the
 * files of image/lang as they ship. SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../machine/arm/bm_lang.h"
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); exit(1); } } while (0)
static void *al(uint32_t n) { return calloc(1, n); }
static int freed;
static void rel(void *p) { freed++; free(p); }
int main(void)
{
    static const char t[] =
        "# Pi4000 in a test language\r\n"
        "language = \"Fran\xC3\xA7" "ais\"\r\n"
        "\"Floppy drives\" = \"Lecteurs disquette\"\n"
        "   \"Enter = yes\"   =   \"Entr\xC3\xA9" "e = oui\"   \n"
        "\" free / \" = \" libre / \"\n"
        "\"Say \\\"hi\\\"\" = \"Dis \\\"salut\\\" \\\\ ok\"\n"
        "\"Untranslated\" = \"\"\n"
        "\"Off\" = \"Arr\xC3\xAAt\"\n"
        "\"Off\" = \"Non\"\n"
        "\"Euro\" = \"\xE2\x82\xAC 5\"\n"
        "not a line\n"
        "\"No equals\" \"x\"\n"
        "\"Broken = \"y\n"
        "\"Last\" = \"Dernier\"";                         /* no newline at the end */
    struct bm_lang l; memset(&l, 0, sizeof l);
    CHECK(bm_lang_parse(&l, t, sizeof t - 1, 0, al, rel) == 0);
    CHECK(!strcmp(l.name, "Fran\xE7" "ais"));            /* Latin-1 */
    CHECK(!strcmp(bm_lang_find(&l, "Floppy drives"), "Lecteurs disquette"));
    CHECK(!strcmp(bm_lang_find(&l, "Enter = yes"), "Entr\xE9" "e = oui"));
    CHECK(!strcmp(bm_lang_find(&l, " free / "), " libre / "));      /* the spaces count */
    CHECK(!strcmp(bm_lang_find(&l, "free"), "free"));
    CHECK(!strcmp(bm_lang_find(&l, "Say \"hi\""), "Dis \"salut\" \\ ok"));
    CHECK(!strcmp(bm_lang_find(&l, "Untranslated"), "Untranslated"));
    CHECK(!strcmp(bm_lang_find(&l, "Off"), "Non"));      /* twice: the last one */
    CHECK(!strcmp(bm_lang_find(&l, "Euro"), "? 5"));     /* not in Latin-1 */
    CHECK(!strcmp(bm_lang_find(&l, "No equals"), "No equals"));
    CHECK(!strcmp(bm_lang_find(&l, "Last"), "Dernier"));
    CHECK(!strcmp(bm_lang_find(&l, ""), "") && bm_lang_find(&l, 0) == 0 && !strcmp(bm_lang_find(0, "Off"), "Off"));
    CHECK(l.n == 7);
    {   /* names only: nothing is kept */
        struct bm_lang m; memset(&m, 0, sizeof m);
        CHECK(bm_lang_parse(&m, t, sizeof t - 1, 1, al, rel) == 0 && !m.slot && !strcmp(m.name, "Fran\xE7" "ais"));
        CHECK(!strcmp(bm_lang_find(&m, "Off"), "Off"));
    }
    {   /* the files as they ship: every line read, a few texts looked at */
        static const struct { const char *code, *name, *key, *val; } shipped[] = {
            { "fr", "Fran\xE7" "ais", "Real floppy", "Lecteur r\xE9" "el" },
            { "it", "Italiano", "Real floppy", "Floppy reale" },
            { "es", "Espa\xF1" "ol", "Restart?", "\xBF" "Reiniciar?" },
        };
#ifndef ROOT
#define ROOT "."
#endif
        for (unsigned k = 0; k < sizeof shipped / sizeof shipped[0]; k++) {
            char fn[256]; snprintf(fn, sizeof fn, ROOT "/image/lang/%s.txt", shipped[k].code);
            FILE *f = fopen(fn, "rb");
            CHECK(f);
            static char b[BM_LANG_MAXFILE];
            size_t n = fread(b, 1, sizeof b, f); fclose(f);
            CHECK(n > 1000 && n < sizeof b);
            struct bm_lang x; memset(&x, 0, sizeof x);
            CHECK(bm_lang_parse(&x, b, (uint32_t)n, 0, al, rel) == 0);
            CHECK(!strcmp(x.name, shipped[k].name));
            CHECK(!strcmp(bm_lang_find(&x, "Floppy drives"), "Floppy drives") == 0);
            CHECK(!strcmp(bm_lang_find(&x, shipped[k].key), shipped[k].val));
            for (const char *p = bm_lang_find(&x, "Help"); *p; p++) CHECK(*p != '?');
            CHECK(x.n > 380);
            printf("  image/lang/%s.txt: %u texts\n", shipped[k].code, (unsigned)x.n);
        }
    }
    puts("languages from files: ok");
    return 0;
}
