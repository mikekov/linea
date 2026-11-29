// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * RectangleWidget implementation.
 *
 *//*
 * Authors:
 *   see git history
 *
 * Copyright (C) 2025 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "rectangle-widget.h"

#include <QMenu>
#include <QToolButton>

#include "ui_rectangle-widget.h"
#include "props/binder.h"

#include "document-undo.h"
#include "live_effects/effect.h"
#include "object/sp-lpe-item.h"
#include "object/sp-rect.h"
#include "util/cast.h"
#include "util-string/context-string.h"
#include "widget-utils.h"

namespace Linea::UI {

RectangleWidget::RectangleWidget(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::RectangleWidget>()) {
    _ui->setupUi(this);
    fixColumnToolButtons(this);

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

RectangleWidget::~RectangleWidget() = default;

void RectangleWidget::bind(Props::Binder& binder) {
    binder.bind(Props::rect_rx, _ui->rxEdit);
    binder.bind(Props::rect_ry, _ui->ryEdit);

    auto editor = binder.editor();

    // Corners menu: sharp removes the Corners LPE and zeroes both radii;
    // independent applies the LPE to every selected rect lacking it.
    auto menu = new QMenu(this);
    auto sharpAction = menu->addAction(
        QIcon(":/icons/rectangle-make-corners-sharp"), tr("Make corners sharp"));
    connect(sharpAction, &QAction::triggered, this, [editor] {
        if (auto desktop = editor->desktop()) {
            for (auto item : desktop->getSelection()->items()) {
                auto lpeitem = cast<SPLPEItem>(item);
                if (!lpeitem) continue;
                if (auto lpe = lpeitem->getFirstPathEffectOfType(Inkscape::LivePathEffect::FILLET_CHAMFER)) {
                    lpeitem->removePathEffect(lpe, false);
                }
            }
        }
        editor->set(Props::rect_rx, 0.0);
        editor->set(Props::rect_ry, 0.0);
    });
    auto roundedAction = menu->addAction(
        QIcon(":/icons/rectangle-make-corners-round"), tr("Make corners independent"));
    connect(roundedAction, &QAction::triggered, this, [editor] {
        auto desktop = editor->desktop();
        if (!desktop) return;
        auto doc = desktop->getDocument();
        for (auto item : desktop->getSelection()->items()) {
            auto lpeitem = cast<SPLPEItem>(item);
            if (!lpeitem || lpeitem->hasPathEffectOfType(Inkscape::LivePathEffect::FILLET_CHAMFER)) {
                continue;
            }

            // Carry the rect's rx/ry rounding into the effect's radius so
            // the corners stay as they were; the SVG attrs are then zeroed
            // so the LPE owns them. rx and ry fall back to each other when
            // unset; the LPE fillet is circular, so rx != ry keeps the
            // smaller radius.
            double radius = 0;
            auto rect = cast<SPRect>(item);
            if (rect) {
                double rx = rect->rx ? rect->rx.computed : rect->ry.computed;
                double ry = rect->ry ? rect->ry.computed : rect->rx.computed;
                radius = std::min(rx, ry);
            }
            Inkscape::LivePathEffect::Effect::createAndApply(
                Inkscape::LivePathEffect::FILLET_CHAMFER, doc, item);
            if (auto lpe = lpeitem->getCurrentLPE()) {
                Inkscape::SVGOStringStream os;
                os << radius;
                lpe->getRepr()->setAttribute("radius", os.str());
                lpe->getRepr()->setAttribute("method", "arc");
                lpe->getRepr()->setAttribute("use_knot_distance", "false");
            }
            if (rect) {
                rect->setRx(true, 0);
                rect->setRy(true, 0);
            }
        }
        Inkscape::DocumentUndo::done(doc, RC_("Undo", "Make corners independent"), "");
    });
    _ui->cornersMenuButton->setMenu(menu);

    // Sharp is enabled only when corners are currently rounded.
    binder.bindField(Props::Field::rect_round_corners, [sharpAction](const Props::SelectionState& s) {
        auto& rounded = s.element.rect_round_corners;
        sharpAction->setEnabled(rounded.is_mixed() || (rounded.is_single() && rounded.value()));
    });

    // Shown when the selection consists solely of rectangles.
    binder.visibleWhen(this, Props::Cond::allOf<&Props::Counts::rectangles>);
}

} // namespace Linea::UI
