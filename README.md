<p align="center">
  <img src="share/branding/linea-64.svg" width="96" alt="Linea logo">
</p>

<h1 align="center">Linea</h1>

<p align="center">
  A vector image editor with SVG support — reimagined, not ported.<br>
  Modern, intuitive, and designed by human designers.
</p>

<p align="center">
  <a href="https://github.com/mikekov/linea"><img src="https://img.shields.io/badge/github-mikekov%2Flinea-blue?logo=github" alt="GitHub"></a>
  <img src="https://img.shields.io/badge/license-GPL--2.0--or--later-green" alt="License: GPL-2.0-or-later">
  <img src="https://img.shields.io/badge/platform-macOS-lightgrey?logo=apple" alt="Platform: macOS">
  <img src="https://img.shields.io/badge/status-work%20in%20progress-orange" alt="Status: work in progress">
</p>

<p align="center">
  <img src="doc/screenshot/overview.png" alt="Linea editing an SVG document" width="900">
</p>

## What is Linea?

Linea is a vector graphics editor built around SVG. It reimagines the
category with a modern, intuitive UI that is simple to use — designed by
human designers, for humans.

Under the hood, Linea retains many of [Inkscape](https://inkscape.org)'s
capabilities — same document model, same SVG feature depth — while
presenting them through a cleaner, more approachable interface.

## Highlights

- **Native SVG editing** — paths, shapes, text, clones, groups and layers
- **Drawing tools** — pen and pencil for Bézier paths, rectangles,
  ellipses, stars, polygons, spirals, calligraphy, and more
- **Full styling control** — fills, strokes, gradients, patterns, hatches,
  markers, opacity, and blend modes
- **Color, done right** — multiple color pickers including OKLCH, swatches,
  and customizable palettes
- **Filters and Live Path Effects** — drop shadows, blurs, and
  non-destructive path effects like rounded corners and tiling
- **Multi-page documents** — create, reorder and manage pages in one file
- **Object tree** — browse, search and manage every element in the document
- **Snapping, grids and guides** — precision when you need it
- **Light and dark themes** — including customizable canvas themes
- **Command palette** — press `?` and create or modify objects with
  commands ([docs](doc/console.md))
- **Lua scripting** — automate the document with a built-in scripting API
  ([docs](doc/scripting.md))
- **Extensions** — compatible with the Inkscape extension ecosystem

## Gallery

<p align="center">
  <img src="doc/screenshot/color.png" alt="Color editing in Linea" title="Color editing" width="53%">
  <img src="doc/screenshot/scripting.png" alt="Scripting in Linea" title="Lua scripting" width="37%">
</p>

<p align="center">
  <img src="doc/screenshot/dark-mode.png" alt="Dark theme in Linea" title="Dark canvas theme" width="32%">
  <img src="doc/screenshot/collapsed-panels.png" alt="Editing with panels collapsed" title="Panels collapsed for a clean canvas" width="32%">
  <img src="doc/screenshot/home-page.png" alt="Linea home page" title="Home page: recent files and templates" width="32%">
</p>

## Building

Linea currently builds on macOS with Homebrew dependencies, CMake and
Ninja:

```bash
git clone --recurse-submodules https://github.com/mikekov/linea.git
cd linea
./configure.sh
cd build && ninja
```

See [doc/build-macos.md](doc/build-macos.md) for the full dependency list
and instructions.

## Status

Linea is a work in progress and under active development. Preview builds
are available in [releases](releases/). Expect rough edges — some features
may not work as expected.

# and if you find one, please [open an issue](https://github.com/mikekov/linea/issues).

## License

Linea is free software, available under the
[GNU GPL-2.0-or-later](COPYING) (see source file headers for
details and exceptions).
