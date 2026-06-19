#include "latex.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#define MAX_LINE 4096
#define MAX_EXPRS 64
#define MAX_EXPR  512

typedef enum {
    STATE_NORMAL,
    STATE_PARAGRAPH,
    STATE_UL,
    STATE_OL,
    STATE_BLOCKQUOTE,
    STATE_TABLE,
    STATE_CODE_BLOCK,
    STATE_DESMOS_BLOCK,
    STATE_MATH_BLOCK,
    STATE_VIDEO_BLOCK,
} State;

/* ── inline processor ───────────────────────────────────────────── */

static void process_inline_latex(const char *text, FILE *out);

static void latex_char(char c, FILE *out) {
    switch (c) {
        case '&':  fputs("\\&",                out); break;
        case '%':  fputs("\\%",                out); break;
        case '#':  fputs("\\#",                out); break;
        case '_':  fputs("\\_",                out); break;
        case '{':  fputs("\\{",                out); break;
        case '}':  fputs("\\}",                out); break;
        case '~':  fputs("\\textasciitilde{}", out); break;
        case '^':  fputs("\\textasciicircum{}",out); break;
        case '\\': fputs("\\textbackslash{}",  out); break;
        default:   fputc(c,                    out); break;
    }
}

static void latex_escape(const char *s, int len, FILE *out) {
    for (int i = 0; i < len; i++) latex_char(s[i], out);
}

static void process_inline_latex(const char *text, FILE *out) {
    int i = 0, len = (int)strlen(text);

    while (i < len) {

        /* image: ![alt](url) */
        if (text[i] == '!' && i+1 < len && text[i+1] == '[') {
            int j = i + 2;
            while (j < len && text[j] != ']') j++;
            if (j < len && j+1 < len && text[j+1] == '(') {
                int k = j + 2;
                while (k < len && text[k] != ')') k++;
                if (k < len) {
                    const char *url = text + j + 2;
                    int url_len = k - j - 2;
                    int remote = (url_len >= 7 && strncmp(url, "http://",  7) == 0)
                              || (url_len >= 8 && strncmp(url, "https://", 8) == 0);
                    fputs("\\includegraphics[width=\\linewidth]{", out);
                    /* path is relative to the .mde file = same dir as .tex; just normalize separators */
                    (void)remote;
                    for (int ci = 0; ci < url_len; ci++)
                        fputc(url[ci] == '\\' ? '/' : url[ci], out);
                    fputs("}", out);
                    i = k + 1;
                    continue;
                }
            }
        }

        /* [text]{color}  or  [text](url) */
        if (text[i] == '[') {
            int j = i + 1;
            while (j < len && text[j] != ']') j++;
            if (j < len && j+1 < len) {
                if (text[j+1] == '{') {
                    int k = j + 2;
                    while (k < len && text[k] != '}') k++;
                    if (k < len) {
                        char color[64] = {0};
                        int cl = k - j - 2; if (cl > 63) cl = 63;
                        strncpy(color, text + j + 2, cl);
                        char inner[MAX_LINE];
                        int il = j - i - 1;
                        strncpy(inner, text + i + 1, il); inner[il] = '\0';
                        if (color[0] == '#')
                            fprintf(out, "\\textcolor[HTML]{%s}{", color + 1);
                        else
                            fprintf(out, "\\textcolor{%s}{", color);
                        process_inline_latex(inner, out);
                        fputs("}", out);
                        i = k + 1;
                        continue;
                    }
                } else if (text[j+1] == '(') {
                    int k = j + 2;
                    while (k < len && text[k] != ')') k++;
                    if (k < len) {
                        char inner[MAX_LINE];
                        int il = j - i - 1;
                        strncpy(inner, text + i + 1, il); inner[il] = '\0';
                        fputs("\\href{", out);
                        fwrite(text + j + 2, 1, k - j - 2, out);
                        fputs("}{", out);
                        process_inline_latex(inner, out);
                        fputs("}", out);
                        i = k + 1;
                        continue;
                    }
                }
            }
        }

        /* $$...$$ inline display — check before single $ */
        if (text[i] == '$' && i+1 < len && text[i+1] == '$') {
            int j = i + 2;
            while (j+1 < len && !(text[j] == '$' && text[j+1] == '$')) j++;
            if (j+1 < len) {
                fputs("\\[", out);
                fwrite(text + i + 2, 1, j - i - 2, out);
                fputs("\\]", out);
                i = j + 2;
                continue;
            }
        }

        /* $math$ inline — pass through as-is, already valid LaTeX */
        if (text[i] == '$') {
            int j = i + 1;
            while (j < len && text[j] != '$') j++;
            if (j < len) {
                fputc('$', out);
                fwrite(text + i + 1, 1, j - i - 1, out);
                fputc('$', out);
                i = j + 1;
                continue;
            }
        }

        /* ~~strikethrough~~ */
        if (text[i] == '~' && i+1 < len && text[i+1] == '~') {
            int j = i + 2;
            while (j+1 < len && !(text[j] == '~' && text[j+1] == '~')) j++;
            if (j+1 < len) {
                fputs("\\sout{", out);
                char inner[MAX_LINE];
                int il = j - i - 2;
                strncpy(inner, text + i + 2, il); inner[il] = '\0';
                process_inline_latex(inner, out);
                fputs("}", out);
                i = j + 2;
                continue;
            }
        }

        /* **bold** */
        if (text[i] == '*' && i+1 < len && text[i+1] == '*') {
            int j = i + 2;
            while (j+1 < len && !(text[j] == '*' && text[j+1] == '*')) j++;
            if (j+1 < len) {
                fputs("\\textbf{", out);
                char inner[MAX_LINE];
                int il = j - i - 2;
                strncpy(inner, text + i + 2, il); inner[il] = '\0';
                process_inline_latex(inner, out);
                fputs("}", out);
                i = j + 2;
                continue;
            }
        }

        /* *italic* */
        if (text[i] == '*') {
            int j = i + 1;
            while (j < len && text[j] != '*') j++;
            if (j < len) {
                fputs("\\textit{", out);
                char inner[MAX_LINE];
                int il = j - i - 1;
                strncpy(inner, text + i + 1, il); inner[il] = '\0';
                process_inline_latex(inner, out);
                fputs("}", out);
                i = j + 1;
                continue;
            }
        }

        /* `inline code` */
        if (text[i] == '`') {
            int j = i + 1;
            while (j < len && text[j] != '`') j++;
            if (j < len) {
                fputs("\\texttt{", out);
                latex_escape(text + i + 1, j - i - 1, out);
                fputs("}", out);
                i = j + 1;
                continue;
            }
        }

        latex_char(text[i], out);
        i++;
    }
}

/* ── block helpers ──────────────────────────────────────────────── */

static void close_block(State *s, FILE *out) {
    switch (*s) {
        case STATE_PARAGRAPH:  fputc('\n', out); break;
        case STATE_UL:         fputs("\\end{itemize}\n", out); break;
        case STATE_OL:         fputs("\\end{enumerate}\n", out); break;
        case STATE_BLOCKQUOTE: fputs("\\end{quote}\n", out); break;
        case STATE_TABLE:
            fputs("\\hline\n\\end{tabular}\n\\end{center}\n", out); break;
        default: break;
    }
    *s = STATE_NORMAL;
}

static int is_hr(const char *line) {
    char c = line[0];
    if (c != '-' && c != '*' && c != '_') return 0;
    int n = 0;
    for (int i = 0; line[i]; i++) {
        if (line[i] == c) n++;
        else if (line[i] != ' ') return 0;
    }
    return n >= 3;
}

static int heading_level(const char *line) {
    int n = 0;
    while (line[n] == '#') n++;
    if (n == 0 || n > 6 || line[n] != ' ') return 0;
    return n;
}

static int is_ul_item(const char *line) {
    return (line[0] == '-' || line[0] == '*') && line[1] == ' ';
}

static int is_ol_item(const char *line) {
    int i = 0;
    while (isdigit((unsigned char)line[i])) i++;
    return i > 0 && line[i] == '.' && line[i+1] == ' ';
}

static int is_table_sep(const char *line) {
    if (!strchr(line, '-')) return 0;
    for (int i = 0; line[i]; i++) {
        char c = line[i];
        if (c != '|' && c != '-' && c != ':' && c != ' ') return 0;
    }
    return 1;
}

static int count_cols(const char *line) {
    int n = 0;
    const char *p = (*line == '|') ? line + 1 : line;
    while (*p) {
        while (*p && *p != '|') p++;
        if (*p == '|') { n++; p++; }
    }
    return n;
}

static void table_row(const char *line, int bold, FILE *out) {
    const char *p = (*line == '|') ? line + 1 : line;
    int first = 1;
    while (*p) {
        if (!first) fputs(" & ", out);
        first = 0;
        const char *s = p;
        while (*p && *p != '|') p++;
        const char *e = p;
        while (s < e && *s == ' ')    s++;
        while (e > s && *(e-1) == ' ') e--;
        char cell[MAX_LINE];
        int cl = (int)(e - s); if (cl < 0) cl = 0;
        strncpy(cell, s, cl); cell[cl] = '\0';
        if (bold) fputs("\\textbf{", out);
        process_inline_latex(cell, out);
        if (bold) fputs("}", out);
        if (*p == '|') p++;
    }
    fputs(" \\\\\n", out);
}

/* ── LaTeX template ─────────────────────────────────────────────── */

static void write_header(FILE *out, const char *title) {
    fprintf(out,
        "\\documentclass[12pt]{article}\n"
        "\\usepackage[utf8]{inputenc}\n"
        "\\usepackage[T1]{fontenc}\n"
        "\\usepackage{amsmath}\n"
        "\\usepackage{amssymb}\n"
        "\\usepackage[dvipsnames]{xcolor}\n"
        "\\usepackage{hyperref}\n"
        "\\usepackage{listings}\n"
        "\\usepackage[normalem]{ulem}\n"
        "\\usepackage{graphicx}\n"
        "\\usepackage{geometry}\n"
        "\\geometry{a4paper, margin=2.5cm}\n"
        "\\hypersetup{colorlinks=true,linkcolor=blue,urlcolor=blue}\n"
        "\\lstset{basicstyle=\\ttfamily\\small,breaklines=true,frame=single,"
        "backgroundcolor=\\color{gray!10}}\n"
        "\\title{%s}\n"
        "\\date{}\n"
        "\\begin{document}\n"
        "\\maketitle\n",
        title
    );
}

static void write_footer(FILE *out) {
    fputs("\\end{document}\n", out);
}

/* ── main parser ────────────────────────────────────────────────── */

void parse_mde_latex(FILE *input, FILE *output, const char *title, const char *base_dir) {
    (void)base_dir;
    write_header(output, title);

    char line[MAX_LINE];
    State state        = STATE_NORMAL;
    int   in_collapsible = 0;

    char math_buf[MAX_LINE * 32];
    int  math_len = 0;

    char video_url[MAX_LINE];
    video_url[0] = '\0';

    while (fgets(line, sizeof(line), input)) {
        int len = (int)strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r'))
            line[--len] = '\0';

        /* ── code block ── */
        if (state == STATE_CODE_BLOCK) {
            if (strcmp(line, "```") == 0) {
                fputs("\\end{lstlisting}\n", output);
                state = STATE_NORMAL;
            } else {
                fputs(line, output);
                fputc('\n', output);
            }
            continue;
        }

        /* ── desmos block — skip, leave a note ── */
        if (state == STATE_DESMOS_BLOCK) {
            if (strcmp(line, "```") == 0) {
                fputs("\\begin{center}\n"
                      "\\textit{[Grafico Desmos interattivo — disponibile solo nella versione HTML]}\n"
                      "\\end{center}\n", output);
                state = STATE_NORMAL;
            }
            continue;
        }

        /* ── video block — emit link note ── */
        if (state == STATE_VIDEO_BLOCK) {
            if (strcmp(line, "```") == 0) {
                fputs("\\begin{center}\n\\textit{[Video: ", output);
                if (video_url[0]) fputs(video_url, output);
                fputs(" — disponibile solo nella versione HTML]}\n\\end{center}\n", output);
                video_url[0] = '\0';
                state = STATE_NORMAL;
            } else if (len > 0 && !video_url[0]) {
                strncpy(video_url, line, MAX_LINE - 1);
                video_url[MAX_LINE - 1] = '\0';
            }
            continue;
        }

        /* ── math block ── */
        if (state == STATE_MATH_BLOCK) {
            if (strcmp(line, "$$") == 0) {
                fputs("\\[\n", output);
                fwrite(math_buf, 1, math_len, output);
                fputs("\\]\n", output);
                math_buf[0] = '\0'; math_len = 0;
                state = STATE_NORMAL;
            } else {
                if (math_len + len + 1 < (int)sizeof(math_buf) - 1) {
                    memcpy(math_buf + math_len, line, len);
                    math_len += len;
                    math_buf[math_len++] = '\n';
                    math_buf[math_len]   = '\0';
                }
            }
            continue;
        }

        /* ── empty line ── */
        if (len == 0) {
            close_block(&state, output);
            continue;
        }

        /* ── collapsible close ── */
        if (in_collapsible && strcmp(line, "+++") == 0) {
            close_block(&state, output);
            fputs("\\end{quote}\n}\n\\medskip\n", output);
            in_collapsible = 0;
            continue;
        }

        /* ── collapsible open ── */
        if (!in_collapsible && strncmp(line, "+++ ", 4) == 0) {
            close_block(&state, output);
            fputs("\\medskip\n\\noindent\\textbf{", output);
            process_inline_latex(line + 4, output);
            fputs("}\n{\\small\n\\begin{quote}\n", output);
            in_collapsible = 1;
            continue;
        }

        /* ── fenced code / desmos open ── */
        if (strncmp(line, "```", 3) == 0) {
            close_block(&state, output);
            const char *lang = line + 3;
            if (strcmp(lang, "desmos") == 0) {
                state = STATE_DESMOS_BLOCK;
            } else if (strcmp(lang, "video") == 0) {
                video_url[0] = '\0';
                state = STATE_VIDEO_BLOCK;
            } else {
                if (*lang) fprintf(output, "\\begin{lstlisting}[language=%s]\n", lang);
                else       fputs("\\begin{lstlisting}\n", output);
                state = STATE_CODE_BLOCK;
            }
            continue;
        }

        /* ── math block open ── */
        if (strcmp(line, "$$") == 0) {
            close_block(&state, output);
            math_buf[0] = '\0'; math_len = 0;
            state = STATE_MATH_BLOCK;
            continue;
        }

        /* ── horizontal rule ── */
        if (is_hr(line)) {
            close_block(&state, output);
            fputs("\\noindent\\rule{\\linewidth}{0.4pt}\n", output);
            continue;
        }

        /* ── heading ── */
        int hlvl = heading_level(line);
        if (hlvl > 0) {
            close_block(&state, output);
            const char *cmds[] = {
                "\\section{", "\\subsection{", "\\subsubsection{",
                "\\paragraph{", "\\subparagraph{", "\\subparagraph{"
            };
            fputs(cmds[hlvl - 1], output);
            process_inline_latex(line + hlvl + 1, output);
            fputs("}\n", output);
            continue;
        }

        /* ── blockquote ── */
        if (strncmp(line, "> ", 2) == 0) {
            if (state != STATE_BLOCKQUOTE) {
                close_block(&state, output);
                fputs("\\begin{quote}\n", output);
                state = STATE_BLOCKQUOTE;
            }
            process_inline_latex(line + 2, output);
            fputc('\n', output);
            continue;
        } else if (state == STATE_BLOCKQUOTE) {
            close_block(&state, output);
        }

        /* ── unordered list ── */
        if (is_ul_item(line)) {
            if (state != STATE_UL) {
                close_block(&state, output);
                fputs("\\begin{itemize}\n", output);
                state = STATE_UL;
            }
            fputs("  \\item ", output);
            process_inline_latex(line + 2, output);
            fputc('\n', output);
            continue;
        }

        /* ── ordered list ── */
        if (is_ol_item(line)) {
            if (state != STATE_OL) {
                close_block(&state, output);
                fputs("\\begin{enumerate}\n", output);
                state = STATE_OL;
            }
            int j = 0;
            while (isdigit((unsigned char)line[j])) j++;
            fputs("  \\item ", output);
            process_inline_latex(line + j + 2, output);
            fputc('\n', output);
            continue;
        }

        /* ── table ── */
        if (line[0] == '|') {
            if (state != STATE_TABLE) {
                close_block(&state, output);
                int cols = count_cols(line);
                fputs("\\begin{center}\n\\begin{tabular}{", output);
                fputs("|", output);
                for (int c = 0; c < cols; c++) fputs("l|", output);
                fputs("}\n\\hline\n", output);
                table_row(line, 1, output);
                fputs("\\hline\n", output);
                state = STATE_TABLE;
            } else if (is_table_sep(line)) {
                /* skip */
            } else {
                table_row(line, 0, output);
            }
            continue;
        } else if (state == STATE_TABLE) {
            close_block(&state, output);
        }

        /* ── paragraph ── */
        if (state != STATE_PARAGRAPH) {
            close_block(&state, output);
            state = STATE_PARAGRAPH;
        } else {
            fputc('\n', output);
        }
        process_inline_latex(line, output);
    }

    close_block(&state, output);
    if (in_collapsible) fputs("\\end{quote}\n}\n\\medskip\n", output);

    write_footer(output);
}
