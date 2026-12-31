/* bm_chd_port.h - Pi4000: what libchdr (ext/libchdr) finds in place of a C
 * library. The compiler puts it in front of each of its files (-include), so
 * they stay as they are. Memory comes from the kernel's heap; files only from
 * the functions bm_chd.c gives it.
 * SPDX-License-Identifier: MIT
 */
#ifndef BM_CHD_PORT_H
#define BM_CHD_PORT_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void *bm_chd_malloc(size_t n);
void *bm_chd_calloc(size_t n, size_t s);
void *bm_chd_realloc(void *p, size_t n);
void  bm_chd_free(void *p);
#define malloc  bm_chd_malloc
#define calloc  bm_chd_calloc
#define realloc bm_chd_realloc
#define free    bm_chd_free

/* files by name and text formats: never asked for, but named in there */
__attribute__((unused)) static FILE  *bm_chd_no_open(const char *p, const char *m) { (void)p; (void)m; return NULL; }
__attribute__((unused)) static size_t bm_chd_no_read(void *d, size_t s, size_t n, FILE *f) { (void)d; (void)s; (void)n; (void)f; return 0; }
__attribute__((unused)) static int    bm_chd_no_close(FILE *f) { (void)f; return 0; }
__attribute__((unused)) static int    bm_chd_no_seek(FILE *f, off_t o, int w) { (void)f; (void)o; (void)w; return -1; }
__attribute__((unused)) static off_t  bm_chd_no_tell(FILE *f) { (void)f; return -1; }
__attribute__((unused)) static int    bm_chd_no_scan(const char *s, const char *f, ...) { (void)s; (void)f; return 0; }
__attribute__((unused)) static int    bm_chd_no_print(char *s, const char *f, ...) { (void)f; s[0] = 0; return 0; }
#undef  sprintf
#define fopen   bm_chd_no_open
#define fread   bm_chd_no_read
#define fclose  bm_chd_no_close
#define fseek   bm_chd_no_seek
#define fseeko  bm_chd_no_seek
#define fseeko64 bm_chd_no_seek
#define ftell   bm_chd_no_tell
#define ftello  bm_chd_no_tell
#define ftello64 bm_chd_no_tell
#define sscanf  bm_chd_no_scan
#define sprintf bm_chd_no_print
#endif
