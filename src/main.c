#include <stdio.h>
#include <string.h>
#include "parser.h"
#include "latex.h"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: mde [--light|--dark] <file.mde>\n");
        return 1;
    }

    Theme theme  = THEME_DARK;
    int   latex  = 0;
    const char *filepath = NULL;

    for (int i = 1; i < argc; i++) {
        if      (strcmp(argv[i], "--light") == 0) theme = THEME_LIGHT;
        else if (strcmp(argv[i], "--dark")  == 0) theme = THEME_DARK;
        else if (strcmp(argv[i], "--latex") == 0) latex = 1;
        else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            puts(
                "Usage: mde [options] <file.mde>\n"
                "\n"
                "Options:\n"
                "  -h, --help     Show this help message\n"
                "  --dark         Dark theme HTML output (default)\n"
                "  --light        Light theme HTML output\n"
                "  --latex        Output LaTeX (.tex) instead of HTML\n"
                "\n"
                "Syntax extensions over standard Markdown:\n"
                "  $...$          Inline math (LaTeX)\n"
                "  $$...$$        Block math (LaTeX)\n"
                "  [text]{color}  Colored text (CSS color or hex)\n"
                "  ![alt](path)   Image — local paths embedded as base64, fully standalone HTML\n"
                "  | col | col |  GFM tables\n"
                "  +++ Title      Collapsible block (close with +++)\n"
                "  ```desmos      Interactive Desmos graph\n"
                "  ```video       Video embed (YouTube, Vimeo, or HTML5 fallback)\n"
                "\n"
                "HTML output:\n"
                "  Pages are navigated one at a time with arrow keys or prev/next buttons.\n"
                "  Content is packed greedily; breaks happen at block boundaries, preferring\n"
                "  headings. Headings with insufficient room jump to the next page.\n"
                "  Output is a single self-contained .html file (no external assets).\n"
            );
            return 0;
        }
        else filepath = argv[i];
    }

    if (!filepath) {
        fprintf(stderr, "Usage: mde [--light|--dark] [--latex] <file.mde>\n");
        return 1;
    }

    FILE *input = fopen(filepath, "r");
    if (!input) {
        fprintf(stderr, "Error: cannot open '%s'\n", filepath);
        return 1;
    }

    char outname[1024];
    strncpy(outname, filepath, sizeof(outname) - 1);
    outname[sizeof(outname) - 1] = '\0';
    char *dot = strrchr(outname, '.');
    const char *ext = latex ? ".tex" : ".html";
    if (dot) strcpy(dot, ext);
    else strcat(outname, ext);

    FILE *output = fopen(outname, "w");
    if (!output) {
        fprintf(stderr, "Error: cannot create '%s'\n", outname);
        fclose(input);
        return 1;
    }

    /* extract directory of the input file for relative image paths */
    char base_dir[1024];
    base_dir[0] = '\0';
    {
        const char *s = strrchr(filepath, '/');
        const char *t = strrchr(filepath, '\\');
        const char *sep = (s > t) ? s : t;
        if (sep) {
            int dlen = (int)(sep - filepath);
            if (dlen < (int)sizeof(base_dir)) {
                strncpy(base_dir, filepath, dlen);
                base_dir[dlen] = '\0';
            }
        }
    }

    const char *base = strrchr(filepath, '/');
    if (!base) base = strrchr(filepath, '\\');
    base = base ? base + 1 : argv[1];
    char title[256];
    strncpy(title, base, sizeof(title) - 1);
    title[sizeof(title) - 1] = '\0';
    char *tdot = strrchr(title, '.');
    if (tdot) *tdot = '\0';

    if (latex)
        parse_mde_latex(input, output, title, base_dir);
    else
        parse_mde(input, output, title, theme, base_dir);

    fclose(input);
    fclose(output);
    printf("Output: %s\n", outname);
    return 0;
}
