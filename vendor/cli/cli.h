/*
 * cli.h
 *
 * Author: Copilot App for cwoagc
 * Date:   2026-11-24
 * Related: cli.c (implementation), README.md (API reference and example),
 *          tests/cli (tests).
 *
 * Registration-based command-line parser shared by every cwoagc
 * executable. A program creates a CommandLine, registers its options and
 * at most one positional argument, calls cli_parse() and then asks
 * questions. Help and version text are generated from the registration.
 * Ported to C from the smallcpp parser (src/cli/CommandLine.cpp), which
 * was adapted from the cwhip parser.
 *
 * Errors are return codes. No function exits, prints or throws. Running
 * out of memory is CLI_ERR_MEMORY, never a crash.
 *
 * Change list:
 *   Copilot App, 2026-11-24: first version, ported from smallcpp.
 */
#ifndef CLI_H
#define CLI_H

#include <stddef.h>

typedef enum {
    CLI_SWITCH,
    CLI_COUNTER,
    CLI_STRING,
    CLI_NUMBER
} CliValueType;

typedef enum {
    CLI_ACTION_NONE,
    CLI_ACTION_HELP,
    CLI_ACTION_VERSION
} CliAction;

/*
 * Result of a call that can fail. CLI_ERR_REGISTER is a mistake in the
 * program (a bad or duplicate registration). CLI_ERR_PARSE is a mistake
 * in the arguments. Both set a message that cli_error() returns.
 */
typedef enum {
    CLI_OK = 0,
    CLI_ERR_MEMORY,
    CLI_ERR_REGISTER,
    CLI_ERR_PARSE
} CliStatus;

/*
 * One option. Zero-initialise the struct and set what you need. Strings
 * are copied by cli_add_option(), so they need not outlive the call.
 *   shortName     one character after '-', or 0 for none
 *   longName      the name after "--", or NULL for none. At least one of
 *                 shortName and longName is required.
 *   name          the key for queries and events. Required, unique.
 *   description   help text, may be NULL
 *   valueType     CLI_SWITCH (default), CLI_COUNTER, CLI_STRING or
 *                 CLI_NUMBER (a signed 64-bit integer)
 *   list          the option may repeat and each value is split at
 *                 listSeparator. Only for CLI_STRING and CLI_NUMBER.
 *   listSeparator the split character, ':' when 0
 *   noSplit       with list, accumulate repeats and never split
 *   required      parsing fails if the option is not given
 *   singleDash    the long name is also written with one dash (-name)
 *   defaultValue  the value before parsing, or NULL. It does not count as
 *                 provided.
 *   action        CLI_ACTION_HELP or CLI_ACTION_VERSION stops parsing at
 *                 the option; the program then prints the text.
 */
typedef struct {
    char shortName;
    const char *longName;
    const char *name;
    const char *description;
    CliValueType valueType;
    int list;
    char listSeparator;
    int noSplit;
    int required;
    int singleDash;
    const char *defaultValue;
    CliAction action;
} CliOption;

/*
 * A positional argument. Up to two may be registered; only the second may
 * be a list (a required name followed by zero or more extra values). All
 * values are returned in order by cli_positional_values().
 */
typedef struct {
    const char *name;
    const char *description;
    int required;
    int list;
} CliPositional;

/*
 * One option occurrence, in command-line order. value is "" for a switch
 * or counter. name and value belong to the CommandLine.
 */
typedef struct {
    const char *name;
    const char *value;
} CliEvent;

typedef struct CommandLine CommandLine;

/*
 * Create a parser. The strings are copied. Returns NULL when memory runs
 * out or a string is NULL. Release it with cli_free().
 */
CommandLine *cli_new(
        const char *programName,
        const char *description,
        const char *version);

/* Free a parser and everything it returned. NULL is allowed. */
void cli_free(CommandLine *cl);

/* Register an option or the positional. See CliStatus. */
CliStatus cli_add_option(CommandLine *cl, const CliOption *option);
CliStatus cli_add_positional(CommandLine *cl, const CliPositional *pos);

/*
 * Parse a main()-style argument vector. argv[0] is the program name and is
 * skipped. argc <= 0 or a NULL argv means no arguments. A parse resets
 * the results of the one before. An option with an action stops parsing at
 * once with CLI_OK and cli_action() set; required options are then not
 * checked. On a failure the results are unspecified and cli_error()
 * has the message.
 */
CliStatus cli_parse(CommandLine *cl, int argc, const char *const *argv);

/* The message of the last failed call, or "". Valid until the next call. */
const char *cli_error(const CommandLine *cl);

/*
 * Queries. An unknown name gives 0, NULL or an empty list. Strings
 * returned stay valid until the next cli_parse() or cli_free().
 *   cli_was_provided  the option was on the command line (not a default)
 *   cli_switch_value  same as cli_was_provided
 *   cli_count         occurrences of a counter
 *   cli_value         the last value (default included), or NULL
 *   cli_values        all values, in order. *count is set when not NULL.
 *   cli_contains      one of the values equals item
 *   cli_number        the last value of a number option, 1 if there is one
 */
int cli_was_provided(const CommandLine *cl, const char *name);
int cli_switch_value(const CommandLine *cl, const char *name);
size_t cli_count(const CommandLine *cl, const char *name);
const char *cli_value(const CommandLine *cl, const char *name);
const char *const *cli_values(
        const CommandLine *cl,
        const char *name,
        size_t *count);
int cli_contains(const CommandLine *cl, const char *name, const char *item);
int cli_number(const CommandLine *cl, const char *name, long long *out);

/* The positional values, in order. *count is set when not NULL. */
const char *const *cli_positional_values(
        const CommandLine *cl,
        size_t *count);

/* Option occurrences in order, actions excluded. */
const CliEvent *cli_events(const CommandLine *cl, size_t *count);

CliAction cli_action(const CommandLine *cl);

/*
 * Generated text, in malloc'd memory that the caller frees. NULL when
 * memory runs out.
 */
char *cli_help_text(const CommandLine *cl);
char *cli_version_text(const CommandLine *cl);

#endif
