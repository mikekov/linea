// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * PathOperationsPopup implementation.
 */

#include "path-operations-popup.h"

#include <QToolButton>
#include <2geom/path-intersection.h>

#include "helper/geom-pathstroke.h"
#include "object/sp-flowtext.h"
#include "object/sp-lpe-item.h"
#include "object/sp-path.h"
#include "object/sp-shape.h"
#include "object/sp-text.h"
#include "path/path-boolop.h"
#include "path/path-util.h"
#include "selection.h"
#include "style.h"
#include "ui_path-operations-popup.h"

namespace Linea::UI {

PathOperationsPopup::PathOperationsPopup(QWidget* parent)
    : OperationsPopup(parent)
    , _ui(std::make_unique<Ui::PathOperationsPopup>()) {
    _ui->setupUi(this);
    initTiles();
}

PathOperationsPopup::~PathOperationsPopup() = default;

// Note: It would be better to have actions update themselves based on the selection,
// but efficient update mechanism is not yet in place.
// This function is called once before popup is opened.
void PathOperationsPopup::updateButtons(Inkscape::Selection* sel) {
    struct Curved {
        SPItem* item;
        Geom::PathVector curve; // item-local space
        FillRule fillRule;
    };

    const auto items = sel ? sel->items_vector() : std::vector<SPItem*>{};

    int curvedItems = 0;               // items yielding a usable curve
    bool allBoolable = !items.empty(); // _pathBoolOp bails on ANY non-shape/text item
    bool singleIsPath = false;         // when curvedItems == 1: it is a plain SPPath
    int singleSubpaths = 0;            // when curvedItems == 1: its subpath count
    bool anyNonPath = false;           // a curved item that isn't a plain SPPath
    bool anyPath = false;              // an SPPath item (any subpath count)
    bool anyStroke = false, anyMarkers = false, anyLpe = false;
    bool anyText = false, anyConnector = false;
    std::vector<SPPath*> multiPaths; // SPPaths with >= 2 subpaths
    std::vector<Curved> curved;

    for (auto item : items) {
        if (!is<SPShape>(item) && !is<SPText>(item) && !is<SPFlowtext>(item)) {
            allBoolable = false;
        }
        auto curve = curve_for_item(item);
        if (!curve || curve->empty()) continue;
        if (++curvedItems == 1) {
            singleIsPath = is<SPPath>(item);
            singleSubpaths = static_cast<int>(curve->size());
        }
        if (auto path = cast<SPPath>(item)) {
            anyPath = true;
            if (curve->size() >= 2) multiPaths.push_back(path);
        } else {
            anyNonPath = true;
        }
        if (is<SPText>(item) || is<SPFlowtext>(item)) {
            anyText = true;
        }
        if (item->getAttribute("inkscape:connector-type")) {
            anyConnector = true;
        }
        if (auto lpeItem = cast<SPLPEItem>(item); lpeItem && lpeItem->hasPathEffect()) {
            anyLpe = true;
        }
        if (auto shape = cast<SPShape>(item); shape && shape->hasMarkers()) {
            anyMarkers = true;
        }
        if (item->style && !item->style->stroke.isNone() && item->style->stroke_width.computed > Geom::EPSILON) {
            anyStroke = true;
        }
        curved.push_back({item, std::move(*curve), to_livarot(item->style->fill_rule.computed)});
    }
    const bool boolable = allBoolable && curvedItems == items.size();

    // Everything below is lazy — only computed when a tile needs it.

    // Doc-space copies of the curves — built only when a geometric check
    // actually runs, so a large selection that never reaches those tiles
    // never pays for the copies.
    std::vector<Geom::PathVector> docPv;
    auto docCurveOf = [&](size_t i) -> const Geom::PathVector& {
        if (docPv.empty() && !curved.empty()) {
            docPv.reserve(curved.size());
            for (const auto& c : curved)
                docPv.push_back(c.curve * c.item->i2doc_affine());
        }
        return docPv[i];
    };

    // Whether any two subpaths' fills interact — items that don't touch
    // can't change each other, so geometric ops whose output depends on
    // interaction would reproduce the input. Item bounding boxes gate the
    // pair work before any per-subpath crossing tests.
    bool interactChecked = false, interact = false;
    auto anyInteraction = [&]() {
        if (interactChecked) return interact;
        interactChecked = true;
        const size_t n = curved.size();
        std::vector<Geom::OptRect> itemBox(n);
        for (size_t i = 0; i < n; ++i)
            itemBox[i] = docCurveOf(i).boundsFast();

        auto inside = [](const Geom::Path& fill, FillRule rule, const Geom::Point& pt) {
            const int w = fill.winding(pt);
            return rule == fill_oddEven ? (w % 2) != 0 : w != 0;
        };
        auto interacts = [&](const Geom::Path& a, FillRule ra, const Geom::Path& b, FillRule rb, bool nestedCounts) {
            const auto ba = a.boundsFast(), bb = b.boundsFast();
            if (!ba || !bb || !ba->intersects(*bb)) return false;
            if (!Geom::crossings(a, b).empty()) return true;
            return nestedCounts && (inside(a, ra, b.initialPoint()) || inside(b, rb, a.initialPoint()));
        };

        for (size_t i = 0; i < n && !interact; ++i) {
            const auto& pvA = docCurveOf(i);
            for (size_t j = 0; j < i; ++j) {
                if (!itemBox[i] || !itemBox[j] || !itemBox[i]->intersects(*itemBox[j])) continue;
                for (const auto& pa : pvA)
                    for (const auto& pb : docCurveOf(j))
                        if (interacts(pa, curved[i].fillRule, pb, curved[j].fillRule, true)) {
                            interact = true;
                            break;
                        }
                if (interact) break;
            }
            // self-overlapping subpaths of one compound item — pure nesting
            // (a hole) creates no new geometry, only crossings do
            if (!interact && pvA.size() >= 2) {
                for (size_t a = 0; a < pvA.size() && !interact; ++a)
                    for (size_t b = 0; b < a; ++b)
                        if (interacts(pvA[a], curved[i].fillRule, pvA[b], curved[i].fillRule, false)) {
                            interact = true;
                            break;
                        }
            }
        }
        return interact;
    };

    // Runs the same intersection fold the op runs — the result (and hence
    // the op's whole effect) is empty unless every item shares a region.
    // The common bounding box is checked first: when it's empty the fold
    // is skipped entirely — the usual disjoint case costs zero boolops.
    bool intersChecked = false, intersNonEmpty = false;
    auto intersectionNonEmpty = [&]() {
        if (intersChecked) return intersNonEmpty;
        intersChecked = true;
        Geom::OptRect common;
        for (size_t i = 0; i < curved.size(); ++i) {
            const auto b = docCurveOf(i).boundsFast();
            if (!b || !(common = common ? Geom::intersect(*common, *b) : b) || common->area() <= 0) {
                return intersNonEmpty;
            }
        }
        auto result = docCurveOf(0);
        auto resultRule = curved[0].fillRule;
        for (size_t i = 1; i < curved.size() && !result.empty(); ++i) {
            result = sp_pathvector_boolop(result, docCurveOf(i), bool_op_inters, resultRule, curved[i].fillRule);
            resultRule = fill_nonZero; // boolop output is a plain region
        }
        intersNonEmpty = !result.empty();
        return intersNonEmpty;
    };

    // Same fill-rule decomposition the op itself runs — split pays off
    // only when a selected path holds more than one visual component.
    // Cheap gate first: two subpaths whose bounds can't contain each other
    // are already separate components, so the livarot run is skipped.
    bool splitChecked = false, splitApplies = false;
    auto splitsIntoComponents = [&]() {
        if (!splitChecked) {
            splitChecked = true;
            for (auto path : multiPaths) {
                auto curve = curve_for_item(path);
                if (!curve) continue;
                std::vector<Geom::OptRect> bbs;
                bbs.reserve(curve->size());
                for (const auto& p : *curve)
                    bbs.push_back(p.boundsFast());
                bool separate = false;
                for (size_t i = 1; i < bbs.size() && !separate; ++i) {
                    for (size_t j = 0; j < i; ++j) {
                        if (bbs[i] && bbs[j] && !bbs[i]->contains(*bbs[j]) && !bbs[j]->contains(*bbs[i])) {
                            separate = true;
                            break;
                        }
                    }
                }
                splitApplies = separate || Inkscape::split_non_intersecting_paths(
                                               std::move(*curve), to_livarot(path->style->fill_rule.computed))
                                                   .size() >= 2;
                if (splitApplies) break;
            }
        }
        return splitApplies;
    };

    for (auto button : findChildren<QToolButton*>()) {
        const auto name = button->property("actionName").toString();
        bool enabled = false;
        if (name == "path-union") {
            // merges items (or, on a lone item, its own subpaths); a single
            // single-subpath path unions into itself
            enabled = boolable && (items.size() >= 2 || !singleIsPath || singleSubpaths >= 2);
        } else if (name == "path-difference" || name == "path-exclusion" || name == "path-division" ||
                   name == "path-cut") {
            // binary boolean ops — any non-shape/text item makes the op
            // bail; disjoint operands still change the document (top
            // operand is deleted and the bottom rewritten)
            enabled = boolable && items.size() >= 2;
        } else if (name == "path-intersection") {
            // additionally produces an empty result — and errors out —
            // unless all items share a common filled region
            enabled = boolable && items.size() >= 2 && intersectionNonEmpty();
        } else if (name == "path-combine") {
            // merges the items into one path; a lone plain path combines
            // into an identical path
            enabled = curvedItems >= 2 || (curvedItems == 1 && !singleIsPath);
        } else if (name == "path-break-apart") {
            // only SPPath items are processed, and a single-subpath path
            // yields itself back
            enabled = !multiPaths.empty();
        } else if (name == "path-split") {
            // same SPPath-only processing, but each path also has to hold
            // more than one fill-rule component — nested subpaths stay
            // attached to their parent and reproduce the input
            enabled = splitsIntoComponents();
        } else if (name == "path-fracture") {
            // disjoint items decompose into pieces identical to the input;
            // converting shapes to paths or baking LPEs still counts
            enabled = curvedItems >= 1 && (anyNonPath || anyLpe || anyInteraction());
        } else if (name == "path-flatten") {
            // same, plus outlining strokes/markers changes items regardless
            // of whether they overlap
            enabled = curvedItems >= 1 && (anyNonPath || anyLpe || anyStroke || anyMarkers || anyInteraction());
        } else if (name == "object-to-path") {
            // plain paths pass through untouched; only shape conversion,
            // LPE removal and connector stripping still modify items
            enabled = anyNonPath || anyLpe || anyConnector;
        } else if (name == "object-stroke-to-path") {
            // produces output only with a stroke or markers to outline —
            // text and LPE items take the flatten path instead
            enabled = anyStroke || anyMarkers || anyText || anyLpe;
        } else if (name == "path-simplify") {
            // only SPPath items are processed
            enabled = anyPath;
        } else {
            enabled = curvedItems >= 1;
        }
        button->setEnabled(enabled);
    }
}

} // namespace Linea::UI
