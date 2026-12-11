// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * This is the C++ glue between Inkscape and Potrace
 *
 * Copyright (C) 2019 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 *
 * Potrace, the wonderful tracer located at http://potrace.sourceforge.net,
 * is provided by the generosity of Peter Selinger, to whom we are grateful.
 *
 */
#ifndef INKSCAPE_TRACE_DEPIXELIZE_H
#define INKSCAPE_TRACE_DEPIXELIZE_H

#include "trace/trace.h"

namespace Depixelize {
class Options;
}

namespace Inkscape::Trace::Depixelize {

enum class TraceType { VORONOI, BSPLINES };

class DepixelizeTracingEngine final : public TracingEngine {
public:
    DepixelizeTracingEngine() = default;
    DepixelizeTracingEngine(TraceType traceType, double curves, int islands, int sparsePixels, double sparseMultiplier,
                            bool optimize);
    ~DepixelizeTracingEngine() override;

    TraceResult trace(const BitmapView& bmp, Async::Progress<double>& progress) override;
    QImage preview(const BitmapView& bmp) override;
    bool check_image_size(const Geom::IntPoint& size) const override;

private:
    std::unique_ptr<::Depixelize::Options> params;
    TraceType traceType = TraceType::VORONOI;
};

} // namespace Inkscape::Trace::Depixelize

#endif // INKSCAPE_TRACE_DEPIXELIZE_H
