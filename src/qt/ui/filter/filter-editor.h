// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Qt filter editor widget.
 */

#ifndef LINEA_UI_FILTER_FILTER_EDITOR_H
#define LINEA_UI_FILTER_FILTER_EDITOR_H

#include <QList>
#include <QString>
#include <QWidget>
#include <memory>
#include <sigc++/connection.h>
#include <sigc++/scoped_connection.h>

#include "object/weakptr.h"

class SPDesktop;
class SPDocument;
class SPFilter;
class SPFilterPrimitive;
class QCheckBox;
class QPushButton;
class QLabel;
class QResizeEvent;

namespace Linea::UI {
class FilterSelector;
class PopupMenu;
class PrimitiveSettingsWidget;
class ComponentTransferSettingsWidget;
class LightSourceSettingsWidget;
class NumberEdit;
} // namespace Linea::UI

namespace Linea {
class Selection;
}

namespace Ui {
class FilterEditor;
}

namespace Linea::UI {

// One category header in the "Add effect" popup and its primitive type ids.
struct PrimitiveTypeGroup {
    QString category;
    QList<int> values;
};

class FilterEditor : public QWidget {
    Q_OBJECT

public:
    explicit FilterEditor(QWidget* parent = nullptr);
    ~FilterEditor() override;

    void setDesktop(SPDesktop* desktop);
    void setDocument(SPDocument* document);
    void setSelection(Linea::Selection* selection);
    SPFilter* selectedFilter() const;
    void selectFilter(SPFilter* filter);
    SPFilterPrimitive* selectedPrimitive() const;

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setupPrimitiveTypes();
    void setupConnections();
    void setupFilterPopup();
    void renameFilter(const QString& name);
    void commitFilterName();
    void setupFilterOptionsPopup();
    void setupEffectInfoPopup();
    void refreshFilterOptionsPopup();
    void refreshFilters();
    void refreshSelectionState(bool syncUsedFilter);
    int selectedUsageCount(SPFilter* filter) const;
    void selectFilterInList(SPFilter* filter);
    void reassignSelectionFilter(SPFilter* filter);
    void refreshPrimitives();
    void refreshPrimitiveSettings();
    void setCurrentFilter(SPFilter* filter);
    void setCurrentPrimitive(SPFilterPrimitive* primitive);
    void createFilter();
    void duplicateFilter();
    void deleteFilter();
    void selectFilterUsers();
    void toggleSelectedFilter(bool active);
    void addPrimitive();
    void duplicatePrimitive();
    void deletePrimitive();
    void updateFilterControls();
    void updatePrimitiveControls();

    std::unique_ptr<Ui::FilterEditor> _ui;
    SPDesktop* _desktop = nullptr;
    SPDocument* _document = nullptr;
    Linea::Selection* _selection = nullptr;
    Linea::SPWeakPtr<SPFilter> _selectedFilter;
    Linea::SPWeakPtr<SPFilter> _nameFilter;
    Linea::SPWeakPtr<SPFilterPrimitive> _selectedPrimitive;
    bool _updating = false;
    bool _editingFilterName = false;
    sigc::scoped_connection _resourceChanged;
    sigc::scoped_connection _documentDestroyed;
    sigc::scoped_connection _filterModified;
    sigc::scoped_connection _primitiveModified;
    sigc::scoped_connection _selectionChanged;
    sigc::scoped_connection _selectionModified;
    PrimitiveSettingsWidget* _settingsWidget = nullptr;
    ComponentTransferSettingsWidget* _componentTransferWidget = nullptr;
    LightSourceSettingsWidget* _lightSourceWidget = nullptr;
    PopupMenu* _filterPopup = nullptr;
    FilterSelector* _filterSelector = nullptr;
    PopupMenu* _filterOptionsPopup = nullptr;
    PopupMenu* _effectInfoPopup = nullptr;
    QLabel* _effectInfoTitle = nullptr;
    QLabel* _effectInfoBody = nullptr;
    QList<PrimitiveTypeGroup> _primitiveTypeGroups;
    QCheckBox* _filterAutoRegion = nullptr;
    NumberEdit* _filterX = nullptr;
    NumberEdit* _filterY = nullptr;
    NumberEdit* _filterWidth = nullptr;
    NumberEdit* _filterHeight = nullptr;
};

} // namespace Linea::UI

#endif // LINEA_UI_FILTER_FILTER_EDITOR_H
