/*
 * cwoconfig.c - the global cwoagc configuration file (cwoconfig.h).
 */
#define _POSIX_C_SOURCE 200809L
#include "cwoconfig.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cwo_config_path(char *out, size_t outSize)
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int n;

    if (xdg != NULL && xdg[0] == '/') {
        n = snprintf(out, outSize, "%s/cwoagc/config", xdg);
    } else if (home != NULL && home[0] == '/') {
        n = snprintf(out, outSize, "%s/.config/cwoagc/config", home);
    } else {
        return -1;
    }
    return n < 0 || (size_t)n >= outSize ? -1 : 0;
}

static int add(CwoConfig *c, const char *k, size_t kn, const char *v,
        size_t vn)
{
    if (c->count == c->cap) {
        size_t nc = c->cap == 0 ? 16 : c->cap * 2;
        char **nk = realloc(c->keys, nc * sizeof *nk);
        char **nv;

        if (nk == NULL) {
            return -1;
        }
        c->keys = nk;
        nv = realloc(c->values, nc * sizeof *nv);
        if (nv == NULL) {
            return -1;
        }
        c->values = nv;
        c->cap = nc;
    }
    c->keys[c->count] = strndup(k, kn);
    c->values[c->count] = strndup(v, vn);
    if (c->keys[c->count] == NULL || c->values[c->count] == NULL) {
        free(c->keys[c->count]);
        free(c->values[c->count]);
        return -1;
    }
    c->count++;
    return 0;
}

int cwo_config_parse(CwoConfig *c, const char *path, const char *text,
        char *err, size_t errSize)
{
    int lineNo = 0;
    const char *p = text;

    while (*p != '\0') {
        const char *end = strchr(p, '\n');
        const char *eq;
        const char *ke;
        const char *vs;
        const char *ve;
        size_t len = end != NULL ? (size_t)(end - p) : strlen(p);
        const char *line = p;
        const char *lend = p + len;

        p = end != NULL ? end + 1 : lend;
        lineNo++;
        while (line < lend && isspace((unsigned char)*line)) {
            line++;
        }
        if (line == lend || *line == '#') {
            continue;
        }
        eq = memchr(line, '=', (size_t)(lend - line));
        if (eq == NULL) {
            snprintf(err, errSize, "%s:%d: expected 'key = value'", path,
                    lineNo);
            return -1;
        }
        ke = eq;
        while (ke > line && isspace((unsigned char)ke[-1])) {
            ke--;
        }
        vs = eq + 1;
        while (vs < lend && isspace((unsigned char)*vs)) {
            vs++;
        }
        ve = lend;
        while (ve > vs && isspace((unsigned char)ve[-1])) {
            ve--;
        }
        if (ke == line) {
            snprintf(err, errSize, "%s:%d: missing key", path, lineNo);
            return -1;
        }
        if (add(c, line, (size_t)(ke - line), vs, (size_t)(ve - vs)) != 0) {
            snprintf(err, errSize, "%s: out of memory", path);
            return -1;
        }
    }
    return 0;
}

int cwo_config_load(CwoConfig *c, char *err, size_t errSize)
{
    char path[4096];
    FILE *f;
    char *buf = NULL;
    size_t len = 0;
    size_t cap = 0;
    int rc;

    memset(c, 0, sizeof *c);
    err[0] = '\0';
    if (cwo_config_path(path, sizeof path) != 0 || (f = fopen(path, "r")) == NULL) {
        return 0;
    }
    for (;;) {
        size_t n;

        if (len + 4096 + 1 > cap) {
            char *nb = realloc(buf, cap = cap * 2 + 8192);

            if (nb == NULL) {
                free(buf);
                fclose(f);
                snprintf(err, errSize, "%s: out of memory", path);
                return -1;
            }
            buf = nb;
        }
        n = fread(buf + len, 1, 4096, f);
        len += n;
        if (n == 0) {
            break;
        }
    }
    fclose(f);
    if (buf == NULL) {
        return 0;
    }
    buf[len] = '\0';
    rc = cwo_config_parse(c, path, buf, err, errSize);
    free(buf);
    if (rc != 0) {
        cwo_config_free(c);
    }
    return rc;
}

const char *cwo_config_get(const CwoConfig *c, const char *key)
{
    size_t i;

    for (i = c->count; i > 0; i--) {
        if (strcmp(c->keys[i - 1], key) == 0) {
            return c->values[i - 1];
        }
    }
    return NULL;
}

size_t cwo_config_count(const CwoConfig *c, const char *key)
{
    size_t i;
    size_t n = 0;

    for (i = 0; i < c->count; i++) {
        n += strcmp(c->keys[i], key) == 0;
    }
    return n;
}

const char *cwo_config_nth(const CwoConfig *c, const char *key, size_t n)
{
    size_t i;

    for (i = 0; i < c->count; i++) {
        if (strcmp(c->keys[i], key) == 0 && n-- == 0) {
            return c->values[i];
        }
    }
    return NULL;
}

void cwo_config_free(CwoConfig *c)
{
    size_t i;

    for (i = 0; i < c->count; i++) {
        free(c->keys[i]);
        free(c->values[i]);
    }
    free(c->keys);
    free(c->values);
    memset(c, 0, sizeof *c);
}
