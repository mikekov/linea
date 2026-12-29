// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Inkscape SPGrid implementation
 *
 * Authors:
 * James Ferrarelli
 * Johan Engelen <johan@shouraizou.nl>
 * Lauris Kaplinski
 * Abhishek Sharma
 * Jon A. Cruz <jon@joncruz.org>
 * Tavmong Bah <tavmjong@free.fr>
 * see git history
 *
 * Copyright (C) 2022 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-grid.h"

#include <optional>
#include <string>
#include <glibmm/i18n.h>

#include "attributes.h"
#include "colors/manager.h"
#include "desktop.h"
#include "display/control/canvas-item-grid.h"
#include "display/control/canvas-item-ptr.h"
#include "document.h"
#include "grid-snapper.h"
#include "page-manager.h"
#include "snapper.h"
#include "sp-namedview.h"
#include "sp-page.h"
#include "svg/stringstream.h"
#include "svg/svg-length.h"
#include "util/numeric/converters.h"
#include "util/units.h"

using Linea::Util::UnitTable;

// default colors
static const auto GRID_DEFAULT_MAJOR_COLOR = Linea::Colors::Color::rgba(0x6aabcb, 0.36);
static const auto GRID_DEFAULT_MINOR_COLOR = Linea::Colors::Color::rgba(0x6aabcb, 0.18);

SPGrid::SPGrid()
    : _visible(true)
    , _enabled(true)
    , _dotted(false)
    , _snap_to_visible_only(true)
    , _cliptopage(true)
    , _behind_drawing(false)
    , _legacy(false)
    , _angle_y_vertical(true)
    , _major_color{GRID_DEFAULT_MAJOR_COLOR}
    , _minor_color{GRID_DEFAULT_MINOR_COLOR}
    , _pixel(true)
    , _grid_type(GridType::RECTANGULAR) {}

void SPGrid::create_new(SPDocument* document, Linea::XML::Node* parent, GridType type) {
    auto new_node = document->getReprDoc()->createElement("inkscape:grid");
    if (type == GridType::PERSPECTIVE) {
        new_node->setAttribute("type", "perspective");
    } else if (type == GridType::AXONOMETRIC) {
        new_node->setAttribute("type", "axonomgrid");
    } else if (type == GridType::MODULAR) {
        new_node->setAttribute("type", "modular");
    } else {
        new_node->setAttribute("type", "xygrid");
    }

    parent->appendChild(new_node);

    auto new_grid = dynamic_cast<SPGrid*>(document->getObjectByRepr(new_node));
    if (new_grid) new_grid->setPrefValues();

    new_grid->setEnabled(true);
    new_grid->setVisible(true);
    Linea::GC::release(new_node);
}

SPGrid::~SPGrid() = default;

void SPGrid::build(SPDocument* doc, Linea::XML::Node* repr) {
    SPObject::build(doc, repr);

    readAttr(SPAttr::TYPE);
    readAttr(SPAttr::UNITS);
    readAttr(SPAttr::ORIGINX);
    readAttr(SPAttr::ORIGINY);
    readAttr(SPAttr::SPACINGX);
    readAttr(SPAttr::SPACINGY);
    readAttr(SPAttr::ANGLE_X);
    readAttr(SPAttr::ANGLE_Z);
    readAttr(SPAttr::ANGLE_Y_VERTICAL);
    for (auto key : {SPAttr::PERSPECTIVE_POINTS, SPAttr::PERSPECTIVE_VPS, SPAttr::PERSPECTIVE_ANGLE,
                     SPAttr::PERSPECTIVE_DENSITY, SPAttr::PERSPECTIVE_RADIUS}) {
        readAttr(key);
    }
    readAttr(SPAttr::GAP_X);
    readAttr(SPAttr::GAP_Y);
    readAttr(SPAttr::MARGIN_X);
    readAttr(SPAttr::MARGIN_Y);
    readAttr(SPAttr::COLOR);
    readAttr(SPAttr::EMPCOLOR);
    readAttr(SPAttr::VISIBLE);
    readAttr(SPAttr::ENABLED);
    readAttr(SPAttr::MAJOR_LINE_INTERVAL);
    readAttr(SPAttr::DOTTED);
    readAttr(SPAttr::SNAP_TO_VISIBLE_ONLY);
    readAttr(SPAttr::CLIP_TO_PAGE);
    readAttr(SPAttr::BEHIND_DRAWING);

    _checkOldGrid(doc, repr);

    _page_selected_connection = document->getPageManager().connectPageSelected([this](void*) { update(nullptr, 0); });
    _page_modified_connection = document->getPageManager().connectPageModified([this](void*) { update(nullptr, 0); });

    doc->addResource("grid", this);
}

void SPGrid::release() {
    if (document) {
        document->removeResource("grid", this);
    }

    assert(views.empty());

    _page_selected_connection.disconnect();
    _page_modified_connection.disconnect();

    SPObject::release();
}

static std::optional<GridType> readGridType(const char* value) {
    if (!value) {
        return {};
    } else if (!std::strcmp(value, "xygrid")) {
        return GridType::RECTANGULAR;
    } else if (!std::strcmp(value, "axonomgrid")) {
        return GridType::AXONOMETRIC;
    } else if (!std::strcmp(value, "modular")) {
        return GridType::MODULAR;
    } else if (!std::strcmp(value, "perspective")) {
        return GridType::PERSPECTIVE;
    } else {
        return {};
    }
}

void SPGrid::set(SPAttr key, const gchar* value) {
    switch (key) {
        case SPAttr::TYPE: {
            const auto grid_type = readGridType(value).value_or(GridType::RECTANGULAR); // default
            if (grid_type != _grid_type) {
                _grid_type = grid_type;
                _recreateViews();
                requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            }
            break;
        }
        case SPAttr::PERSPECTIVE_POINTS:
        case SPAttr::PERSPECTIVE_VPS:
        case SPAttr::PERSPECTIVE_ANGLE:
        case SPAttr::PERSPECTIVE_DENSITY:
        case SPAttr::PERSPECTIVE_RADIUS: {
            const auto defaults = Linea::PerspectiveGrid();
            char* end = nullptr;
            auto number = value ? g_ascii_strtod(value, &end) : Geom::infinity();
            const auto finite = std::isfinite(number) && end != value && end && *end == '\0';
            if (key == SPAttr::PERSPECTIVE_VPS) {
                const auto coordinates = Linea::Util::read_vector(value ? value : "");
                _perspective.vanishing_points = defaults.vanishing_points;
                if (coordinates.size() == 6 && std::all_of(coordinates.begin(), coordinates.end(), [](double v) {
                        return std::isfinite(v) && std::abs(v) <= 1e9;
                    })) {
                    for (int index = 0; index < 3; ++index) {
                        _perspective.vanishing_points[index] =
                            Geom::Point(coordinates[2 * index], coordinates[2 * index + 1]);
                    }
                }
            } else if (key == SPAttr::PERSPECTIVE_POINTS) {
                _perspective.points = finite ? static_cast<int>(std::clamp(number, 1.0, 3.0)) : defaults.points;
            } else if (key == SPAttr::PERSPECTIVE_ANGLE) {
                _perspective.angle = finite ? Geom::rad_from_deg(std::fmod(number, 360.0)) : defaults.angle;
            } else if (key == SPAttr::PERSPECTIVE_DENSITY) {
                _perspective.angular_divisions =
                    finite ? std::clamp(static_cast<int>(std::round(number)), 4, 180) : defaults.angular_divisions;
            } else {
                _perspective.radius = finite ? std::clamp(number, 4.0, 200.0) : defaults.radius;
            }
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        }
        case SPAttr::UNITS: {
            auto unit = UnitTable::get().getUnit(value);
            if (_display_unit != unit) {
                _display_unit = unit;
                requestModified(SP_OBJECT_MODIFIED_FLAG);
            }
            break;
        }
        case SPAttr::ORIGINX:
            _origin_x.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::ORIGINY:
            _origin_y.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::SPACINGX:
            _spacing_x.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::SPACINGY:
            _spacing_y.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::ANGLE_X: // only meaningful for axonomgrid
            _angle_x.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::ANGLE_Z: // only meaningful for axonomgrid
            _angle_z.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::ANGLE_Y_VERTICAL: // only meaningful for axonomgrid
            _angle_y_vertical.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::GAP_X: // only meaningful for modular
            _gap_x.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::GAP_Y: // only meaningful for modular
            _gap_y.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::MARGIN_X: // only meaningful for modular
            _margin_x.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::MARGIN_Y: // only meaningful for modular
            _margin_y.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::COLOR: {
            const auto old_opacity = _minor_color.getOpacity();
            _minor_color = Linea::Colors::Color::parse(value).value_or(GRID_DEFAULT_MINOR_COLOR);
            _minor_color.setOpacity(old_opacity);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        }
        case SPAttr::EMPCOLOR: {
            const auto old_opacity = _major_color.getOpacity();
            _major_color = Linea::Colors::Color::parse(value).value_or(GRID_DEFAULT_MAJOR_COLOR);
            _major_color.setOpacity(old_opacity);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        }
        case SPAttr::VISIBLE:
            _visible.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::ENABLED:
            _enabled.read(value);
            if (_snapper) _snapper->setEnabled(_enabled);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::OPACITY:
            _minor_color.setOpacity(value ? g_ascii_strtod(value, nullptr) : 1.0);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::EMPOPACITY:
            _major_color.setOpacity(value ? g_ascii_strtod(value, nullptr) : 1.0);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::MAJOR_LINE_INTERVAL:
            _major_line_interval = value ? std::max(std::stoi(value), 1) : 5;
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::DOTTED: // only meaningful for rectangular grid
            _dotted.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::SNAP_TO_VISIBLE_ONLY:
            _snap_to_visible_only.read(value);
            if (_snapper) _snapper->setSnapVisibleOnly(_snap_to_visible_only);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::CLIP_TO_PAGE:
            _cliptopage.read(value);
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::BEHIND_DRAWING:
            _behind_drawing.read(value);
            _syncViewGroups();
            requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;
        default:
            SPObject::set(key, value);
            break;
    }
}

/**
 * checks for old grid attriubte keys from version 0.46 to
 * determine if there needs to be legacy attribute conversion
 */
void SPGrid::_checkOldGrid(SPDocument* doc, Linea::XML::Node* repr) {
    // the old defaults
    std::unordered_map<const char*, const char*> legacyattrs = {
        {"gridoriginx", "0px"},  {"gridoriginy", "0px"},     {"gridspacingx", "1px"},
        {"gridspacingy", "1px"}, {"gridcolor", "#3f3fff"},   {"gridempcolor", "#3f3fff"},
        {"gridopacity", "0.15"}, {"gridempopacity", "0.38"}, {"gridempspacing", "5"},
    };

    for (auto& iter : legacyattrs) {
        if (auto attr = repr->attribute(iter.first).data()) {
            _legacy = true;
            iter.second = attr;
        }
    }

    if (_legacy) {
        // generate new xy grid with the correct settings
        // first create the child xml node, then hook it to repr. This order is important, to not set off listeners to
        // repr before the new node is complete.
        Linea::XML::Document* xml_doc = document->getReprDoc();
        Linea::XML::Node* newnode = xml_doc->createElement("inkscape:grid");
        newnode->setAttribute("id", "GridFromPre046Settings");
        newnode->setAttribute("type", getSVGType());
        newnode->setAttribute("originx", legacyattrs["gridoriginx"]);
        newnode->setAttribute("originy", legacyattrs["gridoriginy"]);
        newnode->setAttribute("spacingx", legacyattrs["gridspacingx"]);
        newnode->setAttribute("spacingy", legacyattrs["gridspacingy"]);
        newnode->setAttribute("color", legacyattrs["gridcolor"]);
        newnode->setAttribute("empcolor", legacyattrs["gridempcolor"]);
        newnode->setAttribute("opacity", legacyattrs["gridopacity"]);
        newnode->setAttribute("empopacity", legacyattrs["gridempopacity"]);
        newnode->setAttribute("empspacing", legacyattrs["gridempspacing"]);

        repr->appendChild(newnode);
        Linea::GC::release(newnode);

        // remove all old settings
        repr->removeAttribute("gridoriginx");
        repr->removeAttribute("gridoriginy");
        repr->removeAttribute("gridspacingx");
        repr->removeAttribute("gridspacingy");
        repr->removeAttribute("gridcolor");
        repr->removeAttribute("gridempcolor");
        repr->removeAttribute("gridopacity");
        repr->removeAttribute("gridempopacity");
        repr->removeAttribute("gridempspacing");
    } else if (repr->attribute("id")) {
        // TODO(james): These need to come from preferences
        // fix v1.2 grids without spacing, units, origin defined
        auto fix = [&](SPAttr attr, const char* value) {
            auto key = sp_attribute_name(attr);
            if (repr->attribute(key).missing()) {
                repr->setAttribute(key, value);
                set(attr, value);
            }
        };
        auto fix_double = [&](SPAttr attr, double value) {
            auto key = sp_attribute_name(attr);
            if (repr->attribute(key).missing()) {
                // TODO: fix locale-dependent fmt
                auto str = std::to_string(value);
                repr->setAttribute(key, str.c_str());
                set(attr, str.c_str());
            }
        };

        Geom::Scale scale = document->getDocumentScale().inverse();
        Geom::Point default_origin = Geom::Point(0, 0) * scale;
        Geom::Point default_spacing = Geom::Point(1, 1) * scale;

        fix_double(SPAttr::ORIGINX, default_origin[Geom::X]);
        fix_double(SPAttr::ORIGINY, default_origin[Geom::Y]);
        const auto perspective = _grid_type == GridType::PERSPECTIVE;
        fix_double(SPAttr::SPACINGY, perspective ? 40.0 : default_spacing[Geom::Y]);
        if (perspective) {
            fix_double(SPAttr::SPACINGX, 40.0);
        }

        GridType type = readGridType(repr->attribute("type").data()).value_or(GridType::RECTANGULAR);
        switch (type) {
            case GridType::RECTANGULAR:
                fix_double(SPAttr::SPACINGX, default_spacing[Geom::X]);
                break;
            case GridType::AXONOMETRIC:
                fix(SPAttr::ANGLE_X, "30");
                fix(SPAttr::ANGLE_Z, "30");
                fix(SPAttr::SPACINGX, "1"); // not used by axonometric grid, but required for it to render
                break;
            case GridType::MODULAR:
                break;
            default:
                break;
        }

        if (repr->attribute("units").missing()) {
            auto prefs = Linea::Preferences::get();
            std::string prefpath = "/options/grids/" + std::string(getSVGType()) + "/units";
            Glib::ustring unit = prefs->getString(prefpath);
            if (unit.empty()) {
                setUnit("px");
                fix(SPAttr::UNITS, "px");
            } else {
                setUnit(unit);
                fix(SPAttr::UNITS, unit.c_str());
            }
        }
    }
}

/*
 * The grid needs to be initialized based on user preferences.
 * When a grid is created by either DocumentProperties or SPNamedView,
 * update the attributes to the corresponding grid type.
 */
void SPGrid::setPrefValues() {
    auto prefs = Linea::Preferences::get();

    std::string prefix;
    switch (getType()) {
        case GridType::RECTANGULAR:
            prefix = "/options/grids/xy";
            break;
        case GridType::AXONOMETRIC:
            prefix = "/options/grids/axonom";
            break;
        case GridType::MODULAR:
            prefix = "/options/grids/modular";
            break;
        case GridType::PERSPECTIVE:
            prefix = "/options/grids/perspective";
            break;
        default:
            g_assert_not_reached();
            break;
    }

    const auto modular = _grid_type == GridType::MODULAR;

    auto display_unit = document->getDisplayUnit();
    auto unit_pref = prefs->getString(prefix + "/units", display_unit->abbr);
    if (unit_pref.empty()) {
        unit_pref = display_unit->abbr;
    }
    setUnit(unit_pref);

    _display_unit = UnitTable::get().getUnit(unit_pref);

    // Origin and Spacing are the only two properties that vary depending on selected units
    // SPGrid should only store values in document units, convert whatever preferences are set to "px"
    // and then scale "px" to the document unit.
    using Linea::Util::Quantity;
    auto scale = document->getDocumentScale().inverse();
    setOrigin(Geom::Point(Quantity::convert(prefs->getDouble(prefix + "/origin_x"), _display_unit, "px"),
                          Quantity::convert(prefs->getDouble(prefix + "/origin_y"), _display_unit, "px")) *
              scale);

    auto default_spacing = modular ? 100.0 : _grid_type == GridType::PERSPECTIVE ? 40.0 : 1.0;
    if (_grid_type == GridType::PERSPECTIVE) {
        setPerspective(Linea::PerspectiveGrid());
    }
    setSpacing(
        Geom::Point(Quantity::convert(prefs->getDouble(prefix + "/spacing_x", default_spacing), _display_unit, "px"),
                    Quantity::convert(prefs->getDouble(prefix + "/spacing_y", default_spacing), _display_unit, "px")) *
        scale);

    setMajorColor(
        prefs->getColor(prefix + "/empcolor", /*modular ? "#0047cb4d" :*/ GRID_DEFAULT_MAJOR_COLOR.toString()));
    setMinorColor(prefs->getColor(prefix + "/color", /*modular ? "#0047cb26" :*/ GRID_DEFAULT_MINOR_COLOR.toString()));
    setMajorLineInterval(prefs->getInt(prefix + "/empspacing", _grid_type == GridType::PERSPECTIVE ? 5 : 0));

    setBehindDrawing(prefs->getBool(prefix + "/behinddrawing", _grid_type != GridType::PERSPECTIVE));

    // these prefs are bound specifically to one type of grid
    if (_grid_type == GridType::AXONOMETRIC) {
        setDotted(prefs->getBool("/options/grids/xy/dotted"));
        setAngleX(prefs->getDouble("/options/grids/axonom/angle_x"));
        setAngleZ(prefs->getDouble("/options/grids/axonom/angle_z"));
        setAngleYVertical(prefs->getBool("/options/grids/axonom/angle_y_vertical", true));
    }

    // modular grid properties
    if (_grid_type == GridType::MODULAR) {
        auto m = prefix + "/";

        auto margin = Geom::Point(Quantity::convert(prefs->getDouble(m + "marginx", 0), _display_unit, "px"),
                                  Quantity::convert(prefs->getDouble(m + "marginy", 0), _display_unit, "px")) *
                      scale;
        auto gap = Geom::Point(Quantity::convert(prefs->getDouble(m + "gapx", 20), _display_unit, "px"),
                               Quantity::convert(prefs->getDouble(m + "gapy", 20), _display_unit, "px")) *
                   scale;

        getRepr()->setAttributeSvgDouble("marginx", margin.x());
        getRepr()->setAttributeSvgDouble("marginy", margin.y());
        getRepr()->setAttributeSvgDouble("gapx", gap.x());
        getRepr()->setAttributeSvgDouble("gapy", gap.y());

        requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
    }
}

static CanvasItemPtr<Linea::CanvasItemGrid> create_view(GridType grid_type, Linea::CanvasItemGroup* canvasgrids) {
    switch (grid_type) {
        case GridType::RECTANGULAR:
            return make_canvasitem<Linea::CanvasItemGridXY>(canvasgrids);
            break;
        case GridType::AXONOMETRIC:
            return make_canvasitem<Linea::CanvasItemGridAxonom>(canvasgrids);
            break;
        case GridType::MODULAR:
            return make_canvasitem<Linea::CanvasItemGridTiles>(canvasgrids);
            break;
        case GridType::PERSPECTIVE:
            return make_canvasitem<Linea::CanvasItemGridPerspective>(canvasgrids);
        default:
            g_assert_not_reached();
            return {};
    }
}

void SPGrid::_recreateViews() {
    // handle change in grid type requiring all views to be recreated as a different type
    for (auto& view : views) {
        view = create_view(_grid_type, view->get_parent());
    }
}

// move views to the grids group matching the current z-order setting
void SPGrid::_syncViewGroups() {
    auto namedview = document->getNamedView();
    if (!namedview) {
        return;
    }
    for (auto& view : views) {
        auto parent = view->get_parent();
        for (auto desktop : namedview->getViewList()) {
            if (!desktop) {
                continue;
            }
            if (parent != desktop->getCanvasGrids() && parent != desktop->getCanvasGridsBelow()) {
                continue;
            }
            auto target = _behind_drawing ? desktop->getCanvasGridsBelow() : desktop->getCanvasGrids();
            if (parent != target) {
                view = create_view(_grid_type, target);
            }
            break;
        }
    }
}

// update internal state on XML change
void SPGrid::modified(unsigned int flags) {
    if (flags & SP_OBJECT_MODIFIED_FLAG) {
        updateRepr();
    }
}

Geom::OptRect SPGrid::getPageRect() const {
    // Build the page rect from the union of all real pages, falling back to the
    // document preferred bounds when no pages are managed by the PageManager.
    Geom::OptRect page_rect;
    if (_cliptopage) {
        if (auto page = document->getPageManager().getSelected()) {
            page_rect = page->getDesktopRect();
        } else {
            for (auto page : document->getPageManager().getPages()) {
                page_rect.unionWith(page->getDesktopRect());
            }
        }
        if (!page_rect) {
            if (auto bounds = document->preferredBounds()) {
                page_rect = *bounds;
            }
        }
    }

    return page_rect;
}

// tell canvas to redraw grid
void SPGrid::update(SPCtx* ctx, unsigned int flags) {
    auto [origin, spacing] = getEffectiveOriginAndSpacing();
    const auto page_rect = getPageRect();
    for (auto& view : views) {
        view->set_visible(_visible && _enabled);
        if (_enabled) {
            view->set_origin(origin);
            view->set_spacing(spacing);
            view->set_major_color(getMajorColor().toRGBA());
            view->set_minor_color(getMinorColor().toRGBA());
            view->set_dotted(_dotted);
            view->set_major_line_interval(_major_line_interval);
            view->set_page_rect(page_rect);

            if (auto perspective = dynamic_cast<Linea::CanvasItemGridPerspective*>(view.get())) {
                perspective->set_perspective(getEffectivePerspective());
            }

            if (auto axonom = dynamic_cast<Linea::CanvasItemGridAxonom*>(view.get())) {
                axonom->set_angle_x(_angle_x.computed);
                axonom->set_angle_z(_angle_z.computed);
                axonom->set_angle_y_vertical(_angle_y_vertical);
            }

            if (auto modular = dynamic_cast<Linea::CanvasItemGridTiles*>(view.get())) {
                const auto scale = document->getDocumentScale();
                // "set_spacing" above sets block size; add gaps:
                auto gap = Geom::Point(_gap_x.computed, _gap_y.computed) * scale;
                auto margin = Geom::Point(_margin_x.computed, _margin_y.computed) * scale;
                modular->set_gap_size(gap);
                modular->set_margin_size(margin);
            }
        }
    }
}

/**
 * creates a new grid canvasitem for the SPDesktop given as parameter. Keeps a link to this canvasitem in the views
 * list.
 */
void SPGrid::show(SPDesktop* desktop) {
    if (!desktop) return;

    // check if there is already a canvasitem on this desktop linking to this grid
    for (auto& view : views) {
        if (desktop->getCanvasGrids() == view->get_parent() || desktop->getCanvasGridsBelow() == view->get_parent()) {
            return;
        }
    }

    // create designated canvasitem for this grid
    auto canvasgrids = _behind_drawing ? desktop->getCanvasGridsBelow() : desktop->getCanvasGrids();
    views.emplace_back(create_view(_grid_type, canvasgrids));

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::hide(const SPDesktop* desktop) {
    if (!desktop) return;

    for (auto it = views.begin(); it != views.end(); ++it) {
        auto view = it->get();
        if (view->get_parent() == desktop->getCanvasGrids() || view->get_parent() == desktop->getCanvasGridsBelow()) {
            views.erase(it);
            break;
        }
    }
}

void SPGrid::scale(const Geom::Scale& scale) {
    setOrigin(getOrigin() * scale);
    setSpacing(getSpacing() * scale);
    if (_grid_type == GridType::PERSPECTIVE) {
        setPerspective(_perspective.transformed(scale));
    }
}

Linea::PerspectiveGrid SPGrid::getEffectivePerspective() const {
    Linea::PerspectiveGrid perspective;
    const auto transform = document->getDocumentScale() * document->getPageManager().getSelectedPageOriginAffine();
    static_cast<Linea::PerspectiveGridDefinition&>(perspective) = _perspective.transformed(transform);
    const auto [origin, spacing] = getEffectiveOriginAndSpacing();
    perspective.origin = origin;
    perspective.spacing = spacing.x() > 0 ? spacing.x() : 40;
    return perspective;
}

void SPGrid::setPerspective(const Linea::PerspectiveGridDefinition& perspective) {
    auto repr = getRepr();
    Linea::SVGOStringStream coordinates;
    for (const auto& point : perspective.vanishing_points) {
        coordinates << point.x() << ' ' << point.y() << ' ';
    }
    repr->setAttribute("perspective-vps", coordinates.str());
    repr->setAttributeInt("perspective-points", perspective.points);
    repr->setAttributeSvgDouble("perspective-angle", Geom::deg_from_rad(perspective.angle));
    repr->setAttributeInt("perspective-density", perspective.angular_divisions);
    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

double SPGrid::getPerspectiveParameter(Linea::PerspectiveGridParameter parameter) const {
    using Parameter = Linea::PerspectiveGridParameter;
    const auto coordinate = static_cast<unsigned>(parameter);
    if (coordinate < 6) {
        const auto point = _perspective.vanishing_points[coordinate / 2] * document->getDocumentScale();
        return point[coordinate % 2];
    }
    switch (parameter) {
        case Parameter::POINTS:
            return _perspective.points;
        case Parameter::HORIZON_ANGLE:
            return Geom::deg_from_rad(_perspective.angle);
        case Parameter::ANGULAR_DIVISIONS:
            return _perspective.angular_divisions;
        default:
            return 0;
    }
}

Linea::Snapper* SPGrid::snapper() {
    if (!_snapper) {
        // lazily create
        _snapper = std::make_unique<Linea::GridSnapper>(this, &document->getNamedView()->snap_manager, 0);
        _snapper->setEnabled(_enabled);
        _snapper->setSnapVisibleOnly(_snap_to_visible_only);
    }
    return _snapper.get();
}

std::pair<Geom::Point, Geom::Point> SPGrid::getEffectiveOriginAndSpacing(int index) const {
    auto origin = getOrigin();
    auto spacing = getSpacing();
    auto pitch = Geom::Point(_spacing_x.computed + _gap_x.computed, _spacing_y.computed + _gap_y.computed);
    if (index >= 0) {
        spacing = pitch;
    }

    // modular grid snapping can be supported by making it look like a series of rectangular grids (up to 4)
    switch (index) {
        case -1: // rectangular grid case
            break;
        case 0: // modular: left/top edge
            origin += Geom::Point(_gap_x.computed, _gap_y.computed) / 2;
            break;
        case 1: // modular: right/bottom edge
            origin += Geom::Point(_gap_x.computed, _gap_y.computed) / 2 +
                      Geom::Point(_spacing_x.computed, _spacing_y.computed);
            break;
        case 2: // modular: left/top with margin
            if (_margin_x.computed || _margin_y.computed) {
                origin += Geom::Point(_gap_x.computed, _gap_y.computed) / 2 -
                          Geom::Point(_margin_x.computed, _margin_y.computed);
            } else {
                spacing = Geom::Point();
            }
            break;
        case 3: // modular: right/bottom with margin
            if (_margin_x.computed || _margin_y.computed) {
                origin += Geom::Point(_gap_x.computed, _gap_y.computed) / 2 +
                          Geom::Point(_spacing_x.computed, _spacing_y.computed) +
                          Geom::Point(_margin_x.computed, _margin_y.computed);
            } else {
                spacing = Geom::Point();
            }
            break;
        default: // end of sequence
            spacing = Geom::Point();
            break;
    }

    constexpr auto MIN_VAL = 0.00001;
    if (spacing.x() < MIN_VAL || spacing.y() < MIN_VAL) {
        // too small a spacing can choke snapping; skip
        spacing = Geom::Point();
    } else {
        const auto scale = document->getDocumentScale();
        origin *= scale;
        spacing *= scale;
    }

    origin *= document->getPageManager().getSelectedPageOriginAffine();

    return {origin, spacing};
}

Linea::Util::NullableString SPGrid::displayName() const {
    switch (_grid_type) {
        case GridType::RECTANGULAR:
            return _("Rectangular Grid");
        case GridType::AXONOMETRIC:
            return _("Axonometric Grid");
        case GridType::MODULAR:
            return _("Modular Grid");
        case GridType::PERSPECTIVE:
            return _("Perspective Grid");
        default:
            g_assert_not_reached();
    }
}

const char* SPGrid::getSVGType() const {
    switch (_grid_type) {
        case GridType::RECTANGULAR:
            return "xygrid";
        case GridType::AXONOMETRIC:
            return "axonomgrid";
        case GridType::MODULAR:
            return "modular";
        case GridType::PERSPECTIVE:
            return "perspective";
        default:
            g_assert_not_reached();
    }
}

void SPGrid::setSVGType(const char* svgtype) {
    auto target_type = readGridType(svgtype);
    if (!target_type || *target_type == _grid_type) {
        return;
    }

    getRepr()->setAttribute("type", svgtype);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

// finds the canvasitem active in the current active view
Linea::CanvasItemGrid* SPGrid::getAssociatedView(const SPDesktop* desktop) {
    for (auto& view : views) {
        if (desktop->getCanvasGrids() == view->get_parent() || desktop->getCanvasGridsBelow() == view->get_parent()) {
            return view.get();
        }
    }
    return nullptr;
}

void SPGrid::setVisible(bool v) {
    getRepr()->setAttributeBoolean("visible", v);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

bool SPGrid::isEnabled() const {
    return _enabled;
}

void SPGrid::setEnabled(bool v) {
    getRepr()->setAttributeBoolean("enabled", v);

    if (_snapper) _snapper->setEnabled(v);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

// returns values in "px"
Geom::Point SPGrid::getOrigin() const {
    if (_grid_type == GridType::PERSPECTIVE) {
        return _perspective.vanishing_points[0];
    }
    return Geom::Point(_origin_x.computed, _origin_y.computed);
}

void SPGrid::setOrigin(const Geom::Point& new_origin) {
    Linea::XML::Node* repr = getRepr();
    repr->setAttributeSvgDouble("originx", new_origin[Geom::X]);
    repr->setAttributeSvgDouble("originy", new_origin[Geom::Y]);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setMajorColor(const Linea::Colors::Color& color) {
    getRepr()->setAttribute("empcolor", color.toString(false));
    getRepr()->setAttributeSvgDouble("empopacity", color.getOpacity());
    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setMinorColor(const Linea::Colors::Color& color) {
    getRepr()->setAttribute("color", color.toString(false));
    getRepr()->setAttributeSvgDouble("opacity", color.getOpacity());
    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

// returns values in "px"
Geom::Point SPGrid::getSpacing() const {
    return Geom::Point(_spacing_x.computed, _spacing_y.computed);
}

void SPGrid::setSpacing(const Geom::Point& spacing) {
    Linea::XML::Node* repr = getRepr();
    repr->setAttributeSvgDouble("spacingx", spacing[Geom::X]);
    repr->setAttributeSvgDouble("spacingy", spacing[Geom::Y]);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setMajorLineInterval(const guint32 interval) {
    getRepr()->setAttributeInt("empspacing", interval);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setDotted(bool v) {
    getRepr()->setAttributeBoolean("dotted", v);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setSnapToVisibleOnly(bool v) {
    getRepr()->setAttributeBoolean("snapvisiblegridlinesonly", v);
    if (_snapper) _snapper->setSnapVisibleOnly(v);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setClipToPage(bool v) {
    getRepr()->setAttributeBoolean("cliptopage", v);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setBehindDrawing(bool v) {
    getRepr()->setAttributeBoolean("behinddrawing", v);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setAngleX(double deg) {
    getRepr()->setAttributeSvgDouble("gridanglex", deg);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setAngleZ(double deg) {
    getRepr()->setAttributeSvgDouble("gridanglez", deg);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPGrid::setAngleYVertical(bool vertical) {
    getRepr()->setAttributeBoolean("angleyvertical", vertical);

    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

Linea::Util::NullableString SPGrid::typeName() const {
    switch (_grid_type) {
        case GridType::RECTANGULAR:
            return "grid-rectangular";
        case GridType::AXONOMETRIC:
            return "grid-axonometric";
        case GridType::MODULAR:
            return "grid-modular";
        case GridType::PERSPECTIVE:
            return "grid-perspective";
        default:
            g_assert_not_reached();
            return "grid";
    }
}

const Linea::Util::Unit* SPGrid::getUnit() const {
    return _display_unit;
}

void SPGrid::setUnit(const Glib::ustring& units) {
    if (units.empty()) return;

    if (auto new_unit = UnitTable::get().getUnit(units)) {
        getRepr()->setAttribute("units", units.c_str());
        _display_unit = new_unit;
        requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
    }
}

void SPGrid::setType(GridType type) {
    if (_grid_type == type) return;

    auto node = getRepr();
    if (type == GridType::PERSPECTIVE) {
        node->setAttribute("type", "perspective");
    } else if (type == GridType::AXONOMETRIC) {
        node->setAttribute("type", "axonomgrid");
    } else if (type == GridType::MODULAR) {
        node->setAttribute("type", "modular");
    } else {
        node->setAttribute("type", "xygrid");
    }

    setPrefValues();
    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}
