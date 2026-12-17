// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Gaussian blur rendering benchmark.
 *
 * Renders an SVG document through Inkscape::Drawing (the real filter path,
 * including subsampling and threading) and reports render times.
 *
 * This is a measurement tool, not a regression test: it never fails on
 * timing, it just prints numbers. Run it directly:
 *
 *   ./build/bin/test_gaussian-blur-perf
 *
 * Configuration via environment variables:
 *   LINEA_BLUR_SVG      SVG document to render (default: generated doc with
 *                       a blurred group over a patterned background)
 *   LINEA_BLUR_VIEW     canvas viewport "WxH" in logical px (default: 1000x1000)
 *   LINEA_BLUR_CENTER   viewport center "x,y" in doc px (default: 440,320)
 *   LINEA_BLUR_SCALE    zoom factor, like export DPI (default: 4). 4 = 400%
 *   LINEA_BLUR_DPI      device pixel ratio for HiDPI (default: 2). 2 = Retina
 *   LINEA_BLUR_TILE     render as N-pixel tiles like the canvas (default: 0,
 *                       single pass). E.g. 300 matches the canvas tile size;
 *                       each tile re-evaluates every filter it overlaps.
 *   LINEA_BLUR_QUALITY  blur quality -2..2 (default: 0)
 *   LINEA_BLUR_FILTERQUALITY  filter pixel-buffer quality -2..2
 *                       (default: 1 = the app pref /options/filterquality/value).
 *                       Caps the filter pixel buffer's longest side:
 *                       -2:32, -1:64, 0:256, 1:1024, 2:unlimited.
 *   LINEA_BLUR_ITERS    timed render iterations (default: 10)
 *   LINEA_BLUR_THREADS  dispatch threads; unset = use default pool size
 *
 * For meaningful comparisons, pin everything except the variable under test
 * and compare medians, e.g.:
 *
 *   LINEA_BLUR_SCALE=4 LINEA_BLUR_QUALITY=-2 ./build/bin/test_gaussian-blur-perf
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <vector>

#include <2geom/int-rect.h>
#include <2geom/int-point.h>

#include "inkscape.h"
#include "document.h"
#include "object/sp-root.h"
#include "display/drawing.h"
#include "display/drawing-context.h"
#include "display/drawing-surface.h"
#include "util/units.h"

namespace Inkscape {

namespace {

const char* const DEFAULT_SVG = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink"
     xmlns:svg="http://www.w3.org/2000/svg"
     width="800" height="600" viewBox="0 0 800 600">
  <defs>
    <filter id="blur" x="-50%" y="-50%" width="200%" height="200%">
      <feGaussianBlur stdDeviation="8"/>
    </filter>
    <linearGradient id="grad" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#e74c3c"/>
      <stop offset="1" stop-color="#3498db"/>
    </linearGradient>
  </defs>
  <rect width="800" height="600" fill="url(#grad)"/>
  <g filter="url(#blur)">
    <rect x="100" y="100" width="250" height="180" fill="#2ecc71"/>
    <circle cx="450" cy="300" r="120" fill="#f1c40f"/>
    <path d="M200 500 L350 250 L500 500 Z" fill="#9b59b6"/>
    <text x="300" y="380" font-size="64" fill="#ffffff">blur</text>
  </g>
</svg>
)svg";

double env_or(const char* name, double fallback) {
    const char* v = std::getenv(name);
    return v ? std::atof(v) : fallback;
}

} // namespace

TEST(GaussianBlurPerf, RenderDocument)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }

    const double scale = env_or("LINEA_BLUR_SCALE", 4.0);
    const double dpi = env_or("LINEA_BLUR_DPI", 2.0);
    const int tile = static_cast<int>(env_or("LINEA_BLUR_TILE", 0.0));
    const int quality = static_cast<int>(env_or("LINEA_BLUR_QUALITY", 0.0));
    const int filterquality = static_cast<int>(env_or("LINEA_BLUR_FILTERQUALITY", 1.0));
    const int iters = std::max(1, static_cast<int>(env_or("LINEA_BLUR_ITERS", 10.0)));

    std::unique_ptr<SPDocument> doc;
    if (const char* path = std::getenv("LINEA_BLUR_SVG")) {
        doc = SPDocument::createNewDoc(path);
    } else {
        doc = SPDocument::createNewDocFromMem(std::span<const char>(DEFAULT_SVG, strlen(DEFAULT_SVG)));
    }
    ASSERT_TRUE((bool)doc);
    ASSERT_TRUE((bool)doc->getRoot());

    doc->ensureUpToDate();

    Inkscape::Drawing drawing;
    SPRoot* root = doc->getRoot();
    unsigned dkey = SPItem::display_key_new(1);
    DrawingItem* rootitem = root->invoke_show(drawing, dkey, SP_ITEM_SHOW_DISPLAY);
    drawing.setRoot(rootitem);
    drawing.setBlurQuality(quality);
    drawing.setFilterQuality(filterquality);
    if (const char* t = std::getenv("LINEA_BLUR_THREADS")) {
        drawing.setNumDispatchThreads(std::atoi(t));
    }
    drawing.update();
    std::fprintf(stderr, "[blur-perf] drawing.blurQuality() = %d filterQuality() = %d\n",
                 drawing.blurQuality(), drawing.filterQuality());

    // Canvas viewport in logical (CSS) pixels, centered on LINEA_BLUR_CENTER.
    // doc region = viewport / zoom; surface pixels = viewport * dpi.
    double view_w = 1000, view_h = 1000;
    if (const char* v = std::getenv("LINEA_BLUR_VIEW")) {
        std::sscanf(v, "%lfx%lf", &view_w, &view_h);
    }
    double cx = 450, cy = 400; // car.svg: center of the big blurred shadow (path3716, stdDeviation 27.8)
    if (const char* c = std::getenv("LINEA_BLUR_CENTER")) {
        std::sscanf(c, "%lf,%lf", &cx, &cy);
    }
    const Geom::Rect logbox(cx - view_w / (2 * scale), cy - view_h / (2 * scale),
                            cx + view_w / (2 * scale), cy + view_h / (2 * scale));
    const double px_scale = scale * dpi; // canvas pixels = logical * zoom * dpr
    const Geom::IntPoint pixdims(static_cast<int>(logbox.width() * px_scale),
                                 static_cast<int>(logbox.height() * px_scale));
    const Geom::IntRect area = logbox.roundOutwards();

    std::fprintf(stderr, "[blur-perf] area %.0fx%.0f @(%.0f,%.0f), zoom %.2f dpi %.1f -> %dx%d px, quality %d, tile %d, iters %d\n",
                 logbox.width(), logbox.height(), cx, cy, scale, dpi, pixdims.x(), pixdims.y(),
                 quality, tile, iters);

    const char* dump_path = std::getenv("LINEA_BLUR_DUMP");
    int dump_idx = 0;

    auto render_once = [&](RenderMode mode) {
        if (tile <= 0) {
            DrawingSurface ds(logbox, pixdims, static_cast<int>(dpi));
            DrawingContext dc(ds);
            drawing.render(dc, area);
            if (dump_path) {
                cairo_surface_write_to_png(ds.raw(),
                    (std::string(dump_path) + "." + std::to_string(static_cast<int>(mode)) + "." +
                     std::to_string(dump_idx++) + ".png").c_str());
            }
        } else {
            // Emulate canvas tiles: render the region in tile-sized chunks.
            // Filters are re-evaluated for every tile they overlap.
            for (int y = 0; y < pixdims.y(); y += tile) {
                for (int x = 0; x < pixdims.x(); x += tile) {
                    const auto th = std::min(tile, pixdims.y() - y);
                    const auto tw = std::min(tile, pixdims.x() - x);
                    const Geom::Rect tlog(logbox.min() + Geom::Point(x, y) / px_scale,
                                          logbox.min() + Geom::Point(x + tw, y + th) / px_scale);
                    DrawingSurface ds(tlog, Geom::IntPoint(tw, th), static_cast<int>(dpi));
                    DrawingContext dc(ds);
                    drawing.render(dc, tlog.roundOutwards());
                }
            }
        }
    };

    auto measure = [&](RenderMode mode, RenderModifier modifiers) {
        drawing.setRenderMode(mode);
        drawing.setRenderModifiers(modifiers);
        drawing.update();

        // Warmup: also populates caches like the canvas does on first paint.
        render_once(mode);

        std::vector<double> times;
        times.reserve(iters);
        for (int i = 0; i < iters; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            render_once(mode);
            const auto t1 = std::chrono::steady_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        }
        std::sort(times.begin(), times.end());
        return times;
    };

    // Baseline with filters disabled: median(normal) - median(no_filters)
    // approximates the total time spent rendering filter primitives.
    const auto bare = measure(RenderMode::NORMAL, RenderModifier::NO_FILTERS);
    const auto times = measure(RenderMode::NORMAL, RenderModifier::NONE);

    const double median = times[times.size() / 2];
    const double mean = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
    const double bare_median = bare[bare.size() / 2];
    std::fprintf(stderr, "[blur-perf] no-filters median %.1f ms\n", bare_median);
    std::fprintf(stderr, "[blur-perf] min %.1f ms | median %.1f ms | mean %.1f ms | max %.1f ms | filters ~%.1f ms\n",
                 times.front(), median, mean, times.back(), median - bare_median);
    RecordProperty("median_ms", median);
    RecordProperty("min_ms", times.front());
    RecordProperty("max_ms", times.back());
    RecordProperty("no_filters_median_ms", bare_median);
    RecordProperty("filters_ms", median - bare_median);

    root->invoke_hide(dkey);
}

} // namespace Inkscape
