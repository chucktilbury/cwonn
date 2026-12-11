/*
 * cli_text.c
 *
 * Author: Copilot App for cwoagc
 * Date:   2026-11-24
 * Related: cli.h, cli_internal.h, cli.c
 *
 * Queries on a parsed command line and the generated help and version
 * text of the command-line parser.
 *
 * Change list:
 *   Copilot App, 2026-11-24: first version, ported from smallcpp.
 */
#include "cli_internal.h"

#include <stdio.h>
#include <string.h>

static const char *const noStrings[1] = {NULL};

int cli_was_provided(const CommandLine *cl, const char *name)
{
    const Opt *opt = cli_find_opt(cl, name);

    return opt != NULL && opt->provided;
}

int cli_switch_value(const CommandLine *cl, const char *name)
{
    return cli_was_provided(cl, name);
}

size_t cli_count(const CommandLine *cl, const char *name)
{
    const Opt *opt = cli_find_opt(cl, name);

    return opt == NULL ? 0 : opt->count;
}

const char *cli_value(const CommandLine *cl, const char *name)
{
    const Opt *opt = cli_find_opt(cl, name);

    if (opt == NULL || opt->values.count == 0) {
        return NULL;
    }
    return opt->values.items[opt->values.count - 1];
}

const char *const *cli_values(
        const CommandLine *cl,
        const char *name,
        size_t *count)
{
    const Opt *opt = cli_find_opt(cl, name);

    if (opt == NULL || opt->values.count == 0) {
        if (count != NULL) {
            *count = 0;
        }
        return noStrings;
    }
    if (count != NULL) {
        *count = opt->values.count;
    }
    return (const char *const *)opt->values.items;
}

int cli_contains(const CommandLine *cl, const char *name, const char *item)
{
    const Opt *opt = cli_find_opt(cl, name);
    size_t i;

    if (opt == NULL || item == NULL) {
        return 0;
    }
    for (i = 0; i < opt->values.count; i++) {
        if (strcmp(opt->values.items[i], item) == 0) {
            return 1;
        }
    }
    return 0;
}

const char *const *cli_positional_values(
        const CommandLine *cl,
        size_t *count)
{
    if (cl == NULL || cl->positionals.count == 0) {
        if (count != NULL) {
            *count = 0;
        }
        return noStrings;
    }
    if (count != NULL) {
        *count = cl->positionals.count;
    }
    return (const char *const *)cl->positionals.items;
}

const CliEvent *cli_events(const CommandLine *cl, size_t *count)
{
    static const CliEvent none[1] = {{NULL, NULL}};

    if (cl == NULL || cl->events.count == 0) {
        if (count != NULL) {
            *count = 0;
        }
        return none;
    }
    if (count != NULL) {
        *count = cl->events.count;
    }
    return cl->events.items;
}

CliAction cli_action(const CommandLine *cl)
{
    return cl == NULL ? CLI_ACTION_NONE : cl->action;
}

/* ---- text ---- */

/* A growing string that remembers a failed allocation. */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
    int failed;
} Text;

static void text_add_n(Text *t, const char *s, size_t n)
{
    if (t->failed) {
        return;
    }
    if (t->len + n + 1 > t->cap) {
        size_t cap = t->cap == 0 ? 256 : t->cap;
        char *data;

        while (cap < t->len + n + 1) {
            cap *= 2;
        }
        data = CLI_REALLOC(t->data, cap);
        if (data == NULL) {
            t->failed = 1;
            return;
        }
        t->data = data;
        t->cap = cap;
    }
    memcpy(t->data + t->len, s, n);
    t->len += n;
    t->data[t->len] = '\0';
}

static void text_add(Text *t, const char *s)
{
    text_add_n(t, s, strlen(s));
}

static void text_char(Text *t, char c)
{
    text_add_n(t, &c, 1);
}

static char *text_finish(Text *t)
{
    if (t->failed) {
        free(t->data);
        return NULL;
    }
    if (t->data == NULL) {
        t->data = cli_strdup("");
    }
    return t->data;
}

static void help_option(Text *t, const Opt *o)
{
    text_add(t, "  ");
    if (o->singleDash) {
        if (o->shortName != '\0') {
            text_char(t, '-');
            text_char(t, o->shortName);
            text_add(t, ", ");
        }
        text_char(t, '-');
        text_add(t, o->longName != NULL ? o->longName : "");
    } else {
        if (o->shortName != '\0') {
            text_char(t, '-');
            text_char(t, o->shortName);
        } else {
            text_add(t, "  ");
        }
        if (o->longName != NULL) {
            text_add(t, o->shortName != '\0' ? ", " : "  ");
            text_add(t, "--");
            text_add(t, o->longName);
        }
    }
    if (!cli_is_flag(o) && o->action == CLI_ACTION_NONE) {
        text_add(t, o->list ? " <value>..." : " <value>");
    }
    text_char(t, '\t');
    text_add(t, o->description != NULL ? o->description : "");
    if (o->valueType == CLI_COUNTER) {
        text_add(t, " (repeatable)");
    }
    if (o->defaultValue != NULL) {
        text_add(t, " (default: ");
        text_add(t, o->defaultValue);
        text_char(t, ')');
    }
    if (o->required) {
        text_add(t, " (required)");
    }
    text_char(t, '\n');
}

char *cli_help_text(const CommandLine *cl)
{
    Text t = {NULL, 0, 0, 0};
    size_t i;

    if (cl == NULL) {
        return NULL;
    }
    text_add(&t, "Usage: ");
    text_add(&t, cl->program);
    text_add(&t, " [options]");
    if (cl->hasPositional) {
        text_add(&t, cl->posRequired ? " <" : " [");
        text_add(&t, cl->posName);
        if (cl->posList) {
            text_add(&t, "...");
        }
        text_char(&t, cl->posRequired ? '>' : ']');
    }
    if (cl->hasPositional2) {
        text_add(&t, cl->pos2Required ? " <" : " [");
        text_add(&t, cl->pos2Name);
        if (cl->pos2List) {
            text_add(&t, "...");
        }
        text_char(&t, cl->pos2Required ? '>' : ']');
    }
    text_add(&t, "\n\n");
    text_add(&t, cl->description);
    text_add(&t, "\n\nOptions:\n");
    for (i = 0; i < cl->optCount; i++) {
        help_option(&t, &cl->opts[i]);
    }
    if (cl->hasPositional) {
        text_add(&t, "  ");
        text_add(&t, cl->posName);
        text_char(&t, '\t');
        text_add(&t, cl->posDescription != NULL ? cl->posDescription : "");
        if (cl->posRequired) {
            text_add(&t, " (required)");
        }
        text_char(&t, '\n');
    }
    if (cl->hasPositional2) {
        text_add(&t, "  ");
        text_add(&t, cl->pos2Name);
        text_char(&t, '\t');
        text_add(&t, cl->pos2Description != NULL ? cl->pos2Description : "");
        if (cl->pos2Required) {
            text_add(&t, " (required)");
        }
        text_char(&t, '\n');
    }
    return text_finish(&t);
}

char *cli_version_text(const CommandLine *cl)
{
    Text t = {NULL, 0, 0, 0};

    if (cl == NULL) {
        return NULL;
    }
    text_add(&t, cl->program);
    text_add(&t, ": v");
    text_add(&t, cl->version);
    text_char(&t, '\n');
    return text_finish(&t);
}
