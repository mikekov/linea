// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * AppearancePanel — combined fill, stroke, opacity and blend mode editor
 */

#include "style-panel.h"

#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QMenu>
#include <QMouseEvent>
#include <QSizePolicy>
#include <QStackedWidget>

#include "color-picker-panel.h"
#include "color-preview.h"
#include "colors/utils.h"
#include "document-undo.h"
#include "document.h"
#include "expander.h"
#include "icon-combobox.h"
#include "icon-widget.h"
#include "number-edit.h"
#include "object/sp-gradient.h"
#include "object/sp-item.h"
#include "object/sp-namedview.h"
#include "object/sp-radial-gradient.h"
#include "object/sp-stop.h"
#include "paint-selector.h"
#include "paint-selector-bind.h"
#include "pattern-manager.h"
#include "popup-menu.h"
#include "props/binder.h"
#include "props/property-def.h"
#include "spin-scale.h"
#include "stroke-options.h"
#include "style.h"
#include "ui/widget/paint-enums.h"
#include "ui_style-panel.h"
#include "unit-tracker.h"
#include "util-string/context-string.h"
#include "util/expression-evaluator.h"
#include "util/paint-item-ops.h"
#include "util/style-utils.h"
#include "util/units.h"
#include "widget-utils.h"

using Inkscape::Colors::Color;
using Inkscape::UI::Widget::PaintMode;
using Inkscape::Util::Quantity;
using Linea::Util::new_css_attr;
using Linea::Util::PaintEditDelegate;

namespace Linea::UI {

// --- PaintButton (paint preview button) ---

class StylePanel::PaintButton : public QPushButton {
public:
    PaintButton(QWidget* parent = nullptr);

    void setPreview(const Linea::mixed_property<Linea::PaintProp>& paint, const Linea::mixed_property<double>& opacity);

    void setFlatColor(const Color& color);

private:
    ColorPreview* _colorPreview = nullptr;
    IconWidget* _paintIcon = nullptr;
    QStackedWidget* _previewStack = nullptr;
    QWidget* _colorPage = nullptr;
};

StylePanel::PaintButton::PaintButton(QWidget* parent)
    : QPushButton(parent) {
    _colorPreview = new ColorPreview(this, 0x808080ff);
    _colorPreview->setStyle(ColorPreview::Simple);
    _colorPreview->setFrame(true);
    _colorPreview->setBorderRadius(0);
    _colorPreview->setCheckerboardTileSize(4);
    _colorPreview->setMinimumSize(16, 12);
    _colorPreview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    _previewStack = new QStackedWidget(this);

    _colorPage = new QWidget(_previewStack);
    auto colorLayout = new QHBoxLayout(_colorPage);
    colorLayout->setContentsMargins(5, 5, 5, 5);
    colorLayout->addWidget(_colorPreview);
    _previewStack->addWidget(_colorPage);
    _colorPage->setMinimumSize(26, 22);

    _paintIcon = new IconWidget(_previewStack);
    _paintIcon->setIconSize(QSize(16, 16));
    _previewStack->addWidget(_paintIcon);

    auto layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(_previewStack);
    setLayout(layout);
}

void StylePanel::PaintButton::setFlatColor(const Color& color) {
    _previewStack->setCurrentWidget(_colorPage);
    _colorPreview->setVisible(true);
    _colorPreview->setGradient({});
    _colorPreview->setRgba32(color.toRGBA());
    _colorPreview->setIndicator(ColorPreview::None);
}

void StylePanel::PaintButton::setPreview(const Linea::mixed_property<Linea::PaintProp>& paint,
                                         const Linea::mixed_property<double>& opacity) {
    Q_UNUSED(opacity)

    _previewStack->setCurrentWidget(_colorPage);

    if (paint.is_mixed()) {
        _colorPreview->setVisible(true);
        _colorPreview->setGradient({});
        _colorPreview->setImage({});
        _colorPreview->setIndicator(ColorPreview::MixedContent);
        return;
    }

    _colorPreview->setVisible(false);
    auto& p = paint.value();

    if (p.mode == PaintMode::None) return;

    if (p.mode == PaintMode::Derived) {
        const auto icon_name = get_paint_mode_icon(PaintMode::Derived);
        _paintIcon->setIcon(QIcon(":/icons/" + icon_name));
        _previewStack->setCurrentWidget(_paintIcon);
        return;
    }

    _colorPreview->setVisible(true);

    if (p.mode == PaintMode::Solid && p.color) {
        _colorPreview->setGradient({});
        _colorPreview->setRgba32(p.color->toRGBA());
        _colorPreview->setIndicator(ColorPreview::None);
    } else if (p.mode == PaintMode::CssSwatch && p.color) {
        _colorPreview->setGradient({});
        _colorPreview->setRgba32(p.color->toRGBA());
        _colorPreview->setIndicator(ColorPreview::Swatch);
    } else if (p.mode == PaintMode::LegacySwatch && p.server) {
        // Swatch: single flat color from the first stop
        auto swatch = cast<SPGradient>(p.server);
        Colors::Color color = Colors::Color::transparent();
        if (swatch) {
            if (auto vect = swatch->getVector()) {
                if (auto stop = vect->getFirstStop()) {
                    color = stop->getColor();
                }
            }
        }
        _colorPreview->setGradient({});
        _colorPreview->setRgba32(color.toRGBA());
        _colorPreview->setIndicator(ColorPreview::Swatch);
    } else if (p.mode == PaintMode::Gradient && p.server) {
        auto grad = cast<SPGradient>(p.server);
        std::vector<ColorPreview::GradientStop> stops;
        if (grad) {
            grad->ensureVector();
            for (auto& stop : grad->vector.stops) {
                if (stop.color.has_value()) {
                    double a = 1.0;
                    auto c = stop.color->toRGBA(a);
                    stops.push_back(
                        {stop.offset, SP_RGBA32_R_F(c), SP_RGBA32_G_F(c), SP_RGBA32_B_F(c), SP_RGBA32_A_F(c)});
                }
            }
        }
        _colorPreview->setGradient(std::move(stops));
        _colorPreview->setIndicator(is<SPRadialGradient>(p.server) ? ColorPreview::RadialGradient
                                                                   : ColorPreview::LinearGradient);
    } else if ((p.mode == PaintMode::Pattern || p.mode == PaintMode::Hatch) && p.server) {
        constexpr unsigned int BG_WHITE = 0xffffffff;
        int ph = _colorPreview->height();
        double dpr = _colorPreview->devicePixelRatioF();
        auto image = Inkscape::PatternManager::get().get_preview(p.server, 200, ph, BG_WHITE, dpr);
        _colorPreview->setImage(std::move(image));
        _colorPreview->setIndicator(ColorPreview::None);
    } else if (p.mode == PaintMode::Mesh) {
        const auto icon_name = get_paint_mode_icon(PaintMode::Mesh);
        _paintIcon->setIcon(QIcon(":/icons/" + icon_name));
        _previewStack->setCurrentWidget(_paintIcon);
    } else {
        assert(false);
    }
}

// --- PaintStrip helpers ---

void StylePanel::PaintStrip::setFlatColor(const Inkscape::Colors::Color& color) {
    if (paintBtn) paintBtn->setFlatColor(color);
}

void StylePanel::PaintStrip::setPreviewFromPaint(const Linea::mixed_property<Linea::PaintProp>& paint,
                                                 const Linea::mixed_property<double>& opacity) {
    if (paintBtn) paintBtn->setPreview(paint, opacity);
}

void StylePanel::PaintStrip::setPaintFromProps(const Linea::mixed_property<Linea::PaintProp>& paint,
                                               const Linea::mixed_property<double>& /*opacity*/,
                                               const Linea::mixed_property<SPWindRule>& fillRule) {
    syncPaintSelector(selector, paint, fillRule, isFill);
    syncPaintSelector(inlineSelector, paint, fillRule, isFill);

    // Alpha is no longer set here — it's bound directly via
    // binder.bind(Props::fill_opacity / stroke_opacity, alpha) which handles
    // the percent scaling through NumberEdit::setFactor(100).
}

// --- PaintStrip binding ---

void StylePanel::PaintStrip::bind(Props::Binder& binder) {
    auto editor = binder.editor();
    bool fill = isFill;

    // ---- Read: model → PaintButton preview + PaintSelector ----
    binder.bindField(fill ? Props::Field::fill : Props::Field::stroke, [this, fill](const Props::SelectionState& s) {
        auto& paint = fill ? s.style.fill : s.style.stroke;
        auto& opacity = fill ? s.style.fill_opacity : s.style.stroke_opacity;

        setPaintFromProps(paint, opacity, fill ? s.style.fill_rule : mixed_property<SPWindRule>{});
        setPreviewFromPaint(paint, opacity);
    });

    // Fill rule has its own field — update the PaintSelector icon when it changes.
    // if (fill) {
    //     binder.bindField(Props::Field::fill_rule, [this](const Props::SelectionState& s) {
    //         if (s.style.fill_rule.is_single()) {
    //             auto rule = s.style.fill_rule.value() == SP_WIND_RULE_NONZERO ? FillRule::NonZero : FillRule::EvenOdd;
    //             if (selector) selector->setFillRule(rule);
    //             if (inlineSelector) inlineSelector->setFillRule(rule);
    //         }
    //     });
    // }

    // ---- Write: PaintSelector signals → editor->apply(Op) ----
    for (auto sel : {selector, inlineSelector}) {
        for (auto& conn : bindPaintSelectorToEditor(sel, editor, fill, paintBtn)) {
            binder.track(std::move(conn));
        }
        if (sel) {
            binder.track(connect(sel, &PaintSelector::flatColorChanged, paintBtn,
                                 [this](const Color& color) { setFlatColor(color); }));
        }
    }

    // ---- Write: Add button (set default flat color) ----
    binder.track(connect(addBtn, &QPushButton::clicked, paintBtn, [this, editor, fill](bool) {
        Color color = Color::rgba(0x909090, 1.0);
        auto css = makePaintCss(fill, color);
        editor->apply(PaintEditDelegate::CssOp{css}, fill ? "change-fill" : "change-stroke",
                      fill ? RC_("Undo", "Set fill color") : RC_("Undo", "Set stroke color"));
        if (paintBtn) paintBtn->setFlatColor(color);
    }));

    // ---- Write: Clear button (set paint to none) ----
    binder.track(connect(clearBtn, &QPushButton::clicked, paintBtn, [editor, fill](bool) {
        auto css = new_css_attr();
        if (fill) {
            sp_repr_css_set_property(css.get(), "fill", "none");
            sp_repr_css_unset_property(css.get(), "fill-opacity");
        } else {
            for (auto attr : {"stroke", "stroke-opacity", "stroke-width", "stroke-miterlimit", "stroke-linejoin",
                              "stroke-linecap", "stroke-dashoffset", "stroke-dasharray"}) {
                sp_repr_css_unset_property(css.get(), attr);
            }
            sp_repr_css_set_property(css.get(), "stroke", "none");
        }
        editor->apply(PaintEditDelegate::CssOp{css}, fill ? "remove-fill" : "remove-stroke",
                      fill ? RC_("Undo", "Remove fill") : RC_("Undo", "Remove stroke"));
    }));
}

// --- AppearancePanel ---

StylePanel::StylePanel(unsigned int tag, QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::StylePanel>())
    , _tag(tag) {
    _ui->setupUi(this);
    fixColumnToolButtons(this);

    // Keep column 2 at least a reset-button wide even when the buttons are
    // hidden by visibility rules — otherwise the adjacent controls widen to
    // fill the gap. setColumnMinimumWidth holds the column without retaining
    // the hidden widgets' height (RetainSizeWhenHidden kept the rows from
    // collapsing when everything was hidden).
    // if (auto grid = qobject_cast<QGridLayout*>(layout())) {
    //     grid->setColumnMinimumWidth(2, _ui->resetOpacity->sizeHint().width());
    // }

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    construct();
}

StylePanel::~StylePanel() = default;

void StylePanel::construct() {
    setupPaintStrip(_fill, true);
    setupPaintStrip(_stroke, false);
    setupStrokeWidgets();
}

void StylePanel::setupPaintStrip(PaintStrip& strip, bool isFill) {
    strip.isFill = isFill;

    auto oldBtn = isFill ? _ui->fillButton : _ui->strokeButton;
    strip.paintBtn = new PaintButton(oldBtn->parentWidget());
    strip.paintBtn->setObjectName(oldBtn->objectName());
    strip.paintBtn->setToolTip(oldBtn->toolTip());
    strip.paintBtn->setSizePolicy(oldBtn->sizePolicy());
    if (auto layout = oldBtn->parentWidget()->layout()) {
        layout->replaceWidget(oldBtn, strip.paintBtn);
    }
    oldBtn->hide();

    strip.alpha = isFill ? _ui->fillAlpha : _ui->strokeAlpha;
    strip.addBtn = isFill ? _ui->fillAdd : _ui->strokeAdd;
    strip.clearBtn = isFill ? _ui->fillClear : _ui->strokeClear;
    strip.clearBtn->setVisible(false);
    strip.toggleBtn = isFill ? _ui->fillExpander : _ui->strokeExpander;
    strip.selectorContainer = isFill ? _ui->fillSelectorContainer : _ui->strokeSelectorContainer;
    // strip.emptyLabel = isFill ? _ui->fillExpander : _ui->strokeExpander;
    // strip.emptyLabel->setVisible(false);
    // strip.emptyLabel->setCursor(Qt::PointingHandCursor);
    // strip.emptyLabel->installEventFilter(this);

    // Create PaintSelector popup
    strip.selector = PaintSelector::create(false, isFill, true, false,
        isFill ? "/style-panel/fill-paint-popup" : "/style-panel/stroke-paint-popup",
        ColorPlateType::Rect, this).release();
    strip.popup = new PopupMenu(this);
    strip.popup->setContent(strip.selector);

    connect(strip.paintBtn, &QPushButton::clicked, this, [&strip]() { strip.popup->showBelowWidget(strip.paintBtn); });

    // Create inline PaintSelector for the collapsible section
    strip.inlineSelector = PaintSelector::create(false, isFill, true, true,
        isFill ? "/style-panel/fill-paint-inline" : "/style-panel/stroke-paint-inline",
        ColorPlateType::None, strip.selectorContainer).release();
    strip.inlineSelector->setMinimumWidth(0);
    strip.inlineSelector->setMaximumWidth(QWIDGETSIZE_MAX);
    strip.inlineSelector->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    if (auto containerLayout = qobject_cast<QVBoxLayout*>(strip.selectorContainer->layout())) {
        containerLayout->addWidget(strip.inlineSelector, 0, Qt::AlignTop);
    }

    strip.isExpanded = setupCollapsibleSection(
        strip.toggleBtn,
        isFill ? std::vector{strip.selectorContainer}
               : std::vector{strip.selectorContainer, _ui->strokeOptionsContainer},
        isFill ? "/style-panel/fill_paint_expanded" : "/style-panel/stroke_paint_expanded");

    // auto typeLabel = isFill ? _ui->fillSelectorLabel : _ui->strokePaintTypeLabel;
    // typeLabel->setVisible(strip.isExpanded());
    strip.paintBtn->setVisible(!strip.isExpanded());
    strip.alpha->setVisible(!strip.isExpanded());
    connect(strip.toggleBtn, &Expander::clicked, this, [&strip]() {
        auto expanded = strip.isExpanded();
        strip.paintBtn->setVisible(!expanded);
        strip.alpha->setVisible(!expanded);
        // typeLabel->setVisible(expanded);
    });
}

bool StylePanel::eventFilter(QObject* watched, QEvent* event) {
    PaintStrip* strip = nullptr;
    // if (watched == _fill.emptyLabel) strip = &_fill;
    // else if (watched == _stroke.emptyLabel) strip = &_stroke;

    if (strip && event->type() == QEvent::MouseButtonRelease &&
        static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        strip->addBtn->click();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

// --- Stroke widgets ---

void StylePanel::setupStrokeWidgets() {
    // Unit tracker
    _unitTracker = new UnitTracker(Inkscape::Util::UNIT_TYPE_LINEAR, this);
    _unitCombo = _unitTracker->createUnitCombo(_ui->unitPlaceholder);
    _unitCombo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    auto unitLayout = new QHBoxLayout(_ui->unitPlaceholder);
    unitLayout->setContentsMargins(0, 0, 0, 0);
    unitLayout->addWidget(_unitCombo);

    // Stroke options popup
    _strokeOptions = new StrokeOptions(this);
    _strokeOptionsPopup = new PopupMenu(this);
    _strokeOptionsPopup->setContent(_strokeOptions);

    connect(_ui->strokeOptionsBtn, &QToolButton::clicked, this,
            [this]() { _strokeOptionsPopup->showBelowWidget(_ui->strokeOptionsBtn); });

    // Fill winding rule menu — two checkable entries on fillOptionsBtn
    _fillRuleMenu = new QMenu(this);
    _fillRuleNonZero = _fillRuleMenu->addAction(QIcon(":/icons/fill-rule-nonzero"), tr("Nonzero"));
    _fillRuleEvenOdd = _fillRuleMenu->addAction(QIcon(":/icons/fill-rule-even-odd"), tr("Even/odd"));
    auto ruleGroup = new QActionGroup(this);
    ruleGroup->setExclusive(false); // mixed selections show neither checked
    for (auto action : {_fillRuleNonZero, _fillRuleEvenOdd}) {
        action->setCheckable(true);
        ruleGroup->addAction(action);
    }
    _ui->fillOptionsBtn->setMenu(_fillRuleMenu);
    _ui->fillOptionsBtn->setPopupMode(QToolButton::InstantPopup);

    // Stroke options share the stroke section's expanded state — the stroke
    // expander animates selectorContainer and strokeOptionsContainer together.
    _isStrokeOptionsExpanded = _stroke.isExpanded;

    // Popup button and inline section are mutually exclusive: hide the button
    // while the section is expanded. This handler runs after the section
    // controller's, so the expanded flag is already updated.
    _ui->strokeOptionsBtn->setVisible(!_isStrokeOptionsExpanded());
    connect(_ui->strokeExpander, &Expander::clicked, this, [this]() {
        _ui->strokeOptionsBtn->setVisible(!_isStrokeOptionsExpanded());
    });

    // Unit changed — convert displayed value to the new unit (no document write).
    connect(_unitTracker, &UnitTracker::unitChanged, this, [this](const Inkscape::Util::Unit* newUnit) {
        if (newUnit == _currentUnit) return;

        auto width = _ui->strokeWidth->value();
        if (_currentUnit) {
            width = Quantity::convert(width, _currentUnit, newUnit);
            QSignalBlocker b(_ui->strokeWidth);
            _ui->strokeWidth->setValue(width);
        }
        _currentUnit = newUnit;
    });

    // Track stroke widgets for show/hide
    _strokeWidgets = {_ui->weightLabel, _ui->strokeWidth, _ui->unitPlaceholder };
}

// --- Public API ---

void StylePanel::setDocument(SPDocument* doc) {
    _document = doc;

    if (_fill.selector) _fill.selector->setDocument(doc);
    if (_fill.inlineSelector) _fill.inlineSelector->setDocument(doc);
    if (_stroke.selector) _stroke.selector->setDocument(doc);
    if (_stroke.inlineSelector) _stroke.inlineSelector->setDocument(doc);
    if (_strokeOptions) _strokeOptions->setDocument(doc);
    if (_ui->strokeOptions) _ui->strokeOptions->setDocument(doc);
}

void StylePanel::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;

    if (_fill.selector) _fill.selector->setDesktop(desktop);
    if (_fill.inlineSelector) _fill.inlineSelector->setDesktop(desktop);
    if (_stroke.selector) _stroke.selector->setDesktop(desktop);
    if (_stroke.inlineSelector) _stroke.inlineSelector->setDesktop(desktop);
    if (_strokeOptions) _strokeOptions->setDesktop(desktop);
    if (_ui->strokeOptions) _ui->strokeOptions->setDesktop(desktop);

    if (desktop && desktop->getNamedView()) {
        auto unit = desktop->getNamedView()->display_units;
        if (unit) {
            _unitTracker->setActiveUnit(unit);
            _currentUnit = unit;
        }
    }
}

// --- Declarative binding (property system) -----------------------------------

void StylePanel::bind(Props::Binder& binder) {
    using namespace Props::Cond;

    // Fill / stroke paint strips — paint read via bindField, alpha via bind(),
    // PaintSelector/add/clear writes via editor->apply() held by track().
    _fill.alpha->setFactor(100);
    _stroke.alpha->setFactor(100);
    binder.bind(Props::fill_opacity, _fill.alpha);
    binder.bind(Props::stroke_opacity, _stroke.alpha);
    _fill.bind(binder);
    _stroke.bind(binder);

    // Stroke options — StrokeOptions has its own bind() that wires all
    // stroke sub-properties.
    _strokeOptions->bind(binder);
    _ui->strokeOptions->bind(binder);

    // Stroke width — read-only in the property table (StrokeWidthProp), so
    // bindField for read + binder.track() + editor->apply(StrokeWidthOp) for
    // write. The model speaks px; the widget displays the active unit.
    auto editor = binder.editor();
    auto unit = [this]() { return _unitTracker->getActiveUnit(); };

    binder.bindField(Props::Field::stroke_width, [this](const Props::SelectionState& s) {
        QSignalBlocker b(_ui->strokeWidth);
        if (s.style.stroke_width.is_single()) {
            _ui->strokeWidth->setMixedMode(false);
            double px = s.style.stroke_width.value().value;
            if (auto u = _unitTracker->getActiveUnit()) {
                _ui->strokeWidth->setValue(Quantity::convert(px, "px", u));
            }
        } else {
            _ui->strokeWidth->setMixedMode(true);
        }
    });

    binder.track(connect(_ui->strokeWidth, &NumberEdit::valueChanged, this, [this, editor, unit](double displayValue) {
        editor->apply(PaintEditDelegate::StrokeWidthOp{displayValue, false, unit()}, "set-stroke-width",
                      RC_("Undo", "Set stroke width"));
    }));

    // ---- Visibility / enablement rules driven by property values ----

    // Fill winding rule — write through the property system, read syncs the
    // menu's check state.
    for (auto [action, rule] : {std::pair{_fillRuleNonZero, SP_WIND_RULE_NONZERO}, std::pair{_fillRuleEvenOdd, SP_WIND_RULE_EVENODD}}) {
        binder.track(connect(action, &QAction::triggered, this, [editor, rule] {
            editor->set(Props::fill_rule, rule);
        }));
    }
    binder.bindField(Props::Field::fill_rule, [this](const Props::SelectionState& s) {
        bool nonzero = s.style.fill_rule.is_single() && s.style.fill_rule.value() == SP_WIND_RULE_NONZERO;
        bool evenodd = s.style.fill_rule.is_single() && s.style.fill_rule.value() == SP_WIND_RULE_EVENODD;
        _fillRuleNonZero->setChecked(nonzero);
        _fillRuleEvenOdd->setChecked(evenodd);
    });

    // Fill/stroke sections are visible when the selection has at least one
    // non-image item (images have no fill or stroke to edit).
    auto editable = hasOtherThan<&Props::Counts::images>;

    // "Fill is defined" — at least one item has non-None fill paint.
    // In mixed mode, returns true (some items have fill).
    auto fillDefined = [](const Props::SelectionState& s) {
        const auto& p = s.style.fill;
        if (p.is_unset()) return false;
        if (p.is_mixed()) return true;
        return p.value().mode != PaintMode::None;
    };
    // "Fill is not defined" — all items have None fill. The add button only
    // shows when there's nothing to show in the paint controls; in mixed mode
    // the paint button is already visible, so add is hidden.
    auto fillNotDefined = [](const Props::SelectionState& s) {
        const auto& p = s.style.fill;
        if (p.is_unset()) return true;
        if (p.is_mixed()) return false;
        return p.value().mode == PaintMode::None;
    };

    binder.visibleWhen(_ui->fillExpander, editable);
    binder.enableWhen(_ui->fillExpander, editable && fillDefined);
    binder.visibleWhen(_fill.paintBtn, editable && fillDefined &&
        [this](const Props::SelectionState&) { return !_fill.isExpanded || !_fill.isExpanded(); });
    binder.visibleWhen(_fill.alpha, editable && fillDefined &&
        [this](const Props::SelectionState&) { return !_fill.isExpanded || !_fill.isExpanded(); });
    binder.visibleWhen(_fill.clearBtn, editable && fillDefined);
    binder.visibleWhen(_ui->fillOptionsBtn, editable && fillDefined);
    binder.visibleWhen(_fill.selectorContainer, editable && fillDefined &&
        [this](const Props::SelectionState&) { return _fill.isExpanded && _fill.isExpanded(); });
    // binder.visibleWhen(_ui->fillSelectorLabel, editable && fillDefined &&
        // [this](const Props::SelectionState&) { return _fill.isExpanded && _fill.isExpanded(); });
    binder.visibleWhen(_fill.addBtn, editable && fillNotDefined);
    // binder.visibleWhen(_fill.emptyLabel, editable && fillNotDefined);

    // "Stroke is defined" — same structure as fill.
    auto strokeDefined = [](const Props::SelectionState& s) {
        const auto& p = s.style.stroke;
        if (p.is_unset()) return false;
        if (p.is_mixed()) return true;
        return p.value().mode != PaintMode::None;
    };
    auto strokeNotDefined = [](const Props::SelectionState& s) {
        const auto& p = s.style.stroke;
        if (p.is_unset()) return true;
        if (p.is_mixed()) return false;
        return p.value().mode == PaintMode::None;
    };

    binder.visibleWhen(_ui->strokeSeparator, editable);
    binder.visibleWhen(_ui->strokeExpander, editable);
    binder.enableWhen(_ui->strokeExpander, editable && strokeDefined);
    binder.visibleWhen(_stroke.paintBtn, editable && strokeDefined &&
        [this](const Props::SelectionState&) { return !_stroke.isExpanded || !_stroke.isExpanded(); });
    binder.visibleWhen(_stroke.alpha, editable && strokeDefined &&
        [this](const Props::SelectionState&) { return !_stroke.isExpanded || !_stroke.isExpanded(); });
    binder.visibleWhen(_stroke.clearBtn, editable && strokeDefined);
    binder.visibleWhen(_stroke.selectorContainer, editable && strokeDefined &&
        [this](const Props::SelectionState&) { return _stroke.isExpanded && _stroke.isExpanded(); });
    // binder.visibleWhen(_ui->strokePaintTypeLabel, editable && strokeDefined &&
    //     [this](const Props::SelectionState&) { return _stroke.isExpanded && _stroke.isExpanded(); });
    binder.visibleWhen(_stroke.addBtn, editable && strokeNotDefined);
    // binder.visibleWhen(_stroke.emptyLabel, editable && strokeNotDefined);

    // Stroke attribute widgets: visible only when stroke is defined.
    binder.visibleWhen(_ui->appearanceSeparator, editable);
    for (auto w : _strokeWidgets) {
        binder.visibleWhen(w, editable && strokeDefined);
    }

    // Stroke options section: additionally gated by the expand toggle.
    binder.visibleWhen(_ui->strokeOptionsContainer, editable && strokeDefined &&
        [this](const Props::SelectionState&) { return _isStrokeOptionsExpanded && _isStrokeOptionsExpanded(); });

    // The popup options button is only offered while the section is collapsed.
    binder.visibleWhen(_ui->strokeOptionsBtn, editable && strokeDefined &&
        [this](const Props::SelectionState&) { return !_isStrokeOptionsExpanded || !_isStrokeOptionsExpanded(); });

    // Stroke width/dash/options/markers enabled when stroke is not uniformly
    // None and not uniformly hairline. Enabled in mixed mode (editing applies
    // the new value to all items).
    auto strokeEnabled = [](const Props::SelectionState& s) {
        if (s.style.stroke.is_single() && s.style.stroke.value().mode == PaintMode::None) return false;
        if (s.style.hairline.is_single() && s.style.hairline.value()) return false;
        return true;
    };
    binder.enableWhen(_ui->strokeWidth, hasSelection && strokeEnabled);
    binder.enableWhen(_ui->strokeOptionsBtn, hasSelection && strokeEnabled);
    // binder.enableWhen(_ui->strokeOptionsToggle, hasSelection && strokeEnabled);
    binder.enableWhen(_ui->strokeOptions, hasSelection && strokeEnabled);
}

} // namespace Linea::UI
