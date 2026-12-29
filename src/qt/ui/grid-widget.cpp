// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * GridWidget — per-grid settings row shown in the Grids panel
 */
/*
 * Authors:
 *   Michael Kowalski
 *
 * Copyright (C) 2025 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "grid-widget.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QWidgetAction>
#include <array>
#include <cmath>
#include <glibmm/i18n.h>

#include "alignment-selector.h"
#include "attributes.h"
#include "color-button.h"
#include "document-undo.h"
#include "document.h"
#include "grid-chemistry.h"
#include "number-edit.h"
#include "object/sp-grid.h"
#include "popup-menu.h"
#include "ui_grid-options.h"
#include "ui_grid-widget.h"
#include "unit-tracker.h"
#include "util-string/context-string.h"
#include "util/expression-evaluator.h"
#include "util/units.h"
#include "widget-utils.h"
#include "xml/node.h"

using Linea::Util::Quantity;

namespace Linea::UI {

namespace {

struct GridTypeInfo {
    const char* label;
    GridType type;
    const char* icon;
};

const GridTypeInfo grid_types[] = {
    {NC_("Grid", "Rectangular"), GridType::RECTANGULAR, "grid-rectangular"},
    {NC_("Grid", "Axonometric"), GridType::AXONOMETRIC, "grid-axonometric"},
    {NC_("Grid", "Modular"), GridType::MODULAR, "grid-modular"},
    {NC_("Grid", "Perspective"), GridType::PERSPECTIVE, "grid-perspective"},
};

} // namespace

Linea::XML::Node* GridWidget::repr() {
    return _grid->getRepr();
}

GridWidget::GridWidget(SPGrid* grid, QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::GridWidget>())
    , _grid(grid) {
    _ui->setupUi(this);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    setupWidgets();
    fixColumnToolButtons(this, 2);
    connectSignals();
    update();
}

GridWidget::~GridWidget() = default;

void GridWidget::connectSpin(NumberEdit* spin, SPAttr prop, bool unitless) {
    connect(spin, &NumberEdit::valueChanged, this, [this, spin, prop, unitless](double value) {
        if (_update.pending() || !_grid) return;

        auto value_in_px = value;
        if (!unitless) {
            auto current_unit = _tracker->getActiveUnit();
            if (current_unit) {
                value_in_px = Quantity::convert(value, current_unit, "px");
            }
        }
        Linea::change_grid_dimension(_grid, prop, value_in_px);
    });
}

void GridWidget::setupWidgets() {
    // Populate grid type combo
    for (const auto& gt : grid_types) {
        _ui->gridTypeCombo->addItem(QIcon(":/icons/" + QString(gt.icon)),
                                    QString::fromUtf8(g_dpgettext2(nullptr, "Grid", gt.label)),
                                    static_cast<int>(gt.type));
    }

    const auto perspectiveButtons = std::array{_ui->onePointButton, _ui->twoPointButton, _ui->threePointButton};
    for (int index = 0; index < static_cast<int>(perspectiveButtons.size()); ++index) {
        _ui->perspectiveModeGroup->setId(perspectiveButtons[index], index + 1);
    }
    using Parameter = Linea::PerspectiveGridParameter;
    _perspectiveControls = {
        {_ui->vp1X, Parameter::VP1_X, true},
        {_ui->vp1Y, Parameter::VP1_Y, true},
        {_ui->vp2X, Parameter::VP2_X, true},
        {_ui->vp2Y, Parameter::VP2_Y, true},
        {_ui->vp3X, Parameter::VP3_X, true},
        {_ui->vp3Y, Parameter::VP3_Y, true},
        {_ui->horizonAngle, Parameter::HORIZON_ANGLE, false},
        {_ui->angularDivisions, Parameter::ANGULAR_DIVISIONS, false},
    };
    for (const auto& control : _perspectiveControls) {
        if (control.linear) {
            control.widget->setRange(-1e12, 1e12);
            control.widget->setDecimals(6);
        }
        // control.widget->setSingleStep(1);
    }
    for (auto label : _ui->perspectiveSettings->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly)) {
        label->setProperty("class", "panel-label");
    }

    // --- Unit picker: push button that pops up a menu of units ---
    _tracker = new UnitTracker(Linea::Util::UNIT_TYPE_LINEAR, this);
    _tracker->attachPopup(_ui->unitButton);

    // --- Options popup (snap visible, dotted, clip to page) ---
    _optionsPopup = new PopupMenu(this);
    auto optContent = new QWidget;
    _optionsUi = std::make_unique<Ui::GridOptionsForm>();
    _optionsUi->setupUi(optContent);
    _optionsPopup->setContent(optContent);
    connect(_ui->optionsButton, &QToolButton::clicked, this,
            [this]() { _optionsPopup->showBelowWidget(_ui->optionsButton); });

    // --- Angle popup menu (aspect ratio entry) ---
    auto angleMenu = new QMenu(this);
    auto angleWidget = new QWidget(angleMenu);
    auto angleLayout = new QHBoxLayout(angleWidget);
    angleLayout->setContentsMargins(8, 4, 8, 4);
    _aspectRatioEntry = new QLineEdit(angleWidget);
    _aspectRatioEntry->setPlaceholderText("W : H");
    angleLayout->addWidget(_aspectRatioEntry);
    auto applyAngleBtn = new QPushButton(QString::fromUtf8(_("Set")), angleWidget);
    angleLayout->addWidget(applyAngleBtn);
    auto angleAction = new QWidgetAction(angleMenu);
    angleAction->setDefaultWidget(angleWidget);
    angleMenu->addAction(angleAction);

    connect(_ui->anglePopupButton, &QToolButton::clicked, this, [this, angleMenu]() {
        angleMenu->popup(_ui->anglePopupButton->mapToGlobal(_ui->anglePopupButton->rect().bottomLeft()));
    });

    connect(applyAngleBtn, &QToolButton::clicked, this, [this]() {
        if (!_grid) return;
        try {
            auto text = _aspectRatioEntry->text();
            auto result = Linea::Util::ExpressionEvaluator(text.toUtf8().constData()).evaluate().value;
            if (!std::isfinite(result) || result <= 0) return;
            auto ang = Geom::deg_from_rad(std::atan(1.0 / result));
            if (ang > 0.0 && ang < 90.0) {
                _ui->angleX->setValue(ang);
                _ui->angleZ->setValue(ang);
                if (_grid->document) {
                    Linea::DocumentUndo::done(_grid->document, RC_("Undo", "Change grid dimensions"), "");
                }
            }
        } catch (Linea::Util::EvaluatorException&) {
            // Ignore invalid expressions
            printf("Axonometrix grid angles: Invalid expression\n");
        }
    });

    connect(angleMenu, &QMenu::aboutToShow, this, [this]() {
        if (!_grid) return;
        auto ax = _ui->angleX->value();
        auto az = _ui->angleZ->value();
        if (az == ax) {
            auto ratio = std::tan(Geom::rad_from_deg(ax));
            if (ratio > 0) {
                _aspectRatioEntry->setText(ratio > 1.0 ? QString("1 : %1").arg(ratio)
                                                       : QString("%1 : 1").arg(1.0 / ratio));
            }
        }
    });

    // --- Alignment popup ---
    auto alignMenu = new QMenu(this);
    _alignmentSelector = new AlignmentSelector();
    auto alignAction = new QWidgetAction(alignMenu);
    alignAction->setDefaultWidget(_alignmentSelector);
    alignMenu->addAction(alignAction);

    connect(_ui->alignButton, &QToolButton::clicked, this, [this, alignMenu]() {
        alignMenu->popup(_ui->alignButton->mapToGlobal(_ui->alignButton->rect().bottomLeft()));
    });

    // --- Collect subordinate widgets ---
    _subordinateWidgets = {
        _ui->originX,
        _ui->originY,
        _ui->spacingX,
        _ui->spacingY,
        _ui->gapX,
        _ui->gapY,
        _ui->marginX,
        _ui->marginY,
        _ui->angleX,
        _ui->angleZ,
        _ui->noOfLines,
        _ui->originLabel,
        _ui->spacingLabel,
        _ui->gapLabel,
        _ui->marginLabel,
        _ui->angleLabel,
        _ui->noOfLinesLabel,
        _ui->typeLabel,
        _ui->colorLabel,
        _ui->gridTypeCombo,
        _ui->visibleToggle,
        _ui->colorButton,
        _ui->optionsButton,
        _ui->alignButton,
        _ui->anglePopupButton,
        _ui->unitButton,
        _optionsUi->snapVisibleCheck,
        _optionsUi->dottedCheck,
        _optionsUi->clipToPageCheck,
        _optionsUi->behindDrawingCheck,
        _optionsUi->angleYVerticalCheck,
        _alignmentSelector,
        _ui->perspectiveSettings,
    };
}

void GridWidget::connectSignals() {
    // Grid type dropdown
    connect(_ui->gridTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (_update.pending() || !_grid || index < 0 || index >= _ui->gridTypeCombo->count()) return;
        Linea::change_grid_type(_grid, static_cast<GridType>(_ui->gridTypeCombo->itemData(index).toInt()));
        update();
    });

    connect(_ui->perspectiveModeGroup, &QButtonGroup::idClicked, this, [this](int points) {
        if (_update.pending() || !_grid) return;
        Linea::change_perspective_grid_parameter(_grid, Linea::PerspectiveGridParameter::POINTS, points);
        update();
    });
    for (const auto& control : _perspectiveControls) {
        connect(control.widget, &NumberEdit::valueChanged, this, [this, control](double value) {
            if (_update.pending() || !_grid) return;
            auto unit = _tracker->getActiveUnit();
            if (control.linear && unit) {
                value = Quantity::convert(value, unit, "px");
            }
            Linea::change_perspective_grid_parameter(_grid, control.parameter, value);
        });
    }

    // Delete button — defer deletion so that the resource-changed signal
    // (which rebuilds the panel) doesn't destroy us mid-handler.
    connect(_ui->deleteButton, &QToolButton::clicked, this, [this]() {
        if (!_grid) return;

        auto grid = _grid;
        _grid = nullptr;
        QTimer::singleShot(0, [grid]() {
            if (!grid || !grid->document) return;
            auto doc = grid->document;
            grid->deleteObject();
            Linea::DocumentUndo::done(doc, RC_("Undo", "Remove grid"), "");
        });
    });

    // Enabled switch
    connect(_ui->enabledCheck, &SwitchWidget::toggled, this, [this](bool enabled) {
        if (_update.pending()) return;

        repr()->setAttributeBoolean("enabled", enabled);
        updateSubordinateWidgets(enabled);
        if (_grid && _grid->document) {
            Linea::DocumentUndo::done(_grid->document, RC_("Undo", "Change grid enabled state"), "");
        }
    });

    // Visible toggle
    connect(_ui->visibleToggle, &QPushButton::toggled, this, [this](bool visible) {
        if (_update.pending()) return;

        repr()->setAttributeBoolean("visible", visible);
        if (_grid && _grid->document) {
            Linea::DocumentUndo::done(_grid->document, RC_("Undo", "Change grid visibility"), "");
        }
    });

    // Spin buttons
    connectSpin(_ui->originX, SPAttr::ORIGINX);
    connectSpin(_ui->originY, SPAttr::ORIGINY);
    connectSpin(_ui->spacingX, SPAttr::SPACINGX);
    connectSpin(_ui->spacingY, SPAttr::SPACINGY);
    connectSpin(_ui->angleX, SPAttr::ANGLE_X, true);
    connectSpin(_ui->angleZ, SPAttr::ANGLE_Z, true);
    connectSpin(_ui->noOfLines, SPAttr::MAJOR_LINE_INTERVAL, true);
    connectSpin(_ui->gapX, SPAttr::GAP_X);
    connectSpin(_ui->gapY, SPAttr::GAP_Y);
    connectSpin(_ui->marginX, SPAttr::MARGIN_X);
    connectSpin(_ui->marginY, SPAttr::MARGIN_Y);

    // Color button
    _ui->colorButton->setTitle(tr("Grid lines"));
    connect(_ui->colorButton, &ColorPicker::colorChanged, this, [this](const Linea::Colors::Color& inkColor) {
        if (!_grid) return;

        repr()->setAttribute("empcolor", inkColor.toString(false).c_str());
        repr()->setAttributeCssDouble("empopacity", inkColor.getOpacity());

        auto colorWithOpacity = inkColor;
        colorWithOpacity.addOpacity(0.5);
        repr()->setAttribute("color", colorWithOpacity.toString(false).c_str());
        repr()->setAttributeCssDouble("opacity", colorWithOpacity.getOpacity());

        if (_grid->document) {
            Linea::DocumentUndo::done(_grid->document, RC_("Undo", "Change grid color"), "");
        }
        update();
    });

    // Options checkboxes
    auto connectCheck = [this](QCheckBox* check, const char* attr, Linea::Util::Internal::ContextString undoLabel) {
        connect(check, &QCheckBox::toggled, this, [this, attr, undoLabel](bool active) {
            if (_update.pending()) return;
            repr()->setAttributeBoolean(attr, active);
            if (_grid && _grid->document) {
                Linea::DocumentUndo::done(_grid->document, undoLabel, "");
            }
        });
    };

    connectCheck(_optionsUi->snapVisibleCheck, "snapvisiblegridlinesonly", RC_("Undo", "Change grid snap settings"));
    connectCheck(_optionsUi->dottedCheck, "dotted", RC_("Undo", "Change grid dotted setting"));
    connectCheck(_optionsUi->clipToPageCheck, "cliptopage", RC_("Undo", "Change grid clip-to-page setting"));
    connectCheck(_optionsUi->behindDrawingCheck, "behinddrawing", RC_("Undo", "Change grid z-order"));
    connectCheck(_optionsUi->angleYVerticalCheck, "angleyvertical", RC_("Undo", "Change grid Y-axis mode"));

    connect(_optionsUi->swapAxesButton, &QToolButton::clicked, this, [this]() {
        _optionsPopup->hide();
        if (_update.pending() || !_grid) return;

        auto cur_angle_x = _grid->getAngleX();
        auto cur_angle_z = _grid->getAngleZ();
        auto new_angle_x = 90 - cur_angle_x;
        auto new_angle_z = 90 - cur_angle_z;
        auto y_vertical = _grid->isAngleYVertical();
        auto y_spacing = _grid->getSpacing()[Geom::Y];

        auto rad_x = Geom::rad_from_deg(new_angle_x);
        auto rad_z = Geom::rad_from_deg(new_angle_z);

        auto b = y_spacing * sin(rad_x) / sin(rad_x + rad_z);
        auto diag_size = 2.0 * sqrt(y_spacing * y_spacing / 4.0 + b * b - y_spacing * b * cos(rad_z));

        _grid->setAngleYVertical(!y_vertical);
        _grid->setAngleX(new_angle_x);
        _grid->setAngleZ(new_angle_z);
        _grid->setSpacing(Geom::Point(diag_size, diag_size));

        if (_grid->document) {
            Linea::DocumentUndo::done(_grid->document, RC_("Undo", "Swap grid axes"), "");
        }
        update();
    });

    // Alignment selector
    connect(_alignmentSelector, &AlignmentSelector::alignmentClicked, this, [this](int align) {
        if (_update.pending() || !_grid) return;

        auto dimensions = _grid->document->getDimensions();
        dimensions[Geom::X] *= align % 3 * 0.5;
        dimensions[Geom::Y] *= align / 3 * 0.5;
        dimensions *= _grid->document->doc2dt();
        dimensions *= _grid->document->getDocumentScale().inverse();
        _grid->setOrigin(dimensions);
        update();
    });

    // Unit changes — update() re-reads all values from the grid with proper conversion
    connect(_tracker, &UnitTracker::unitChanged, this, [this](const Linea::Util::Unit* unit) {
        if (_update.pending()) return;
        if (_grid && unit) {
            Linea::change_grid_unit(_grid, unit);
            update();
        }
        updateSpinUnits();
    });
    {
        auto block = _update.block();
        _tracker->setActiveUnit(_grid->getUnit());
        updateSpinUnits();
    }

    watchGrid();
}

void GridWidget::watchGrid() {
    _modifiedSignal = _grid->connectModified([this](const SPObject*, unsigned) {
        if (!_update.pending()) {
            _modifiedSignal.block();
            update();
            _modifiedSignal.unblock();
        }
    });
}

void GridWidget::setGrid(SPGrid* grid) {
    if (!grid) return;

    _grid = grid;
    watchGrid();
    update();
}

void GridWidget::update() {
    if (!_grid) return;

    auto block = _update.block();

    // Set the active unit from the grid
    _tracker->setActiveUnit(_grid->getUnit());
    // Sync spin-box suffixes to the tracker's unit; the unitChanged handler
    // is blocked by _update above, so updateSpinUnits() won't run otherwise.
    updateSpinUnits();

    const auto modular = _grid->getType() == GridType::MODULAR;
    const auto axonometric = _grid->getType() == GridType::AXONOMETRIC;
    const auto rectangular = _grid->getType() == GridType::RECTANGULAR;
    const auto perspective = _grid->getType() == GridType::PERSPECTIVE;
    const auto points = _grid->getPerspective().points;
    _ui->perspectiveSettings->setVisible(perspective);
    const auto move_next_to = [](QGridLayout* layout, QWidget* anchor, QWidget* widget) {
        const int index = layout->indexOf(anchor);
        if (index < 0) return;
        int row, column, row_span, column_span;
        layout->getItemPosition(index, &row, &column, &row_span, &column_span);
        layout->addWidget(widget, row, column + column_span);
    };
    move_next_to(perspective ? _ui->perspectiveLayout : _ui->mainGrid, perspective ? _ui->vp1Y : _ui->spacingY,
                 _ui->unitButton);
    const auto set_colspan = [](QGridLayout* layout, QWidget* widget, int colspan) {
        const int index = layout->indexOf(widget);
        if (index < 0) return;
        int row, column, row_span, column_span;
        layout->getItemPosition(index, &row, &column, &row_span, &column_span);
        layout->addWidget(widget, row, column, row_span, colspan);
    };
    _ui->perspectiveModeGroup->button(points)->setChecked(true);
    for (const auto& control : _perspectiveControls) {
        const auto value = _grid->getPerspectiveParameter(control.parameter);
        if (control.linear) {
            setSpinValue(control.widget, value);
        } else {
            control.widget->setValue(value);
        }
    }
    for (auto widget : std::initializer_list<QWidget*>{_ui->vp2Label, _ui->vp2X, _ui->vp2Y}) {
        widget->setVisible(points >= 2);
    }
    for (auto widget : std::initializer_list<QWidget*>{_ui->vp3Label, _ui->vp3X, _ui->vp3Y}) {
        widget->setVisible(points == 3);
    }
    _ui->horizonAngleLabel->setVisible(points == 1);
    _ui->horizonAngle->setVisible(points == 1);

    // Grid type dropdown
    {
        QSignalBlocker blocker(_ui->gridTypeCombo);
        _ui->gridTypeCombo->setCurrentIndex(_ui->gridTypeCombo->findData(static_cast<int>(_grid->getType())));
    }

    // Origin (getOrigin returns px; setSpinValue converts px → display unit)
    const auto dimensions = Linea::grid_dimensions_in_px(_grid);
    auto origin = dimensions.origin;
    setSpinValue(_ui->originX, origin[Geom::X]);
    setSpinValue(_ui->originY, origin[Geom::Y]);

    // Spacing (getSpacing returns px; setSpinValue converts px → display unit)
    auto spacing = dimensions.spacing;
    setSpinValue(_ui->spacingX, spacing[Geom::X]);
    setSpinValue(_ui->spacingY, spacing[Geom::Y]);

    // Spacing label depends on grid type
    _ui->spacingLabel->setText(QString::fromUtf8(perspective ? _("Parallel spacing")
                                                 : modular   ? _("Block size")
                                                             : _("Spacing")));
    _ui->spacingX->setLabel(perspective ? "" : modular ? "W" : "X");
    _ui->spacingX->setToolTip(QString::fromUtf8(perspective ? _("Distance between parallel reference lines")
                                                : modular   ? _("Width of grid modules")
                                                            : _("Distance between vertical grid lines")));
    _ui->spacingY->setLabel(modular ? "H" : "Y");
    _ui->spacingY->setToolTip(
        QString::fromUtf8(modular ? _("Height of grid modules") : _("Distance between horizontal grid lines")));

    // Visibility based on grid type
    _ui->angleX->setVisible(axonometric);
    _ui->angleZ->setVisible(axonometric);
    _ui->angleLabel->setVisible(axonometric);
    _ui->anglePopupButton->setVisible(axonometric);
    _optionsUi->angleYVerticalCheck->setVisible(axonometric);
    _optionsUi->swapAxesSeparator->setVisible(axonometric);
    _optionsUi->swapAxesButton->setVisible(axonometric);

    if (axonometric) {
        _ui->angleX->setValue(_grid->getAngleX());
        _ui->angleZ->setValue(_grid->getAngleZ());
        QSignalBlocker blocker(_optionsUi->angleYVerticalCheck);
        _optionsUi->angleYVerticalCheck->setChecked(_grid->isAngleYVertical());
    }

    _ui->gapX->setVisible(modular);
    _ui->gapY->setVisible(modular);
    _ui->gapLabel->setVisible(modular);
    _ui->marginX->setVisible(modular);
    _ui->marginY->setVisible(modular);
    _ui->marginLabel->setVisible(modular);

    if (modular) {
        auto gap = dimensions.gap;
        auto margin = dimensions.margin;

        // Set limits based on other values
        auto to_display = [this](double v_px) {
            auto current_unit = _tracker->getActiveUnit();
            return current_unit ? Quantity::convert(v_px, "px", current_unit) : v_px;
        };
        _ui->gapX->setRange(to_display(-spacing.x() / 2.0), 1000000);
        _ui->gapY->setRange(to_display(-spacing.y() / 2.0), 1000000);
        _ui->marginX->setRange(to_display(-spacing.x() / 2.0), to_display(gap.x() / 2.0));
        _ui->marginY->setRange(to_display(-spacing.y() / 2.0), to_display(gap.y() / 2.0));
        setSpinValue(_ui->gapX, gap.x());
        setSpinValue(_ui->gapY, gap.y());
        setSpinValue(_ui->marginX, margin.x());
        setSpinValue(_ui->marginY, margin.y());
    }

    // Color button — update swatch
    _ui->colorButton->setColor(_grid->getMajorColor());

    _ui->noOfLines->setVisible(!modular);
    _ui->noOfLinesLabel->setVisible(!modular);
    _ui->noOfLines->setValue(_grid->getMajorLineInterval());

    // Switches
    {
        QSignalBlocker b1(_ui->enabledCheck);
        _ui->enabledCheck->setChecked(_grid->isEnabled());
    }
    {
        QSignalBlocker b2(_ui->visibleToggle);
        _ui->visibleToggle->setChecked(_grid->isVisible());
    }
    {
        QSignalBlocker b3(_optionsUi->dottedCheck);
        _optionsUi->dottedCheck->setChecked(_grid->isDotted());
    }
    {
        QSignalBlocker b4(_optionsUi->snapVisibleCheck);
        _optionsUi->snapVisibleCheck->setChecked(_grid->getSnapToVisibleOnly());
    }
    {
        QSignalBlocker b5(_optionsUi->clipToPageCheck);
        _optionsUi->clipToPageCheck->setChecked(_grid->isClipToPage());
    }
    {
        QSignalBlocker b6(_optionsUi->behindDrawingCheck);
        _optionsUi->behindDrawingCheck->setChecked(_grid->getBehindDrawing());
    }

    // Dotted checkbox only relevant for rectangular
    _optionsUi->dottedCheck->setVisible(rectangular);

    // Spacing X hidden for axonometric
    _ui->spacingLabel->setVisible(!perspective || points < 3);
    _ui->spacingX->setVisible(!axonometric && (!perspective || points < 3));
    _ui->spacingY->setVisible(!perspective);
    set_colspan(_ui->mainGrid, _ui->spacingX, perspective ? 2 : 1);
    for (auto widget :
         std::initializer_list<QWidget*>{_ui->originLabel, _ui->originX, _ui->originY, _ui->alignButton}) {
        widget->setVisible(!perspective);
    }

    updateSubordinateWidgets(_grid->isEnabled());

    // ID label
    auto id = _grid->getId();
    _ui->idLabel->setText(QString::fromUtf8(id ? id.data() : "-"));
    _ui->idLabel->setToolTip(QString::fromUtf8(id ? id.data() : "-"));
}

void GridWidget::updateSubordinateWidgets(bool enabled) {
    for (auto widget : _subordinateWidgets) {
        widget->setEnabled(enabled);
    }
}

void GridWidget::updateSpinUnits() {
    auto unit = _tracker->getActiveUnit();
    if (!unit) return;

    auto abbr = QString(" %1").arg(QString::fromStdString(unit->abbr.raw()));
    _ui->spacingX->setSuffix(abbr);
    _ui->spacingY->setSuffix(abbr);
    _ui->gapX->setSuffix(abbr);
    _ui->gapY->setSuffix(abbr);
    _ui->marginX->setSuffix(abbr);
    _ui->marginY->setSuffix(abbr);
    _ui->originX->setSuffix(abbr);
    _ui->originY->setSuffix(abbr);
    for (const auto& control : _perspectiveControls) {
        if (control.linear) {
            control.widget->setSuffix(abbr);
        }
    }
}

void GridWidget::setSpinValue(NumberEdit* spin, double value_px) {
    auto current_unit = _tracker->getActiveUnit();
    if (current_unit) {
        double value_display = Quantity::convert(value_px, "px", current_unit);
        spin->setValue(value_display);
    } else {
        spin->setValue(value_px);
    }
}

} // namespace Linea::UI
