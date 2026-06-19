#include "parser.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#define MAX_LINE   4096
#define MAX_EXPRS  64
#define MAX_EXPR   512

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

/* ── helpers ────────────────────────────────────────────────────── */

static void html_escape(const char *s, int len, FILE *out) {
    for (int i = 0; i < len; i++) {
        if      (s[i] == '<') fputs("&lt;",  out);
        else if (s[i] == '>') fputs("&gt;",  out);
        else if (s[i] == '&') fputs("&amp;", out);
        else if (s[i] == '"') fputs("&quot;",out);
        else                  fputc(s[i],     out);
    }
}

static char g_base_dir[MAX_LINE];

/* ── image helpers ──────────────────────────────────────────────── */

static int is_remote_url(const char *url) {
    return strncmp(url, "http://", 7) == 0 || strncmp(url, "https://", 8) == 0;
}

static const char *mime_from_ext(const char *path) {
    const char *dot = strrchr(path, '.');
    if (!dot) return "image/png";
    dot++;
    if (strcmp(dot,"png")==0  || strcmp(dot,"PNG")==0)  return "image/png";
    if (strcmp(dot,"jpg")==0  || strcmp(dot,"JPG")==0
     || strcmp(dot,"jpeg")==0 || strcmp(dot,"JPEG")==0) return "image/jpeg";
    if (strcmp(dot,"gif")==0  || strcmp(dot,"GIF")==0)  return "image/gif";
    if (strcmp(dot,"webp")==0 || strcmp(dot,"WEBP")==0) return "image/webp";
    if (strcmp(dot,"svg")==0  || strcmp(dot,"SVG")==0)  return "image/svg+xml";
    return "image/png";
}

static const char b64chars[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void base64_file(FILE *f, FILE *out) {
    unsigned char buf[3];
    int n;
    while ((n = (int)fread(buf, 1, 3, f)) > 0) {
        unsigned char a = buf[0];
        unsigned char b = n > 1 ? buf[1] : 0;
        unsigned char c = n > 2 ? buf[2] : 0;
        fputc(b64chars[a >> 2], out);
        fputc(b64chars[((a & 3) << 4) | (b >> 4)], out);
        fputc(n > 1 ? b64chars[((b & 15) << 2) | (c >> 6)] : '=', out);
        fputc(n > 2 ? b64chars[c & 63] : '=', out);
    }
}

static void emit_local_img(const char *url, int url_len,
                           const char *alt, int alt_len, FILE *out) {
    char abs_path[MAX_LINE * 2];
    if (g_base_dir[0])
        snprintf(abs_path, sizeof(abs_path), "%s/%.*s", g_base_dir, url_len, url);
    else
        snprintf(abs_path, sizeof(abs_path), "%.*s", url_len, url);

    fputs("<div class=\"img-wrap\">", out);
    FILE *imgf = fopen(abs_path, "rb");
    if (imgf) {
        char url_z[MAX_LINE];
        snprintf(url_z, sizeof(url_z), "%.*s", url_len, url);
        fprintf(out, "<img src=\"data:%s;base64,", mime_from_ext(url_z));
        base64_file(imgf, out);
        fclose(imgf);
        fputs("\" alt=\"", out);
        html_escape(alt, alt_len, out);
        fputs("\">", out);
    } else {
        fputs("<img src=\"", out);
        html_escape(url, url_len, out);
        fputs("\" alt=\"", out);
        html_escape(alt, alt_len, out);
        fputs("\">", out);
    }
    fputs("</div>", out);
}

static void process_inline(const char *text, FILE *out);

static void process_inline(const char *text, FILE *out) {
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
                    const char *alt = text + i + 2;
                    int alt_len = j - i - 2;
                    if (is_remote_url(url)) {
                        fputs("<div class=\"img-wrap\"><img src=\"", out);
                        html_escape(url, url_len, out);
                        fputs("\" alt=\"", out);
                        html_escape(alt, alt_len, out);
                        fputs("\"></div>", out);
                    } else {
                        emit_local_img(url, url_len, alt, alt_len, out);
                    }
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
                        fputs("<span style=\"color:", out);
                        html_escape(text + j + 2, k - j - 2, out);
                        fputs("\">", out);
                        char inner[MAX_LINE];
                        int il = j - i - 1;
                        strncpy(inner, text + i + 1, il);
                        inner[il] = '\0';
                        process_inline(inner, out);
                        fputs("</span>", out);
                        i = k + 1;
                        continue;
                    }
                } else if (text[j+1] == '(') {
                    int k = j + 2;
                    while (k < len && text[k] != ')') k++;
                    if (k < len) {
                        fputs("<a href=\"", out);
                        html_escape(text + j + 2, k - j - 2, out);
                        fputs("\">", out);
                        char inner[MAX_LINE];
                        int il = j - i - 1;
                        strncpy(inner, text + i + 1, il);
                        inner[il] = '\0';
                        process_inline(inner, out);
                        fputs("</a>", out);
                        i = k + 1;
                        continue;
                    }
                }
            }
        }

        /* $$math$$ inline display — must check before single $ */
        if (text[i] == '$' && i+1 < len && text[i+1] == '$') {
            int j = i + 2;
            while (j+1 < len && !(text[j] == '$' && text[j+1] == '$')) j++;
            if (j+1 < len) {
                fputs("$$", out);
                html_escape(text + i + 2, j - i - 2, out);
                fputs("$$", out);
                i = j + 2;
                continue;
            }
        }

        /* $math$ inline */
        if (text[i] == '$') {
            int j = i + 1;
            while (j < len && text[j] != '$') j++;
            if (j < len) {
                fputc('$', out);
                html_escape(text + i + 1, j - i - 1, out);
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
                fputs("<del>", out);
                html_escape(text + i + 2, j - i - 2, out);
                fputs("</del>", out);
                i = j + 2;
                continue;
            }
        }

        /* **bold** — must check before *italic* */
        if (text[i] == '*' && i+1 < len && text[i+1] == '*') {
            int j = i + 2;
            while (j+1 < len && !(text[j] == '*' && text[j+1] == '*')) j++;
            if (j+1 < len) {
                fputs("<strong>", out);
                char inner[MAX_LINE];
                int il = j - i - 2;
                strncpy(inner, text + i + 2, il);
                inner[il] = '\0';
                process_inline(inner, out);
                fputs("</strong>", out);
                i = j + 2;
                continue;
            }
        }

        /* *italic* */
        if (text[i] == '*') {
            int j = i + 1;
            while (j < len && text[j] != '*') j++;
            if (j < len) {
                fputs("<em>", out);
                char inner[MAX_LINE];
                int il = j - i - 1;
                strncpy(inner, text + i + 1, il);
                inner[il] = '\0';
                process_inline(inner, out);
                fputs("</em>", out);
                i = j + 1;
                continue;
            }
        }

        /* `inline code` */
        if (text[i] == '`') {
            int j = i + 1;
            while (j < len && text[j] != '`') j++;
            if (j < len) {
                fputs("<code>", out);
                html_escape(text + i + 1, j - i - 1, out);
                fputs("</code>", out);
                i = j + 1;
                continue;
            }
        }

        /* regular character (html-escaped) */
        if      (text[i] == '<') fputs("&lt;",  out);
        else if (text[i] == '>') fputs("&gt;",  out);
        else if (text[i] == '&') fputs("&amp;", out);
        else                     fputc(text[i],  out);
        i++;
    }
}

/* ── block helpers ──────────────────────────────────────────────── */

static void close_block(State *s, FILE *out) {
    switch (*s) {
        case STATE_PARAGRAPH:  fputs("</p>\n",             out); break;
        case STATE_UL:         fputs("</ul>\n",            out); break;
        case STATE_OL:         fputs("</ol>\n",            out); break;
        case STATE_BLOCKQUOTE: fputs("</blockquote>\n",    out); break;
        case STATE_TABLE:      fputs("</tbody>\n</table>\n", out); break;
        default: break;
    }
    *s = STATE_NORMAL;
}

static int is_hr(const char *line) {
    char c = line[0];
    if (c != '-' && c != '*' && c != '_') return 0;
    int count = 0;
    for (int i = 0; line[i]; i++) {
        if (line[i] == c) count++;
        else if (line[i] != ' ') return 0;
    }
    return count >= 3;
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

static void table_row(const char *line, const char *tag, FILE *out) {
    fputs("<tr>", out);
    const char *p = (*line == '|') ? line + 1 : line;
    while (*p) {
        const char *s = p;
        while (*p && *p != '|') p++;
        const char *e = p;
        while (s < e && *s == ' ')    s++;
        while (e > s && *(e-1) == ' ') e--;
        fprintf(out, "<%s>", tag);
        char cell[MAX_LINE];
        int cl = (int)(e - s);
        if (cl < 0) cl = 0;
        strncpy(cell, s, cl);
        cell[cl] = '\0';
        process_inline(cell, out);
        fprintf(out, "</%s>", tag);
        if (*p == '|') p++;
    }
    fputs("</tr>\n", out);
}

/* ── video embed ────────────────────────────────────────────────── */

static void emit_video(const char *url, FILE *out) {
    char id[64];
    int i;
    const char *p;

    while (*url == ' ' || *url == '\t') url++;

    /* YouTube: youtube.com/watch?v=ID */
    p = strstr(url, "youtube.com/watch");
    if (p) {
        const char *v = strstr(p, "v=");
        if (v) {
            v += 2;
            for (i = 0; v[i] && v[i] != '&' && v[i] != ' ' && i < 63; i++)
                id[i] = v[i];
            id[i] = '\0';
            if (i > 0) {
                fprintf(out,
                    "<div class=\"video-embed\">\n"
                    "<iframe src=\"https://www.youtube.com/embed/%s\""
                    " allow=\"accelerometer;autoplay;clipboard-write;"
                    "encrypted-media;gyroscope;picture-in-picture\""
                    " allowfullscreen></iframe>\n</div>\n", id);
                return;
            }
        }
    }

    /* youtu.be/ID */
    p = strstr(url, "youtu.be/");
    if (p) {
        p += 9;
        for (i = 0; p[i] && p[i] != '?' && p[i] != ' ' && i < 63; i++)
            id[i] = p[i];
        id[i] = '\0';
        if (i > 0) {
            fprintf(out,
                "<div class=\"video-embed\">\n"
                "<iframe src=\"https://www.youtube.com/embed/%s\""
                " allow=\"accelerometer;autoplay;clipboard-write;"
                "encrypted-media;gyroscope;picture-in-picture\""
                " allowfullscreen></iframe>\n</div>\n", id);
            return;
        }
    }

    /* Vimeo: vimeo.com/ID */
    p = strstr(url, "vimeo.com/");
    if (p) {
        p += 10;
        for (i = 0; isdigit((unsigned char)p[i]) && i < 63; i++)
            id[i] = p[i];
        id[i] = '\0';
        if (i > 0) {
            fprintf(out,
                "<div class=\"video-embed\">\n"
                "<iframe src=\"https://player.vimeo.com/video/%s\""
                " allowfullscreen></iframe>\n</div>\n", id);
            return;
        }
    }

    /* fallback: HTML5 video */
    fputs("<video controls style=\"width:100%;margin:1rem 0;border-radius:4px\">"
          "<source src=\"", out);
    html_escape(url, (int)strlen(url), out);
    fputs("\"></video>\n", out);
}

/* ── HTML template ──────────────────────────────────────────────── */

static void write_header(FILE *out, const char *title, Theme theme) {
    int dark = (theme == THEME_DARK);

    const char *bg       = dark ? "#1a1a2e" : "#ffffff";
    const char *fg       = dark ? "#e0e0e0" : "#1a1a1a";
    const char *bg2      = dark ? "#16213e" : "#f5f5f5";
    const char *border   = dark ? "#2a2a4a" : "#cccccc";
    const char *th_bg    = dark ? "#0f3460" : "#f0f0f0";
    const char *link     = dark ? "#58a6ff" : "#0066cc";
    const char *detail_b = dark ? "#2a2a4a" : "#cccccc";

    const char *navbg = dark ? "rgba(255,255,255,.12)" : "rgba(0,0,0,.1)";

    fprintf(out,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "<meta charset=\"UTF-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
        "<title>%s</title>\n"
        "<link rel=\"stylesheet\""
        " href=\"https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.css\">\n"
        "<script defer"
        " src=\"https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.js\"></script>\n"
        "<script defer"
        " src=\"https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/contrib/auto-render.min.js\"\n"
        "  onload=\"renderMathInElement(document.body,{"
        "delimiters:["
        "{left:'$$',right:'$$',display:true},"
        "{left:'$',right:'$',display:false}"
        "]});\"></script>\n"
        "<script src=\"https://www.desmos.com/api/v1.9/calculator.js"
        "?apiKey=dcb31709b452b1cf9dc26972add0fda6\"></script>\n"
        "<style>\n"
        "  html,body{height:100%%;margin:0;padding:0;overflow:hidden;"
        "background:%s;color:%s;font-family:sans-serif;line-height:1.7}\n"
        "  a{color:%s}\n"
        "  #slides{display:flex;height:100%%;transition:transform .35s ease}\n"
        "  .slide{width:100vw;height:100vh;overflow:hidden;flex-shrink:0;"
        "box-sizing:border-box;"
        "padding:3rem max(3rem,calc((100vw - 720px) / 2)) 4.5rem}\n"
        "  #nav{position:fixed;bottom:1.2rem;left:50%%;transform:translateX(-50%%);"
        "display:flex;align-items:center;gap:.8rem;background:%s;"
        "padding:.35rem .9rem;border-radius:99px;z-index:100;user-select:none}\n"
        "  #nav button{background:none;border:none;color:%s;"
        "cursor:pointer;font-size:1.1rem;padding:.1rem .3rem;line-height:1}\n"
        "  #nav button:disabled{opacity:.25;cursor:default}\n"
        "  #nav span{font-size:.8rem;min-width:3rem;text-align:center}\n"
        "  hr{border:none;border-top:1px solid %s;margin:2rem 0}\n"
        "  pre{background:%s;padding:1rem;border-radius:4px;overflow-x:auto}\n"
        "  code{background:%s;padding:.1em .3em;border-radius:3px;font-size:.9em}\n"
        "  pre code{background:none;padding:0}\n"
        "  table{border-collapse:collapse;width:100%%}\n"
        "  th,td{border:1px solid %s;padding:.4rem .8rem;text-align:left}\n"
        "  th{background:%s}\n"
        "  details{border:1px solid %s;border-radius:4px;padding:.5rem 1rem;margin:1rem 0}\n"
        "  summary{cursor:pointer;font-weight:bold;padding:.2rem 0}\n"
        "  blockquote{border-left:3px solid %s;margin:0;padding:.5rem 1rem;color:%s}\n"
        "  .desmos{width:100%%;height:420px;margin:1rem 0}\n"
        "  .video-embed{position:relative;padding-top:56.25%%;margin:1rem 0;"
        "overflow:hidden;border-radius:4px}\n"
        "  .video-embed iframe{position:absolute;top:0;left:0;width:100%%;height:100%%;border:0}\n"
        "  .img-wrap{text-align:center;margin:1.5rem 0}\n"
        "  .img-wrap img{max-width:480px;width:100%%;cursor:zoom-in;"
        "border-radius:4px;box-shadow:0 2px 12px rgba(0,0,0,.35)}\n"
        "  #lb{display:none;position:fixed;inset:0;background:rgba(0,0,0,.88);"
        "z-index:9999;cursor:zoom-out;align-items:center;justify-content:center}\n"
        "  #lb.open{display:flex}\n"
        "  #lb img{max-width:90%%;max-height:90vh;border-radius:4px;"
        "box-shadow:0 4px 32px rgba(0,0,0,.6)}\n"
        "</style>\n"
        "</head>\n"
        "<body>\n",
        title,
        bg, fg,
        link,
        navbg, fg,
        border,          /* hr border-top */
        bg2, bg2,
        border, th_bg, detail_b,
        border, dark ? "#a0a0c0" : "#555555"
    );
}

static void write_footer(FILE *out) {
    fputs(
        "<div id=\"lb\"><img alt=\"\"></div>\n"
        "<script>\n"
        "window.addEventListener('load',function(){\n"
        "  var body=document.body;\n"
        "  var lb=document.getElementById('lb');\n"
        "  var H=window.innerHeight;\n"
        /* collect content elements */
        "  var elems=Array.from(body.children).filter(function(el){return el!==lb;});\n"
        /* build slide container */
        "  var wrap=document.createElement('div');\n"
        "  wrap.id='slides';\n"
        "  body.insertBefore(wrap,lb);\n"
        "  function newSlide(){\n"
        "    var s=document.createElement('div');\n"
        "    s.className='slide';\n"
        "    wrap.appendChild(s);\n"
        "    return s;\n"
        "  }\n"
        "  var slide=newSlide();\n"
        "  var MIN_AFTER=Math.max(120,H*0.20);\n"
        /* add elements one by one; break on overflow or heading with no room to breathe */
        "  elems.forEach(function(el){\n"
        "    var wasEmpty=(slide.children.length===0);\n"
        "    var isH=/^H[1-6]$/.test(el.tagName);\n"
        "    slide.appendChild(el);\n"
        "    var hardOver=slide.scrollHeight>H;\n"
        "    var tooTight=isH&&!hardOver&&!wasEmpty&&(H-slide.scrollHeight<MIN_AFTER);\n"
        "    if((hardOver||tooTight)&&!wasEmpty){\n"
        "      slide.removeChild(el);\n"
        /* on hard overflow of non-heading: also pull a lone trailing heading */
        "      if(hardOver&&!isH){\n"
        "        var last=slide.lastElementChild;\n"
        "        if(last&&/^H[1-6]$/.test(last.tagName)){\n"
        "          slide.removeChild(last);\n"
        "          slide=newSlide();\n"
        "          slide.appendChild(last);\n"
        "          slide.appendChild(el);\n"
        "          return;\n"
        "        }\n"
        "      }\n"
        "      slide=newSlide();\n"
        "      slide.appendChild(el);\n"
        "    }\n"
        "  });\n"
        /* nav bar */
        "  var total=wrap.querySelectorAll('.slide').length,cur=0;\n"
        "  var nav=document.createElement('div');\n"
        "  nav.id='nav';\n"
        "  nav.innerHTML='<button id=\"pv\">&#8592;</button>'\n"
        "               +'<span id=\"ind\"></span>'\n"
        "               +'<button id=\"nx\">&#8594;</button>';\n"
        "  body.appendChild(nav);\n"
        "  function goTo(n){\n"
        "    cur=Math.max(0,Math.min(n,total-1));\n"
        "    wrap.style.transform='translateX(-'+(cur*100)+'vw)';\n"
        "    document.getElementById('ind').textContent=(cur+1)+' / '+total;\n"
        "    document.getElementById('pv').disabled=(cur===0);\n"
        "    document.getElementById('nx').disabled=(cur===total-1);\n"
        "  }\n"
        "  document.getElementById('pv').addEventListener('click',function(){goTo(cur-1);});\n"
        "  document.getElementById('nx').addEventListener('click',function(){goTo(cur+1);});\n"
        "  document.addEventListener('keydown',function(e){\n"
        "    if(e.key==='ArrowRight'||e.key==='ArrowDown')goTo(cur+1);\n"
        "    if(e.key==='ArrowLeft' ||e.key==='ArrowUp')  goTo(cur-1);\n"
        "  });\n"
        "  goTo(0);\n"
        /* lightbox */
        "  var li=lb.querySelector('img');\n"
        "  document.querySelectorAll('.img-wrap img').forEach(function(img){\n"
        "    img.addEventListener('click',function(){\n"
        "      li.src=this.src;lb.classList.add('open');\n"
        "    });\n"
        "  });\n"
        "  lb.addEventListener('click',function(){lb.classList.remove('open');});\n"
        "});\n"
        "</script>\n"
        "</body>\n</html>\n", out);
}

/* ── main parser ────────────────────────────────────────────────── */

void parse_mde(FILE *input, FILE *output, const char *title, Theme theme, const char *base_dir) {
    strncpy(g_base_dir, base_dir ? base_dir : "", MAX_LINE - 1);
    g_base_dir[MAX_LINE - 1] = '\0';
    write_header(output, title, theme);

    char line[MAX_LINE];
    State state    = STATE_NORMAL;
    int in_collapsible = 0;
    int desmos_id  = 0;

    char desmos_exprs[MAX_EXPRS][MAX_EXPR];
    int  desmos_count = 0;

    char math_buf[MAX_LINE * 32];
    int  math_len  = 0;

    char video_url[MAX_LINE];
    video_url[0] = '\0';

    while (fgets(line, sizeof(line), input)) {
        int len = (int)strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r'))
            line[--len] = '\0';

        /* ── inside fenced code block ── */
        if (state == STATE_CODE_BLOCK) {
            if (strcmp(line, "```") == 0) {
                fputs("</code></pre>\n", output);
                state = STATE_NORMAL;
            } else {
                html_escape(line, len, output);
                fputc('\n', output);
            }
            continue;
        }

        /* ── inside desmos block ── */
        if (state == STATE_DESMOS_BLOCK) {
            if (strcmp(line, "```") == 0) {
                int id = desmos_id++;
                const char *desbg = "'#f0f0f0'";
                fprintf(output,
                    "<div id=\"desmos-%d\" class=\"desmos\"></div>\n"
                    "<script>(function(){\n"
                    "  var e=document.getElementById('desmos-%d');\n"
                    "  var c=Desmos.GraphingCalculator(e,{backgroundColor:%s});\n",
                    id, id, desbg);
                for (int k = 0; k < desmos_count; k++) {
                    fprintf(output, "  c.setExpression({id:'e%d',latex:'", k);
                    for (int j = 0; desmos_exprs[k][j]; j++) {
                        char ch = desmos_exprs[k][j];
                        if      (ch == '\'') fputs("\\'",  output);
                        else if (ch == '\\') fputs("\\\\", output);
                        else                 fputc(ch,     output);
                    }
                    fputs("'});\n", output);
                }
                fputs("})();</script>\n", output);
                desmos_count = 0;
                state = STATE_NORMAL;
            } else if (len > 0 && desmos_count < MAX_EXPRS) {
                strncpy(desmos_exprs[desmos_count], line, MAX_EXPR - 1);
                desmos_exprs[desmos_count][MAX_EXPR - 1] = '\0';
                desmos_count++;
            }
            continue;
        }

        /* ── inside video block ── */
        if (state == STATE_VIDEO_BLOCK) {
            if (strcmp(line, "```") == 0) {
                if (video_url[0]) emit_video(video_url, output);
                video_url[0] = '\0';
                state = STATE_NORMAL;
            } else if (len > 0 && !video_url[0]) {
                strncpy(video_url, line, MAX_LINE - 1);
                video_url[MAX_LINE - 1] = '\0';
            }
            continue;
        }

        /* ── inside math block ── */
        if (state == STATE_MATH_BLOCK) {
            if (strcmp(line, "$$") == 0) {
                fputs("<div>$$\n", output);
                fwrite(math_buf, 1, math_len, output);
                fputs("$$</div>\n", output);
                math_buf[0] = '\0';
                math_len = 0;
                state = STATE_NORMAL;
            } else {
                /* html-escape so <, >, & survive the HTML parser;
                   KaTeX reads decoded text content from the DOM */
                char tmp[MAX_LINE * 2];
                int ti = 0;
                for (int j = 0; j < len && ti < (int)sizeof(tmp) - 6; j++) {
                    if      (line[j] == '<') { memcpy(tmp+ti,"&lt;", 4); ti+=4; }
                    else if (line[j] == '>') { memcpy(tmp+ti,"&gt;", 4); ti+=4; }
                    else if (line[j] == '&') { memcpy(tmp+ti,"&amp;",5); ti+=5; }
                    else tmp[ti++] = line[j];
                }
                tmp[ti++] = '\n';
                tmp[ti]   = '\0';
                if (math_len + ti < (int)sizeof(math_buf) - 1) {
                    memcpy(math_buf + math_len, tmp, ti);
                    math_len += ti;
                    math_buf[math_len] = '\0';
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
            fputs("</details>\n", output);
            in_collapsible = 0;
            continue;
        }

        /* ── collapsible open ── */
        if (!in_collapsible && strncmp(line, "+++ ", 4) == 0) {
            close_block(&state, output);
            fputs("<details>\n<summary>", output);
            process_inline(line + 4, output);
            fputs("</summary>\n", output);
            in_collapsible = 1;
            continue;
        }

        /* ── fenced code / desmos block open ── */
        if (strncmp(line, "```", 3) == 0) {
            close_block(&state, output);
            const char *lang = line + 3;
            if (strcmp(lang, "desmos") == 0) {
                desmos_count = 0;
                state = STATE_DESMOS_BLOCK;
            } else if (strcmp(lang, "video") == 0) {
                video_url[0] = '\0';
                state = STATE_VIDEO_BLOCK;
            } else {
                if (*lang) fprintf(output, "<pre><code class=\"language-%s\">", lang);
                else       fputs("<pre><code>", output);
                state = STATE_CODE_BLOCK;
            }
            continue;
        }

        /* ── math block open ── */
        if (strcmp(line, "$$") == 0) {
            close_block(&state, output);
            math_buf[0] = '\0';
            math_len = 0;
            state = STATE_MATH_BLOCK;
            continue;
        }

        /* ── horizontal rule ── */
        if (is_hr(line)) {
            close_block(&state, output);
            fputs("<hr>\n", output);
            continue;
        }

        /* ── heading ── */
        int hlvl = heading_level(line);
        if (hlvl > 0) {
            close_block(&state, output);
            fprintf(output, "<h%d>", hlvl);
            process_inline(line + hlvl + 1, output);
            fprintf(output, "</h%d>\n", hlvl);
            continue;
        }

        /* ── blockquote ── */
        if (strncmp(line, "> ", 2) == 0) {
            if (state != STATE_BLOCKQUOTE) {
                close_block(&state, output);
                fputs("<blockquote>\n", output);
                state = STATE_BLOCKQUOTE;
            }
            process_inline(line + 2, output);
            fputc('\n', output);
            continue;
        } else if (state == STATE_BLOCKQUOTE) {
            close_block(&state, output);
        }

        /* ── unordered list ── */
        if (is_ul_item(line)) {
            if (state != STATE_UL) {
                close_block(&state, output);
                fputs("<ul>\n", output);
                state = STATE_UL;
            }
            fputs("<li>", output);
            process_inline(line + 2, output);
            fputs("</li>\n", output);
            continue;
        }

        /* ── ordered list ── */
        if (is_ol_item(line)) {
            if (state != STATE_OL) {
                close_block(&state, output);
                fputs("<ol>\n", output);
                state = STATE_OL;
            }
            int j = 0;
            while (isdigit((unsigned char)line[j])) j++;
            fputs("<li>", output);
            process_inline(line + j + 2, output);
            fputs("</li>\n", output);
            continue;
        }

        /* ── table ── */
        if (line[0] == '|') {
            if (state != STATE_TABLE) {
                close_block(&state, output);
                fputs("<table>\n<thead>\n", output);
                table_row(line, "th", output);
                fputs("</thead>\n<tbody>\n", output);
                state = STATE_TABLE;
            } else if (is_table_sep(line)) {
                /* skip separator row */
            } else {
                table_row(line, "td", output);
            }
            continue;
        } else if (state == STATE_TABLE) {
            close_block(&state, output);
        }

        /* ── paragraph ── */
        if (state != STATE_PARAGRAPH) {
            close_block(&state, output);
            fputs("<p>", output);
            state = STATE_PARAGRAPH;
        } else {
            fputc(' ', output);
        }
        process_inline(line, output);
    }

    /* flush any open block */
    close_block(&state, output);
    if (in_collapsible) fputs("</details>\n", output);

    write_footer(output);
}
