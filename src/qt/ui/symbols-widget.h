// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Standalone Qt symbol gallery.
 */

#ifndef LINEA_UI_SYMBOLS_WIDGET_H
#define LINEA_UI_SYMBOLS_WIDGET_H

#include <QString>
#include <QStringList>
#include <QWidget>
#include <functional>
#include <memory>
#include <vector>
#include "util/document-symbols.h"

class SPDocument;
class SPSymbol;

namespace Ui {
class SymbolsWidget;
}

namespace Geom {
class Point;
}

namespace Linea::UI {

/**
 * Virtual symbol gallery. The widget is source-agnostic: callers provide
 * symbol records and retain ownership of their source documents.
 */
class SymbolsWidget final : public QWidget {
    Q_OBJECT

public:
    explicit SymbolsWidget(QWidget* parent = nullptr);
    ~SymbolsWidget() override;

    void clearSymbols();
    void setSymbols(std::vector<SymbolData> symbols);
    void appendSymbols(std::vector<SymbolData> symbols);
    void setCollectionNames(const QStringList& names);
    void setCollectionVisible(bool visible);
    void setCollectionChanged(std::function<void(int)> callback);
    void setSymbolsEditable(bool editable);
    void setRenameRequested(std::function<void(const SymbolData&, const QString&)> callback);
    void setDeleteVisible(bool visible);
    void setDeleteRequested(std::function<void(const SymbolData&)> callback);

Q_SIGNALS:
    void symbolActivated();

private:
    std::unique_ptr<Ui::SymbolsWidget> _ui;
    std::function<void()> _clearSymbols;
    std::function<void(std::vector<SymbolData>)> _setSymbols;
    std::function<void(int)> _collectionChanged;
    std::function<void(std::vector<SymbolData>)> _appendSymbols;
    std::function<void(bool)> _setEditable;
    std::function<void(const SymbolData&, const QString&)> _renameRequested;
    std::function<void(const SymbolData&)> _deleteRequested;
};

} // namespace Linea::UI

#endif // LINEA_UI_SYMBOLS_WIDGET_H
