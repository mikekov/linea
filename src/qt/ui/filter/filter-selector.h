// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * FilterSelector — popup content listing document filters with usage counts.
 *
 * Table of filters plus action buttons; layout lives in filter-selector.ui.
 * Emits high-level request signals carrying the affected filter — the host
 * performs the actual operations (this widget holds no document logic).
 */

#ifndef LINEA_UI_FILTER_FILTER_SELECTOR_H
#define LINEA_UI_FILTER_FILTER_SELECTOR_H

#include <QWidget>
#include <memory>

class SPFilter;

namespace Ui {
class FilterSelector;
}

namespace Linea::UI {

class FilterSelector : public QWidget {
    Q_OBJECT

public:
    explicit FilterSelector(QWidget* parent = nullptr);
    ~FilterSelector() override;

    void clearFilters();
    void addFilter(const QString& name, int usageCount, SPFilter* filter);
    void selectFilter(SPFilter* filter);
    void setActionsEnabled(bool enabled);

Q_SIGNALS:
    void filterSelected(SPFilter* filter);
    void filterFocused(SPFilter* filter);
    void createRequested();
    void duplicateRequested(SPFilter* filter);
    void deleteRequested(SPFilter* filter);
    void renameRequested(SPFilter* filter, const QString& currentName);
    void selectUsersRequested(SPFilter* filter);

private:
    SPFilter* rowFilter(int row) const;
    SPFilter* currentFilter() const;
    void dismiss();

    std::unique_ptr<Ui::FilterSelector> _ui;
};

} // namespace Linea::UI

#endif // LINEA_UI_FILTER_FILTER_SELECTOR_H
