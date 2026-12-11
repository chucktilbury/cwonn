/*
 * cli_bind.c
 *
 * Related: cli_bind.h.
 */
#include "cli_bind.h"

#include <stdlib.h>
#include <string.h>

struct CliArgs {
    char **items;
    size_t count;
    size_t capacity;
};

CliArgs *cliargs_new(void)
{
    return calloc(1, sizeof(CliArgs));
}

void cliargs_free(CliArgs *args)
{
    size_t i;

    if (args == NULL) {
        return;
    }
    for (i = 0; i < args->count; i++) {
        free(args->items[i]);
    }
    free(args->items);
    free(args);
}

int cliargs_add(CliArgs *args, const char *arg)
{
    size_t n;
    char *copy;

    if (args == NULL || arg == NULL) {
        return 1;
    }
    if (args->count == args->capacity) {
        size_t cap = args->capacity ? args->capacity * 2 : 8;
        char **items = realloc(args->items, cap * sizeof *items);

        if (items == NULL) {
            return 1;
        }
        args->items = items;
        args->capacity = cap;
    }
    n = strlen(arg) + 1;
    copy = malloc(n);
    if (copy == NULL) {
        return 1;
    }
    memcpy(copy, arg, n);
    args->items[args->count++] = copy;
    return 0;
}

int cli_parse_args(CommandLine *cl, const CliArgs *args)
{
    if (args == NULL) {
        return cli_parse(cl, 0, NULL);
    }
    return cli_parse(cl, (int)args->count, (const char *const *)args->items);
}

CliText *cli_help_handle(const CommandLine *cl)
{
    return (CliText *)cli_help_text(cl);
}

CliText *cli_version_handle(const CommandLine *cl)
{
    return (CliText *)cli_version_text(cl);
}

const char *clitext_c(const CliText *text)
{
    return (const char *)text;
}

void clitext_free(CliText *text)
{
    free(text);
}

int cli_add_option_c(CommandLine *cl, const char *name, int shortName,
        const char *longName, const char *description, int valueType,
        int flags, int hasDefault, const char *defaultValue, int action)
{
    CliOption o;

    memset(&o, 0, sizeof o);
    o.shortName = (char)shortName;
    o.longName = (longName != NULL && longName[0] != '\0') ? longName : NULL;
    o.name = name;
    o.description = (description != NULL && description[0] != '\0')
        ? description : NULL;
    o.valueType = (CliValueType)valueType;
    o.list = (flags & 1) != 0;
    o.required = (flags & 2) != 0;
    o.noSplit = (flags & 4) != 0;
    o.singleDash = (flags & 8) != 0;
    o.defaultValue = hasDefault ? defaultValue : NULL;
    o.action = (CliAction)action;
    return cli_add_option(cl, &o);
}

int cli_add_positional_c(CommandLine *cl, const char *name,
        const char *description, int required, int list)
{
    CliPositional p;

    p.name = name;
    p.description = description;
    p.required = required != 0;
    p.list = list != 0;
    return cli_add_positional(cl, &p);
}

size_t cli_value_count(const CommandLine *cl, const char *name)
{
    size_t n = 0;

    cli_values(cl, name, &n);
    return n;
}

const char *cli_value_at(const CommandLine *cl, const char *name, size_t i)
{
    size_t n = 0;
    const char *const *v = cli_values(cl, name, &n);

    return (v != NULL && i < n) ? v[i] : NULL;
}

size_t cli_positional_count(const CommandLine *cl)
{
    size_t n = 0;

    cli_positional_values(cl, &n);
    return n;
}

const char *cli_positional_at(const CommandLine *cl, size_t i)
{
    size_t n = 0;
    const char *const *v = cli_positional_values(cl, &n);

    return (v != NULL && i < n) ? v[i] : NULL;
}

size_t cli_event_count(const CommandLine *cl)
{
    size_t n = 0;

    cli_events(cl, &n);
    return n;
}

const char *cli_event_name_at(const CommandLine *cl, size_t i)
{
    size_t n = 0;
    const CliEvent *e = cli_events(cl, &n);

    return (e != NULL && i < n) ? e[i].name : NULL;
}

const char *cli_event_value_at(const CommandLine *cl, size_t i)
{
    size_t n = 0;
    const CliEvent *e = cli_events(cl, &n);

    return (e != NULL && i < n) ? e[i].value : NULL;
}
