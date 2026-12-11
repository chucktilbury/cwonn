/*
 * cli.c
 *
 * Author: Copilot App for cwoagc
 * Date:   2026-11-24
 * Related: cli.h (interface), cli_internal.h (data), cli_text.c (queries
 *          and generated text).
 *
 * Registration and parsing for the command-line parser. The parsing rules
 * are those of the smallcpp C++ original:
 *   --name value, --name=value, -n value, -nvalue, -n=value
 *   -abc is a group of short options; a short option that takes a value
 *       ends the group and takes the rest of the word (or the next word)
 *   -name for an option registered with singleDash
 *   "--" ends option parsing; "-" alone is a positional
 *   a separate value may start with a dash ("--count -5")
 *   the last value of a non-list option wins
 *
 * Change list:
 *   Copilot App, 2026-11-24: first version, ported from smallcpp.
 *   Copilot App, 2026-11-26: build-time label buffer size.
 */
#include "cli_internal.h"

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Bytes of an option label in a message (CMake: CWOAGC_CLI_LABEL_SIZE). */
#ifndef CLI_LABEL_SIZE
#define CLI_LABEL_SIZE 96
#endif

char *cli_strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *copy = CLI_MALLOC(n);

    if (copy != NULL) {
        memcpy(copy, s, n);
    }
    return copy;
}

static char *dup_n(const char *s, size_t n)
{
    char *copy = CLI_MALLOC(n + 1);

    if (copy != NULL) {
        memcpy(copy, s, n);
        copy[n] = '\0';
    }
    return copy;
}

static char *dup_opt(const char *s)
{
    return s == NULL ? NULL : cli_strdup(s);
}

/* ---- string lists ---- */

static int list_reserve(StrList *l, size_t need)
{
    char **items;
    size_t cap;

    if (need <= l->cap) {
        return 0;
    }
    cap = l->cap == 0 ? 4 : l->cap;
    while (cap < need) {
        cap *= 2;
    }
    items = CLI_REALLOC(l->items, cap * sizeof *items);
    if (items == NULL) {
        return -1;
    }
    l->items = items;
    l->cap = cap;
    return 0;
}

static int list_push(StrList *l, char *owned)
{
    if (list_reserve(l, l->count + 1) != 0) {
        return -1;
    }
    l->items[l->count++] = owned;
    return 0;
}

static void list_clear(StrList *l)
{
    size_t i;

    for (i = 0; i < l->count; i++) {
        free(l->items[i]);
    }
    l->count = 0;
}

static void list_free(StrList *l)
{
    list_clear(l);
    free(l->items);
    l->items = NULL;
    l->cap = 0;
}

static void events_clear(EventList *e)
{
    size_t i;

    for (i = 0; i < e->count; i++) {
        free((char *)e->items[i].value);
    }
    e->count = 0;
}

static int events_push(EventList *e, const char *name, const char *value)
{
    char *copy;

    if (e->count == e->cap) {
        size_t cap = e->cap == 0 ? 8 : e->cap * 2;
        CliEvent *items = CLI_REALLOC(e->items, cap * sizeof *items);

        if (items == NULL) {
            return -1;
        }
        e->items = items;
        e->cap = cap;
    }
    copy = cli_strdup(value);
    if (copy == NULL) {
        return -1;
    }
    e->items[e->count].name = name;
    e->items[e->count].value = copy;
    e->count++;
    return 0;
}

/* ---- helpers ---- */

static void set_error(CommandLine *cl, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(cl->error, sizeof cl->error, fmt, ap);
    va_end(ap);
}

static void label(const Opt *opt, char *buf, size_t size)
{
    if (opt->longName == NULL) {
        snprintf(buf, size, "-%c", opt->shortName);
    } else {
        snprintf(buf, size, "--%s", opt->longName);
    }
}

static CliStatus opt_error(CommandLine *cl, const Opt *opt, const char *text)
{
    char buf[CLI_LABEL_SIZE];

    label(opt, buf, sizeof buf);
    set_error(cl, "option %s %s", buf, text);
    return CLI_ERR_PARSE;
}

int cli_is_flag(const Opt *opt)
{
    return opt->valueType == CLI_SWITCH || opt->valueType == CLI_COUNTER;
}

/* A signed decimal that fits in 64 bits: no plus sign, no spaces. */
static int parse_number(const char *s, long long *out)
{
    unsigned long long v = 0;
    unsigned long long limit = LLONG_MAX;
    int neg = 0;

    if (*s == '-') {
        neg = 1;
        limit += 1;
        s++;
    }
    if (*s == '\0') {
        return 0;
    }
    for (; *s != '\0'; s++) {
        unsigned digit;

        if (*s < '0' || *s > '9') {
            return 0;
        }
        digit = (unsigned)(*s - '0');
        if (v > (limit - digit) / 10) {
            return 0;
        }
        v = v * 10 + digit;
    }
    *out = neg ? (long long)(0 - v) : (long long)v;
    return 1;
}

int cli_number(const CommandLine *cl, const char *name, long long *out)
{
    const char *v = cli_value(cl, name);
    const Opt *opt = cli_find_opt(cl, name);

    if (v == NULL || opt == NULL || opt->valueType != CLI_NUMBER) {
        return 0;
    }
    return parse_number(v, out);
}

/*
 * Split at sep. A trailing separator adds no empty item. "a::b" has an
 * empty middle item. sep 0 means no split.
 */
static int split_list(const char *value, char sep, StrList *out)
{
    size_t len = strlen(value);
    size_t start = 0;

    if (sep == '\0') {
        char *item = cli_strdup(value);

        if (item == NULL || list_push(out, item) != 0) {
            free(item);
            return -1;
        }
        return 0;
    }
    while (start <= len) {
        const char *found = strchr(value + start, sep);
        size_t end = found != NULL ? (size_t)(found - value) : len;
        char *item = dup_n(value + start, end - start);

        if (item == NULL || list_push(out, item) != 0) {
            free(item);
            return -1;
        }
        if (found == NULL || end + 1 == len) {
            break;
        }
        start = end + 1;
    }
    return 0;
}

/* Split a value and check it. Fills items; the caller frees it. */
static CliStatus split_checked(
        CommandLine *cl,
        const Opt *opt,
        const char *value,
        StrList *items)
{
    size_t i;
    char sep = opt->noSplit ? '\0' : opt->separator;

    if (!opt->list) {
        sep = '\0';
    }
    if (split_list(value, sep, items) != 0) {
        return CLI_ERR_MEMORY;
    }
    if (opt->valueType == CLI_NUMBER) {
        for (i = 0; i < items->count; i++) {
            long long ignored;

            if (!parse_number(items->items[i], &ignored)) {
                return opt_error(cl, opt, "requires a number");
            }
        }
    }
    return CLI_OK;
}

/* All failure points come before the first change to the option. */
static CliStatus record_value(
        CommandLine *cl,
        Opt *opt,
        const char *value,
        int provided)
{
    StrList items = {NULL, 0, 0};
    CliStatus st = split_checked(cl, opt, value, &items);
    size_t i;

    if (st == CLI_OK) {
        size_t have = opt->list ? opt->values.count : 0;

        if (list_reserve(&opt->values, have + items.count) != 0) {
            st = CLI_ERR_MEMORY;
        }
    }
    if (st != CLI_OK) {
        list_free(&items);
        return st;
    }
    if (!opt->list) {
        list_clear(&opt->values);
    }
    for (i = 0; i < items.count; i++) {
        opt->values.items[opt->values.count++] = items.items[i];
    }
    free(items.items);
    if (provided) {
        opt->provided = 1;
    }
    return CLI_OK;
}

/* ---- life cycle and registration ---- */

CommandLine *cli_new(
        const char *programName,
        const char *description,
        const char *version)
{
    CommandLine *cl;

    if (programName == NULL || description == NULL || version == NULL) {
        return NULL;
    }
    cl = CLI_MALLOC(sizeof *cl);
    if (cl == NULL) {
        return NULL;
    }
    memset(cl, 0, sizeof *cl);
    cl->program = cli_strdup(programName);
    cl->description = cli_strdup(description);
    cl->version = cli_strdup(version);
    if (cl->program == NULL || cl->description == NULL
            || cl->version == NULL) {
        cli_free(cl);
        return NULL;
    }
    return cl;
}

static void opt_free(Opt *o)
{
    free(o->longName);
    free(o->name);
    free(o->description);
    free(o->defaultValue);
    list_free(&o->values);
}

void cli_free(CommandLine *cl)
{
    size_t i;

    if (cl == NULL) {
        return;
    }
    for (i = 0; i < cl->optCount; i++) {
        opt_free(&cl->opts[i]);
    }
    free(cl->opts);
    free(cl->program);
    free(cl->description);
    free(cl->version);
    free(cl->posName);
    free(cl->posDescription);
    free(cl->pos2Name);
    free(cl->pos2Description);
    list_free(&cl->positionals);
    events_clear(&cl->events);
    free(cl->events.items);
    free(cl);
}

const char *cli_error(const CommandLine *cl)
{
    return cl == NULL ? "" : cl->error;
}

const Opt *cli_find_opt(const CommandLine *cl, const char *name)
{
    size_t i;

    if (cl == NULL || name == NULL) {
        return NULL;
    }
    for (i = 0; i < cl->optCount; i++) {
        if (strcmp(cl->opts[i].name, name) == 0) {
            return &cl->opts[i];
        }
    }
    return NULL;
}

static Opt *find_long(const CommandLine *cl, const char *name, size_t len)
{
    size_t i;

    for (i = 0; i < cl->optCount; i++) {
        const char *l = cl->opts[i].longName;

        if (l != NULL && strlen(l) == len && strncmp(l, name, len) == 0) {
            return &cl->opts[i];
        }
    }
    return NULL;
}

static Opt *find_short(const CommandLine *cl, char c)
{
    size_t i;

    for (i = 0; i < cl->optCount; i++) {
        if (cl->opts[i].shortName != '\0' && cl->opts[i].shortName == c) {
            return &cl->opts[i];
        }
    }
    return NULL;
}

static CliStatus bad_option(CommandLine *cl, const char *why)
{
    set_error(cl, "%s", why);
    return CLI_ERR_REGISTER;
}

static CliStatus check_option(CommandLine *cl, const CliOption *o)
{
    const char *lng = o->longName != NULL && o->longName[0] != '\0'
            ? o->longName : NULL;
    int takes = o->valueType == CLI_STRING || o->valueType == CLI_NUMBER;

    if (o->name == NULL || o->name[0] == '\0'
            || (lng == NULL && o->shortName == '\0')) {
        return bad_option(cl, "command-line options need a value name and "
                "an option name");
    }
    if ((int)o->valueType < CLI_SWITCH || (int)o->valueType > CLI_NUMBER) {
        return bad_option(cl, "unknown command-line value type");
    }
    if (o->shortName == '-' || o->shortName == '=' || (lng != NULL
            && strchr(lng, '=') != NULL)) {
        return bad_option(cl, "invalid command-line option name");
    }
    if (!takes && o->list) {
        return bad_option(cl, "switch options cannot accept list values");
    }
    if (cli_find_opt(cl, o->name) != NULL
            || (lng != NULL && find_long(cl, lng, strlen(lng)) != NULL)
            || (o->shortName != '\0' && find_short(cl, o->shortName) != NULL)) {
        return bad_option(cl, "duplicate command-line option");
    }
    return CLI_OK;
}

CliStatus cli_add_option(CommandLine *cl, const CliOption *o)
{
    Opt n;
    CliStatus st;

    if (cl == NULL || o == NULL) {
        return CLI_ERR_REGISTER;
    }
    st = check_option(cl, o);
    if (st != CLI_OK) {
        return st;
    }
    memset(&n, 0, sizeof n);
    n.shortName = o->shortName;
    n.longName = o->longName != NULL && o->longName[0] != '\0'
            ? cli_strdup(o->longName) : NULL;
    n.name = cli_strdup(o->name);
    n.description = dup_opt(o->description);
    n.defaultValue = dup_opt(o->defaultValue);
    n.valueType = o->valueType;
    n.list = o->list;
    n.separator = o->listSeparator != '\0' ? o->listSeparator : ':';
    n.noSplit = o->noSplit;
    n.required = o->required;
    n.singleDash = o->singleDash;
    n.action = o->action;
    st = CLI_OK;
    if (n.name == NULL
            || (o->longName != NULL && o->longName[0] != '\0'
                && n.longName == NULL)
            || (o->description != NULL && n.description == NULL)
            || (o->defaultValue != NULL && n.defaultValue == NULL)) {
        st = CLI_ERR_MEMORY;
    }
    if (st == CLI_OK && n.defaultValue != NULL) {
        StrList items = {NULL, 0, 0};

        st = split_checked(cl, &n, n.defaultValue, &items);
        list_free(&items);
        if (st == CLI_ERR_PARSE) {
            st = CLI_ERR_REGISTER;
        }
    }
    if (st == CLI_OK && cl->optCount == cl->optCap) {
        size_t cap = cl->optCap == 0 ? 8 : cl->optCap * 2;
        Opt *opts = CLI_REALLOC(cl->opts, cap * sizeof *opts);

        if (opts == NULL) {
            st = CLI_ERR_MEMORY;
        } else {
            cl->opts = opts;
            cl->optCap = cap;
        }
    }
    if (st != CLI_OK) {
        opt_free(&n);
        return st;
    }
    cl->opts[cl->optCount++] = n;
    return CLI_OK;
}

CliStatus cli_add_positional(CommandLine *cl, const CliPositional *p)
{
    char *name;
    char *desc;

    if (cl == NULL || p == NULL || p->name == NULL || p->name[0] == '\0') {
        if (cl != NULL) {
            set_error(cl, "positional arguments need a value name");
        }
        return CLI_ERR_REGISTER;
    }
    if (cl->hasPositional2 || (cl->hasPositional && cl->posList)) {
        return bad_option(cl, cl->hasPositional2
                ? "at most two positional arguments are supported"
                : "nothing can follow a list positional");
    }
    name = cli_strdup(p->name);
    desc = dup_opt(p->description);
    if (name == NULL || (p->description != NULL && desc == NULL)) {
        free(name);
        free(desc);
        return CLI_ERR_MEMORY;
    }
    if (cl->hasPositional) {
        cl->hasPositional2 = 1;
        cl->pos2Name = name;
        cl->pos2Description = desc;
        cl->pos2Required = p->required;
        cl->pos2List = p->list;
        return CLI_OK;
    }
    cl->hasPositional = 1;
    cl->posName = name;
    cl->posDescription = desc;
    cl->posRequired = p->required;
    cl->posList = p->list;
    return CLI_OK;
}

/* ---- parsing ---- */

static CliStatus record_positional(CommandLine *cl, const char *value)
{
    char *copy;

    if (!cl->hasPositional) {
        set_error(cl, "unexpected positional argument: %s", value);
        return CLI_ERR_PARSE;
    }
    if (cl->hasPositional2) {
        if (!cl->pos2List && cl->positionals.count > 1) {
            set_error(cl, "only one %s is supported", cl->pos2Name);
            return CLI_ERR_PARSE;
        }
    } else if (!cl->posList && cl->positionals.count > 0) {
        set_error(cl, "only one %s is supported", cl->posName);
        return CLI_ERR_PARSE;
    }
    copy = cli_strdup(value);
    if (copy == NULL || list_push(&cl->positionals, copy) != 0) {
        free(copy);
        return CLI_ERR_MEMORY;
    }
    return CLI_OK;
}

typedef struct {
    const char *const *args;
    size_t count;
    size_t index;
    int stop;
} Cursor;

/* Apply one occurrence of opt. attached is NULL when no "=value" or
 * glued value was given. */
static CliStatus process(
        CommandLine *cl,
        Opt *opt,
        const char *attached,
        Cursor *cur)
{
    const char *arg;
    CliStatus st;

    if (opt->action != CLI_ACTION_NONE) {
        if (attached != NULL) {
            return opt_error(cl, opt, "does not accept an argument");
        }
        cl->action = opt->action;
        cur->stop = 1;
        return CLI_OK;
    }
    if (cli_is_flag(opt)) {
        if (attached != NULL) {
            return opt_error(cl, opt, "does not accept an argument");
        }
        opt->provided = 1;
        if (opt->valueType == CLI_COUNTER) {
            opt->count++;
        }
        return events_push(&cl->events, opt->name, "") == 0
                ? CLI_OK : CLI_ERR_MEMORY;
    }
    if (attached != NULL) {
        arg = attached;
    } else {
        if (cur->index + 1 >= cur->count) {
            return opt_error(cl, opt, "requires an argument");
        }
        arg = cur->args[++cur->index];
    }
    if (arg[0] == '\0') {
        return opt_error(cl, opt, "requires a non-empty argument");
    }
    st = record_value(cl, opt, arg, 1);
    if (st != CLI_OK) {
        return st;
    }
    return events_push(&cl->events, opt->name, arg) == 0
            ? CLI_OK : CLI_ERR_MEMORY;
}

static CliStatus parse_long(CommandLine *cl, const char *arg, Cursor *cur)
{
    const char *eq = strchr(arg, '=');
    size_t len = eq != NULL ? (size_t)(eq - arg) - 2 : strlen(arg) - 2;
    Opt *opt = find_long(cl, arg + 2, len);

    if (opt == NULL) {
        set_error(cl, "unknown option: --%.*s", (int)len, arg + 2);
        return CLI_ERR_PARSE;
    }
    return process(cl, opt, eq != NULL ? eq + 1 : NULL, cur);
}

static CliStatus parse_short(CommandLine *cl, const char *arg, Cursor *cur)
{
    const char *eq = strchr(arg, '=');
    size_t len = eq != NULL ? (size_t)(eq - arg) - 1 : strlen(arg) - 1;
    Opt *single = find_long(cl, arg + 1, len);
    size_t off;

    if (single != NULL && single->singleDash) {
        return process(cl, single, eq != NULL ? eq + 1 : NULL, cur);
    }
    for (off = 1; arg[off] != '\0'; off++) {
        Opt *opt = find_short(cl, arg[off]);
        const char *attached = NULL;
        CliStatus st;

        if (opt == NULL) {
            set_error(cl, "unknown option: -%c", arg[off]);
            return CLI_ERR_PARSE;
        }
        if (cli_is_flag(opt) && opt->action == CLI_ACTION_NONE) {
            int glued = arg[off + 1] == '=';

            st = process(cl, opt, glued ? arg + off + 2 : NULL, cur);
            if (st != CLI_OK || cur->stop || glued) {
                return st;
            }
            continue;
        }
        if (arg[off + 1] != '\0') {
            attached = arg + off + (arg[off + 1] == '=' ? 2 : 1);
        }
        return process(cl, opt, attached, cur);
    }
    return CLI_OK;
}

static void reset(CommandLine *cl)
{
    size_t i;

    cl->error[0] = '\0';
    cl->action = CLI_ACTION_NONE;
    list_clear(&cl->positionals);
    events_clear(&cl->events);
    for (i = 0; i < cl->optCount; i++) {
        cl->opts[i].provided = 0;
        cl->opts[i].count = 0;
        list_clear(&cl->opts[i].values);
    }
}

static CliStatus check_required(CommandLine *cl)
{
    size_t i;
    char buf[CLI_LABEL_SIZE];

    for (i = 0; i < cl->optCount; i++) {
        if (cl->opts[i].required && !cl->opts[i].provided) {
            label(&cl->opts[i], buf, sizeof buf);
            set_error(cl, "required option not found: %s", buf);
            return CLI_ERR_PARSE;
        }
    }
    if (cl->hasPositional && cl->posRequired && cl->positionals.count == 0) {
        set_error(cl, "required argument not found: %s", cl->posName);
        return CLI_ERR_PARSE;
    }
    if (cl->hasPositional2 && cl->pos2Required && cl->positionals.count < 2) {
        set_error(cl, "required argument not found: %s", cl->pos2Name);
        return CLI_ERR_PARSE;
    }
    return CLI_OK;
}

CliStatus cli_parse(CommandLine *cl, int argc, const char *const *argv)
{
    Cursor cur;
    CliStatus st = CLI_OK;
    int only = 0;
    size_t i;

    if (cl == NULL) {
        return CLI_ERR_REGISTER;
    }
    reset(cl);
    for (i = 0; i < cl->optCount; i++) {
        if (cl->opts[i].defaultValue != NULL) {
            st = record_value(cl, &cl->opts[i], cl->opts[i].defaultValue, 0);
            if (st != CLI_OK) {
                return st;
            }
        }
    }
    cur.args = argv != NULL ? argv + 1 : NULL;
    cur.count = argv != NULL && argc > 1 ? (size_t)argc - 1 : 0;
    cur.stop = 0;
    for (cur.index = 0; cur.index < cur.count; cur.index++) {
        const char *arg = cur.args[cur.index];

        if (arg == NULL) {
            set_error(cl, "null argument");
            return CLI_ERR_PARSE;
        }
        if (!only && strcmp(arg, "--") == 0) {
            only = 1;
        } else if (!only && arg[0] == '-' && arg[1] == '-') {
            st = parse_long(cl, arg, &cur);
        } else if (!only && arg[0] == '-' && arg[1] != '\0') {
            st = parse_short(cl, arg, &cur);
        } else {
            st = record_positional(cl, arg);
        }
        if (st != CLI_OK) {
            return st;
        }
        if (cur.stop) {
            return CLI_OK;
        }
    }
    return check_required(cl);
}
