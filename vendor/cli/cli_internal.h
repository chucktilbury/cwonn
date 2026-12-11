/*
 * cli_internal.h
 *
 * Author: Copilot App for cwoagc
 * Date:   2026-11-24
 * Related: cli.h, cli.c, cli_text.c
 *
 * Private data of the command-line parser, shared by its source files.
 * Not part of the public interface.
 *
 * Every allocation goes through CLI_MALLOC and CLI_REALLOC. The tests
 * define them to fail on demand and so prove that running out of memory
 * is reported and leaks nothing.
 *
 * Change list:
 *   Copilot App, 2026-11-24: first version.
 */
#ifndef CLI_INTERNAL_H
#define CLI_INTERNAL_H

#include "cli.h"

#include <stdlib.h>

#ifdef CLI_MALLOC
void *CLI_MALLOC(size_t size);
void *CLI_REALLOC(void *ptr, size_t size);
#else
#define CLI_MALLOC malloc
#define CLI_REALLOC realloc
#endif

enum {
    CLI_ERROR_SIZE = 256
};

/* A growing list of owned strings. */
typedef struct {
    char **items;
    size_t count;
    size_t cap;
} StrList;

typedef struct {
    char shortName;
    char *longName;
    char *name;
    char *description;
    CliValueType valueType;
    int list;
    char separator;
    int noSplit;
    int required;
    int singleDash;
    char *defaultValue;
    CliAction action;
    StrList values;
    int provided;
    size_t count;
} Opt;

typedef struct {
    CliEvent *items;
    size_t count;
    size_t cap;
} EventList;

struct CommandLine {
    char *program;
    char *description;
    char *version;
    Opt *opts;
    size_t optCount;
    size_t optCap;
    int hasPositional;
    char *posName;
    char *posDescription;
    int posRequired;
    int posList;
    int hasPositional2;
    char *pos2Name;
    char *pos2Description;
    int pos2Required;
    int pos2List;
    StrList positionals;
    EventList events;
    CliAction action;
    char error[CLI_ERROR_SIZE];
};

char *cli_strdup(const char *s);
int cli_is_flag(const Opt *opt);
const Opt *cli_find_opt(const CommandLine *cl, const char *name);

#endif
