/* One directory walk, one short read or one inspection per service pass.
 * SPDX-License-Identifier: MIT */
#include "scan.h"
#include <string.h>

enum { PARENT, ROOT, FILES, MANIFEST, PREFLIGHT, PROGRAM, INSPECT, VERIFY_PARENT, VERIFY_ROOT };

void p4_scan_begin(p4_scan *s, const char *parent, uint8_t *code, size_t capacity)
{
    memset(s, 0, sizeof *s);
    s->parent = parent;
    s->code = code;
    s->capacity = capacity;
    s->result = P4_PENDING;
}

/* The data partition is already mounted by the storage owner. Looking at
 * the parent distinguishes an absent plugins folder from an I/O failure. */
static int parent_entry(const bm_file_t *f, void *ctx)
{
    p4_scan *s = ctx;
    if (!p4_same_name(f->name, "plugins")) return 0;
    if (++s->seen > 1) s->result = P4_DUPLICATE;
    else if (!f->is_dir || f->clus < 2) s->result = P4_IO;
    else if (s->phase == PARENT) s->root = *f;
    else if (f->clus != s->root.clus || f->size != s->root.size ||
             f->contig != s->root.contig) s->result = P4_IO;
    return s->result != P4_PENDING;
}

static int root_entry(const bm_file_t *f, void *ctx)
{
    p4_scan *s = ctx;
    if (p4_same_name(f->name, "disabled.flag")) {
        s->result = P4_DISABLED;
        return 1;
    }
    if (!f->is_dir) return 0;
    if (s->phase == VERIFY_ROOT) {
        if (s->seen >= s->count) return (s->result = P4_IO);
        const bm_file_t *old = &s->items[s->seen++].folder;
        if (f->clus != old->clus || !p4_same_name(f->name, old->name))
            return (s->result = P4_IO);
        return 0;
    }
    if (s->count == P4_PACKAGES) return (s->result = P4_LIMIT);
    p4_candidate *item = &s->items[s->count];
    item->folder = *f;
    item->status = !p4_folder_id(f->name) ? P4_ID : f->clus < 2 ? P4_IO : P4_PENDING;
    for (unsigned i = 0; i < s->count; ++i) {
        p4_candidate *other = &s->items[i];
        if (p4_same_name(f->name, other->folder.name) ||
            (f->clus >= 2 && f->clus == other->folder.clus))
            item->status = other->status = P4_DUPLICATE;
    }
    ++s->count;
    return 0;
}

static int package_entry(const bm_file_t *f, void *ctx)
{
    p4_scan *s = ctx;
    bm_file_t *dest;
    if (p4_same_name(f->name, "plugin.ini")) dest = &s->ini;
    else if (p4_same_name(f->name, "plugin.wasm")) dest = &s->program;
    else return 0;
    if (dest->name[0]) {
        s->items[s->index].status = P4_DUPLICATE;
        return 1;
    }
    *dest = *f;
    return 0;
}

/* All callbacks run under the FAT lock. Only copy metadata there. */
struct walk { p4_scan *s; unsigned entries; int (*visit)(const bm_file_t *, void *); };
static int bounded(const bm_file_t *f, void *ctx)
{
    struct walk *w = ctx;
    if (++w->entries > P4_DIRECTORY_MAX) return 1;
    return w->visit(f, w->s);
}

static p4_status list(p4_scan *s, const bm_file_t *folder,
                      int (*visit)(const bm_file_t *, void *))
{
    struct walk w = {s, 0, visit};
    s->seen = 0;
    int n = folder ? bm_fat_list_dir(folder, bounded, &w) : bm_fat_list(s->parent, bounded, &w);
    if (n < 0) return P4_IO;
    if (w.entries > P4_DIRECTORY_MAX) return P4_LIMIT;
    return P4_OK;
}

static p4_status files(p4_scan *s)
{
    s->ini.name[0] = s->program.name[0] = 0;
    p4_candidate *item = &s->items[s->index];
    p4_status rc = list(s, &item->folder, package_entry);
    if (rc != P4_OK) return rc;
    if (item->status != P4_PENDING) return item->status;
    if (!s->ini.name[0] || !s->program.name[0] || s->ini.is_dir || s->program.is_dir ||
        !s->ini.size || !s->program.size) return P4_MISSING;
    if (s->ini.size > sizeof s->bytes || s->program.size > s->capacity ||
        s->program.size > UINT32_MAX) return P4_LIMIT;
    if (s->ini.clus < 2 || s->program.clus < 2 || s->ini.clus == s->program.clus)
        return P4_IO;
    s->phase = MANIFEST;
    return P4_PENDING;
}

static p4_status read_piece(p4_scan *s, const bm_file_t *f, uint8_t *buf)
{
    uint32_t n = (uint32_t)f->size - s->offset;
    if (n > 512) n = 512;
    if (bm_fat_read_at(f, s->offset, buf + s->offset, n) != (int)n) return P4_IO;
    s->offset += n;
    if (s->offset == f->size) {
        s->offset = 0;
        s->phase = s->phase == MANIFEST ? PREFLIGHT : INSPECT;
    }
    return P4_PENDING;
}

p4_status p4_scan_step(p4_scan *s, p4_inspector inspect, void *ctx)
{
    if (s->result != P4_PENDING) return s->result;
    p4_status rc;
    if (s->phase == PARENT || s->phase == VERIFY_PARENT) {
        rc = list(s, NULL, parent_entry);
        if (rc != P4_OK) return s->result = rc;
        if (s->result != P4_PENDING) return s->result;
        if (!s->seen) return s->result = s->phase == PARENT ? P4_OK : P4_IO;
        s->phase = s->phase == PARENT ? ROOT : VERIFY_ROOT;
        return P4_PENDING;
    }
    if (s->phase == ROOT || s->phase == VERIFY_ROOT) {
        rc = list(s, &s->root, root_entry);
        if (rc != P4_OK) return s->result = rc;
        if (s->result != P4_PENDING) return s->result;
        if (s->phase == VERIFY_ROOT) return s->result = s->seen == s->count ? P4_OK : P4_IO;
        if (!s->count) return s->result = P4_OK;
        s->phase = FILES;
        return P4_PENDING;
    }
    p4_candidate *item = &s->items[s->index];
    rc = item->status;
    if (rc == P4_PENDING) {
        switch (s->phase) {
        case FILES: rc = files(s); break;
        case MANIFEST: rc = read_piece(s, &s->ini, s->bytes); break;
        case PREFLIGHT:
            rc = inspect(ctx, s->index, item->folder.name, s->bytes, (size_t)s->ini.size, NULL, 0);
            if (rc == P4_OK) {
                s->phase = PROGRAM;
                return P4_PENDING;
            }
            break;
        case PROGRAM: rc = read_piece(s, &s->program, s->code); break;
        case INSPECT:
            rc = inspect(ctx, s->index, item->folder.name, s->bytes, (size_t)s->ini.size,
                         s->code, (size_t)s->program.size);
            break;
        }
    }
    if (rc != P4_PENDING) {
        item->status = rc;
        s->offset = 0;
        s->phase = ++s->index == s->count ? VERIFY_PARENT : FILES;
    }
    return P4_PENDING;
}
