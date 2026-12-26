// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * FilterWidget — Qt widget for managing an item's SVG filter list.
 *
 * Provides an "Add" button that pops up a searchable list of filter effects.
 * Applied filters are listed one collapsible section per <filter> element —
 * same row structure as LpeWidget — each with a title and a remove button.
 * Expanding a section shows that filter's controls:
 *  - Gaussian blur: a SpinScale to adjust the blur amount
 *  - Drop shadow: blur radius, offsets, shadow type and color controls
 *  - Grain: noise type, frequency, octaves and strength controls
 *  - Rough: frequency, detail, strength, seed and noise type controls
 *  - Other filters: a summary line and a button opening the filter editor
 */

#ifndef LINEA_UI_FILTER_WIDGET_H
#define LINEA_UI_FILTER_WIDGET_H

#include <QWidget>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <sigc++/connection.h>

#include "object/weakptr.h"
#include "ui/operation-blocker.h"

QT_BEGIN_NAMESPACE
class QLineEdit;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class QWidget;
QT_END_NAMESPACE

class SPFilter;
class SPItem;
class SPObject;
class SPDesktop;

namespace Linea::Extension {
class Effect;
}

namespace Linea::Props {
class Binder;
}

#include "util-string/context-string.h"
#include "util/auto-form.h"
#include "util/filter-display-info.h"

namespace Ui {
class FilterWidget;
}

namespace Linea::UI {

class AutoFormWidget;
class Expander;
class PopupMenu;

/**
 * Widget for managing the filter list on a selected item.
 *
 * Structured like LpeWidget:
 *  - "Add" button opens a PopupMenu with tiles plus a searchable effect tree
 *  - Each attached <filter> element gets its own collapsible section with a
 *    title row and a remove button
 *  - Expanding a section lazily builds the controls for that filter kind
 */
class FilterWidget : public QWidget {
    Q_OBJECT

public:
    explicit FilterWidget(QWidget* parent = nullptr);
    ~FilterWidget() override;

    /// Set the object whose filters are managed. Pass nullptr to clear.
    void setObject(SPObject* object);

    /// Set the desktop (needed for the shadow color picker).
    void setDesktop(SPDesktop* desktop);

    /// Refresh the filter sections from the current object.
    void refreshFilters();

    /// Declarative binding: tracks selection changes and drives visibility.
    void bind(Linea::Props::Binder& binder);

private Q_SLOTS:
    void onAddButtonClicked();
    void onSearchChanged();

private:
    struct FilterRow;

    void populateAddPopup();
    void applyTreeItem(QTreeWidgetItem* item);
    void applyEffect(const QString& id);
    void applyFilterAndUndo(SPItem* spitem, std::function<void()> apply);
    void removeFilter(const std::string& filterId);
    void openFilterEditor(const std::string& filterId);
    void showFilterSettings(const std::string& filterId, QWidget* button);
    void onFilterButtonClicked();
    bool filterTreeItem(QTreeWidgetItem* item, const QString& text);
    SPFilter* resolveFilter(const std::string& filterId) const;
    void buildFilterParams(
        const Linea::FilterDisplayInfo& info, const std::string& filterId, QWidget* paramsArea);

    struct FormWidgets {
        AutoFormWidget* parameters = nullptr;
        AutoFormWidget* settings = nullptr;
    };

    template <typename Params>
    void updateFormValues(FilterRow& row, FormWidgets FilterRow::*formsMember,
                          Params FilterRow::*valuesMember,
                          const Linea::AutoForm::FieldPlan<Params>& plan, const Params& values);

    template <typename Params>
    void buildAutoFormParams(
        const Linea::AutoForm::FieldPlan<Params>& plan, const Params& initial,
        const std::string& filterId, QWidget* paramsArea, FormWidgets FilterRow::*formsMember,
        Params FilterRow::*valuesMember,
        std::function<bool(SPItem*, const Params&, SPFilter*)> modify,
        std::function<void(const Params&)> storeDefaults,
        Linea::Util::Internal::ContextString undoDescription);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    std::unique_ptr<Ui::FilterWidget> _ui;

    // Add-filter popup
    PopupMenu* _addPopup = nullptr;
    QLineEdit* _searchEdit = nullptr;
    QTreeWidget* _addList = nullptr;

    SPObject* _object = nullptr;
    SPDesktop* _desktop = nullptr;

    // Expansion state, mirroring LpeWidget: keyed by the filter element's id
    // so it survives document rebuilds that replace the SPFilter object.
    std::string _expandedFilterId;
    // Whether sections should be open at all — true until the user collapses
    // the open section; remembered per object in _panelStates.
    bool _expandPanels = true;
    // Filter count before opening an async apply UI (extension prefs
    // dialog): when the list grows, the new filter's section expands.
    std::optional<size_t> _pendingExpandCount;
    struct PanelState {
        Linea::SPWeakPtr<SPObject> object;
        std::string filterId;
        bool expanded = true;
    };
    std::vector<PanelState> _panelStates;

    // One row per attached <filter>. Rows are reused across refreshes so an
    // open control (e.g. the blur SpinScale) is not destroyed mid-drag.
    struct FilterRow {
        std::string filterId;
        QWidget* entry = nullptr;
        Expander* expander = nullptr;
        QWidget* paramsArea = nullptr;
        bool paramsBuilt = false;
        /// Only filters with dedicated params widgets expand; other kinds
        /// render the expander disabled and open the filter editor on click.
        bool expandable = true;
        // Lazily built popup holding this row's settings-only controls.
        PopupMenu* settingsPopup = nullptr;
        QToolButton* settingsButton = nullptr;
        // Per-kind params widgets for value updates on refresh.
        FormWidgets blurForms;
        FormWidgets shadowForms;
        FormWidgets grainForms;
        FormWidgets roughForms;
        // Latest form values — the form's control changes are folded in here
        // via write_value before applying to the filter.
        Linea::FilterBlur::GaussianBlurParams blurValues;
        Linea::FilterShadow::DropShadowParams shadowValues;
        Linea::FilterGrain::GrainParams grainValues;
        Linea::FilterRough::RoughParams roughValues;
    };
    std::vector<FilterRow> _rows;

    sigc::connection _objectDelete;
    OperationBlocker _update;
};

} // namespace Linea::UI

#endif // LINEA_UI_FILTER_WIDGET_H
