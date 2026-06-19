# MDE — MarkDown Extended

MDE is a superset of Markdown designed for mathematical notes.
All standard Markdown syntax is valid MDE. Extensions add math, colors, images,
collapsible blocks, and interactive components.

---

## Math

Follows the LaTeX standard.

**Inline** — wrap with single `$`:

```
$x^2 + y^2 = r^2$
```

**Block** — wrap with double `$$` on their own lines:

```
$$
\int_0^\infty e^{-x} dx = 1
$$
```

---

## Colors

Extends the Markdown link syntax — replace the URL with a CSS color:

```
[text]{red}
[text]{#ff6600}
```

Accepts any CSS color value (named colors or hex).

---

## Tables

Adopts the GFM (GitHub Flavored Markdown) table syntax:

```
| Header 1 | Header 2 | Header 3 |
| -------- | -------- | -------- |
| Cell     | Cell     | Cell     |
```

Column alignment is controlled with `:` in the separator row:

```
| Left     | Center   | Right    |
| :------- | :------: | -------: |
| Cell     | Cell     | Cell     |
```

---

## Collapsible Blocks

A block that can be expanded and collapsed. Open with `+++` followed by the title, close with `+++`:

```
+++ Title
Content goes here.
Supports **markdown**, $formulas$, and other MDE syntax.
+++
```

---

## Images

Reuses the standard Markdown image syntax:

```
![alt text](path/to/image.png)
```

The path is relative to the `.mde` file's folder. In HTML output the image is
embedded as a base64 data URI — the file is fully standalone with no external assets.
Remote URLs (`http://`, `https://`) are kept as-is.

Clicking an image in HTML opens a full-screen lightbox; click anywhere to close.

Supported formats: PNG, JPEG, GIF, WebP, SVG.

In LaTeX output `\includegraphics` is used with the path relative to the `.tex` file.

---

## Components

Components reuse the Markdown fenced code block syntax with a custom language tag.

**Desmos** — interactive function grapher. Each line is one expression:

````
```desmos
y = x^2
y = sin(x)
```
````

**Video** — embeds a video preview. Supports YouTube, Vimeo, or any direct video URL:

````
```video
https://www.youtube.com/watch?v=dQw4w9WgXcQ
```
````

YouTube and Vimeo links produce a responsive 16:9 iframe embed.
Any other URL falls back to an HTML5 `<video>` player.

In LaTeX output both components are replaced with a descriptive text note.

If rendered by a standard Markdown viewer (no MDE support), these blocks fall back to plain code blocks.

---

## HTML Output

The HTML output is a single self-contained file — all images are base64-encoded inline,
and all scripts and styles load from CDN.

Content is displayed one **page at a time** (full viewport):

- **Arrow keys** `←` / `→` navigate between pages.
- **Prev / Next buttons** appear at the bottom center with a page counter.
- Pages are built automatically: content is packed greedily, breaking at block
  boundaries. Headings that would be left with little room below them are moved
  to the next page.

---

## CLI

```
mde [options] <file.mde>
```

| Option | Description |
| ------ | ----------- |
| `-h`, `--help` | Show help message and syntax reference |
| `--dark` | Dark theme HTML output (default) |
| `--light` | Light theme HTML output |
| `--latex` | Output LaTeX (`.tex`) instead of HTML |

The output file is written next to the input with the extension replaced (`.html` or `.tex`).

---

## File Extension

MDE files use the `.mde` extension.
