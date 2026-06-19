#ifndef PARSER_H
#define PARSER_H

#include <stdio.h>

typedef enum { THEME_DARK, THEME_LIGHT } Theme;

void parse_mde(FILE *input, FILE *output, const char *title, Theme theme, const char *base_dir);

#endif
