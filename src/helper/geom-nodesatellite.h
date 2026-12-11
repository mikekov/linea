// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * NodeSatellite -- a per node holder of data.
 *//*
 * Authors:
 * see git history
 * Jabier Arraiza Cenoz<jabier.arraiza@marker.es>
 *
 * Copyright (C) 2017 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_SATELLITE_H
#define SEEN_SATELLITE_H

#include <map>
#include <boost/assign.hpp>
#include <2geom/sbasis-geometric.h>

#include "util/enums.h"

enum NodeSatelliteType {
    FILLET = 0,       // Fillet
    INVERSE_FILLET,   // Inverse Fillet
    CHAMFER,          // Chamfer
    INVERSE_CHAMFER,  // Inverse Chamfer
    INVALID_SATELLITE // Invalid NodeSatellite
};
/**
 * @brief NodeSatellite a per node holder of data.
 */

class NodeSatellite {
public:
    NodeSatellite();
    NodeSatellite(NodeSatelliteType nodesatellite_type);

    virtual ~NodeSatellite();
    void setIsTime(bool set_is_time) { is_time = set_is_time; }
    void setSelected(bool set_selected) { selected = set_selected; }
    void setHasMirror(bool set_has_mirror) { has_mirror = set_has_mirror; }
    void setHidden(bool set_hidden) { hidden = set_hidden; }
    void setAmount(double set_amount) { amount = set_amount; }
    void setAngle(double set_angle) { angle = set_angle; }
    void setSteps(size_t set_steps) { steps = set_steps; }
    double lenToRad(const double A, const Geom::Curve& curve_in, const Geom::Curve& curve_out,
                    const NodeSatellite previousNodeSatellite) const;
    double radToLen(const double A, const Geom::Curve& curve_in, const Geom::Curve& curve_out) const;

    double time(const Geom::Curve& curve_in, bool inverse = false) const;
    double time(double A, bool inverse, const Geom::Curve& curve_in) const;
    double arcDistance(const Geom::Curve& curve_in) const;

    void setPosition(const Geom::Point p, const Geom::Curve& curve_in, bool inverse = false);
    Geom::Point getPosition(const Geom::Curve& curve_in, bool inverse = false) const;

    void setNodeSatellitesType(const gchar* A);
    const gchar* getNodeSatellitesTypeGchar() const;
    NodeSatelliteType nodesatellite_type;
    // The value stored could be a time value of the nodesatellite in the curve or a length of distance to the node from
    // the nodesatellite "is_time" tells us if it's a time or length value
    bool is_time;
    bool selected;
    bool has_mirror;
    bool hidden;
    // in "amount" we store the time or distance used in the nodesatellite
    double amount;
    double angle;
    size_t steps;
};

double timeAtArcLength(const double A, const Geom::Curve& curve_in);
double arcLengthAt(const double A, const Geom::Curve& curve_in);

#endif // SEEN_SATELLITE_H
