/*
 * cwoconfig.h - the global cwoagc configuration file.
 *
 * Shared by the driver and the tools. The file is
 * $XDG_CONFIG_HOME/cwoagc/config, or ~/.config/cwoagc/config when
 * XDG_CONFIG_HOME is unset, empty or not absolute. A missing file is an
 * empty configuration. Format: one `key = value` per line; blank lines and
 * lines starting with # are ignored; a key may repeat (lists); the last
 * value of a repeated key wins for a single-valued lookup. Unknown keys are
 * kept and ignored, so every tool can share the file. See docs/guide/09-configuration.md.
 */
#ifndef CWOCONFIG_H
#define CWOCONFIG_H

#include <stddef.h>

typedef struct CwoConfig {
    char **keys;
    char **values;
    size_t count;
    size_t cap;
} CwoConfig;

/* The config file path into out; returns 0, or -1 when no location can be
 * found (neither a usable XDG_CONFIG_HOME nor HOME) or out is too small. */
int cwo_config_path(char *out, size_t outSize);

/* Load the global file into c (zeroed first). Returns 0 (also when the file
 * does not exist) or -1 with a message "path:line: text" in err. */
int cwo_config_load(CwoConfig *c, char *err, size_t errSize);

/* Parse text as the file format; path is only used in messages. */
int cwo_config_parse(CwoConfig *c, const char *path, const char *text,
        char *err, size_t errSize);

/* The last value of key, or NULL. */
const char *cwo_config_get(const CwoConfig *c, const char *key);

/* The number of values of key and the i-th one, in file order. */
size_t cwo_config_count(const CwoConfig *c, const char *key);
const char *cwo_config_nth(const CwoConfig *c, const char *key, size_t i);

void cwo_config_free(CwoConfig *c);

#endif
