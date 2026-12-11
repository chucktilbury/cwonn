/*
 * cli_bind.h
 *
 * Related: cli.h (the parser), cli.cwh (the Cwo wrapper), README.md.
 *
 * Helpers that let a Cwo program use the parser. Cwo cannot build a
 * char** argument vector or index a const char** result, so these take
 * and return one string at a time. cwobind turns this header (with cli.h)
 * into cli_bind.cwh (see README.md to regenerate it).
 */
#ifndef CLI_BIND_H
#define CLI_BIND_H

#include "cli.h"

typedef struct CliArgs CliArgs;

/* An argument vector built one string at a time. NULL when out of memory. */
CliArgs *cliargs_new(void);
void cliargs_free(CliArgs *args);
/* Copies arg. Returns 0, or 1 when memory runs out. */
int cliargs_add(CliArgs *args, const char *arg);
/* cli_parse() over everything added; the first string is the program. */
int cli_parse_args(CommandLine *cl, const CliArgs *args);

/*
 * Generated text as an opaque handle, since Cwo cannot hold a char*. NULL
 * when memory runs out. Read it with clitext_c(), release it with
 * clitext_free().
 */
typedef struct CliText CliText;
CliText *cli_help_handle(const CommandLine *cl);
CliText *cli_version_handle(const CommandLine *cl);
const char *clitext_c(const CliText *text);
void clitext_free(CliText *text);

/*
 * cli_add_option() and cli_add_positional() from plain arguments. An empty
 * longName or description means none; shortName 0 means none; defaultValue
 * is used only when hasDefault is not 0. flags: 1 list, 2 required,
 * 4 noSplit, 8 singleDash.
 */
int cli_add_option_c(CommandLine *cl, const char *name, int shortName,
        const char *longName, const char *description, int valueType,
        int flags, int hasDefault, const char *defaultValue, int action);
int cli_add_positional_c(CommandLine *cl, const char *name,
        const char *description, int required, int list);

/* Indexed access to the results. Out of range gives NULL. */
size_t cli_value_count(const CommandLine *cl, const char *name);
const char *cli_value_at(const CommandLine *cl, const char *name, size_t i);
size_t cli_positional_count(const CommandLine *cl);
const char *cli_positional_at(const CommandLine *cl, size_t i);
size_t cli_event_count(const CommandLine *cl);
const char *cli_event_name_at(const CommandLine *cl, size_t i);
const char *cli_event_value_at(const CommandLine *cl, size_t i);

#endif
