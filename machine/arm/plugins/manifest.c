/* Bounded parser shared by the host tools and the future card reader.
 * SPDX-License-Identifier: MIT */
#include "manifest.h"
#include <string.h>

static int digit(char c) { return c >= '0' && c <= '9'; }
static int space(char c) { return c == ' ' || c == '\t'; }

static char *trim(char *s)
{
    while (space(*s)) ++s;
    size_t n = strlen(s);
    while (n && space(s[n - 1])) s[--n] = 0;
    return s;
}

/* Lowercase, nonempty dot-separated labels. No separators in paths. */
static int identifier(const char *s, size_t limit)
{
    size_t n = 0;
    int start = 1;
    while (*s) {
        char c = *s++;
        if (++n > limit) return 0;
        if (c == '.' || c == '-') {
            if (start || !*s || *s == '.') return 0;
        } else if (!(c >= 'a' && c <= 'z') && !digit(c)) return 0;
        start = c == '.';
    }
    return !start;
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c; }

int p4_same_name(const char *a, const char *b)
{
    while (*a && lower(*a) == lower(*b)) { ++a; ++b; }
    return !*a && !*b;
}

static int plugin_id(const char *id)
{
    return identifier(id, P4_ID_MAX) && strchr(id, '.') && strcmp(id, "disabled.flag");
}

int p4_folder_id(const char *name)
{
    char id[P4_ID_MAX + 1];
    size_t n = strlen(name);
    if (n > P4_ID_MAX) return 0;
    for (size_t i = 0; i <= n; ++i) id[i] = lower(name[i]);
    return plugin_id(id);
}

static int numbers(const char *s, uint16_t *out, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        if (i && *s++ != '.') return 0;
        if (!digit(*s) || (*s == '0' && digit(s[1]))) return 0;
        unsigned n = 0;
        do {
            n = n * 10 + (unsigned)(*s++ - '0');
            if (n > UINT16_MAX) return 0;
        } while (digit(*s));
        out[i] = (uint16_t)n;
    }
    return !*s;
}

static int version(const char *s, p4_version *v)
{
    uint16_t parts[2];
    if (!numbers(s, parts, 2) || !parts[0]) return 0;
    v->major = parts[0];
    v->minor = parts[1];
    return 1;
}

enum { FORMAT, ID, NAME, VERSION, API, PROFILE, CONFIG };
static p4_status field(p4_manifest *m, const char *key, const char *value, unsigned *seen)
{
    static const char *const keys[] = { "format", "id", "name", "version", "api", "profile", "config" };
    unsigned i = 0;
    while (i < sizeof keys / sizeof keys[0] && strcmp(key, keys[i])) ++i;
    if (i == sizeof keys / sizeof keys[0]) return P4_SYNTAX;
    if (*seen & (1u << i)) return P4_DUPLICATE;
    *seen |= 1u << i;
    switch (i) {
    case FORMAT:
        return !strcmp(value, "1") ? P4_OK : P4_FORMAT;
    case ID:
        if (!plugin_id(value)) return P4_ID;
        strcpy(m->id, value);
        return P4_OK;
    case NAME:
        if (strlen(value) >= sizeof m->name) return P4_LIMIT;
        for (const char *p = value; *p; ++p)
            if ((unsigned char)*p < 32 || (unsigned char)*p > 126) return P4_SYNTAX;
        strcpy(m->name, value);
        return P4_OK;
    case VERSION:
        return numbers(value, m->release, 3) ? P4_OK : P4_SYNTAX;
    case API:
        return version(value, &m->api) ? P4_OK : P4_SYNTAX;
    case PROFILE:
        if (!identifier(value, P4_KEY_MAX)) return P4_SYNTAX;
        strcpy(m->profile, value);
        return P4_OK;
    case CONFIG:
        return numbers(value, &m->config, 1) && m->config ? P4_OK : P4_SYNTAX;
    default:
        return P4_SYNTAX;
    }
}

static p4_status service(p4_manifest *m, const char *key, const char *value,
                         int optional, unsigned line)
{
    if (!identifier(key, P4_KEY_MAX)) return P4_SYNTAX;
    for (unsigned i = 0; i < m->count; ++i)
        if (!strcmp(m->services[i].key, key)) return P4_DUPLICATE;
    if (m->count == P4_SERVICE_MAX) return P4_LIMIT;
    p4_requirement *r = &m->services[m->count];
    if (!version(value, &r->version)) return P4_SYNTAX;
    strcpy(r->key, key);
    r->optional = (uint8_t)optional;
    r->line = (uint16_t)line;
    ++m->count;
    return P4_OK;
}

p4_status p4_parse(p4_manifest *out, const char *directory, const uint8_t *ini,
                   size_t length, unsigned *line)
{
    enum { PLUGIN = 1, REQUIRES = 2, OPTIONAL = 4 };
    unsigned section = 0, sections = 0, fields = 0;
    memset(out, 0, sizeof *out);
    *line = 0;
    if (length > P4_INI_MAX) return P4_LIMIT;
    size_t pos = length >= 3 && !memcmp(ini, "\xef\xbb\xbf", 3) ? 3 : 0;
    while (pos < length) {
        char buf[P4_LINE_MAX + 1];
        size_t n = 0;
        ++*line;
        while (pos < length && ini[pos] != '\n') {
            uint8_t c = ini[pos++];
            if (c == '\r' && pos < length && ini[pos] == '\n') break;
            if ((c < 32 && c != '\t') || c == 127) return P4_SYNTAX;
            if (n == P4_LINE_MAX) return P4_LIMIT;
            buf[n++] = (char)c;
        }
        if (pos < length) ++pos;
        buf[n] = 0;
        char *key = trim(buf);
        if (!*key || *key == '#' || *key == ';') continue;
        if (*key == '[') {
            if (!strcmp(key, "[plugin]")) section = PLUGIN;
            else if (!strcmp(key, "[requires]")) section = REQUIRES;
            else if (!strcmp(key, "[optional]")) section = OPTIONAL;
            else return P4_SYNTAX;
            if (section & sections) return P4_DUPLICATE;
            if (!sections && section != PLUGIN) return P4_SYNTAX;
            sections |= section;
            continue;
        }
        char *value = strchr(key, '=');
        if (!section || !value) return P4_SYNTAX;
        *value++ = 0;
        key = trim(key);
        value = trim(value);
        if (!*key || !*value) return P4_SYNTAX;
        p4_status rc = section == PLUGIN ? field(out, key, value, &fields)
                                        : service(out, key, value, section == OPTIONAL, *line);
        if (rc != P4_OK) return rc;
    }
    *line = 0;
    unsigned required = (1u << CONFIG) - 1u;
    if ((fields & required) != required) return P4_MISSING;
    return p4_same_name(directory, out->id) ? P4_OK : P4_ID;
}
