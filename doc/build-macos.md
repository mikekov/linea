# Compiling Linea on MacOS

Linea on MacOS can be built with Homebrew.

## Using Homebrew

### Dependencies

Prerequisites:

- Xcode command line tools (`xcode-select --install`); a full Xcode install is not required
- [HomeBrew](https://brew.sh/)

Make sure you don't have any MacPorts stuff in your PATH. <!-- TODO - how? -->

Install packages:
```
brew install \
    bdw-gc \
    boost \
    cairo \
    cairomm \
    ccache \
    cmake \
    double-conversion \
    dylibbundler \
    gettext \
    glibmm \
    gsl \
    icu4c \
    graphicsmagick \
    lcms2 \
    libepoxy \
    libxslt \
    meson \
    ninja \
    pango \
    pangomm \
    pkg-config \
    poppler \
    potrace \
    qt6
```

You may substitute `graphicsmagick` with `imagemagick@6`. Note that the plain
`imagemagick` formula installs ImageMagick 7, which the build cannot use: the
raster extensions are written against the ImageMagick 6 API, and CMake looks for
the `ImageMagick++` pkg-config module that only IM6 provides. `imagemagick@6` is
keg-only, so add it to `PKG_CONFIG_PATH` before configuring:

```
export PKG_CONFIG_PATH="$PKG_CONFIG_PATH:$(brew --prefix imagemagick@6)/lib/pkgconfig"
```

If neither library is found at configure time, the raster extensions
(`src/extension/internal/bitmap/`) are silently skipped and `imagemagick.cpp`
will not be compiled.


### Get Linea Source
Check out the source if you haven't already:

```
git clone --recurse-submodules https://github.com/mikekov/linea.git
cd linea
```

### Build Linea

Inside the Linea directory, run the following commands

```
# for debug build run:
./configure.sh

# or for release build:
# ./configure.sh -r

cd build

ninja

# Start Linea
./bin/linea.app/Contents/MacOS/linea
```

To create a distributable app bundle, run:

```
ninja install
# repeat to fix up QtSvg references that macdeployqt misses
ninja install
```

It will create `build/install/linea.app` with all dependencies bundled.

## Packaging

`ninja install` (or `cmake --install build`) installs to `build/install` by default,
producing `build/install/linea.app` with Qt frameworks bundled via `macdeployqt`.
Set `-DCMAKE_INSTALL_PREFIX=...` at configure time to install elsewhere.
Due to bugs in `macdeployqt`, the first run may miss QtSvg references. Running `ninja install` a second time will fix this.

## Problems

### gettext / Intl not found

`gettext` is keg-only. If configure can't find `Intl` or `msgfmt`, run
`brew link gettext` and re-run `./configure.sh`.

### ImageMagick / GraphicsMagick not found after installing

The pkg-config check result (`MAGICK_FOUND`) is cached in `build/CMakeCache.txt`.
If you installed `graphicsmagick` or `imagemagick@6` after a configure run that
failed to find it, re-run `./configure.sh` after deleting the cache, or delete
the `MAGICK_*` entries from `CMakeCache.txt`.

### Wrong library paths

Some libraries can cause trouble if they are picked up from the SDK instead of Homebrew (observed with libxslt and libxml2). Adding them to `$PKG_CONFIG_PATH` should fix this, e.g.:

```
export PKG_CONFIG_PATH="$PKG_CONFIG_PATH:$(brew --prefix)/opt/libxslt/lib/pkgconfig"
export PKG_CONFIG_PATH="$PKG_CONFIG_PATH:$(brew --prefix)/opt/libxml2/lib/pkgconfig"
```
