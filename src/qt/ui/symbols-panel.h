#ifndef LINEA_UI_SYMBOLS_PANEL_H
#define LINEA_UI_SYMBOLS_PANEL_H

#include <QWidget>
#include <sigc++/scoped_connection.h>

class SPDocument;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QShowEvent;
class QTimer;

namespace Linea::UI {

class SymbolsWidget;

class SymbolsPanel final : public QWidget {
public:
    explicit SymbolsPanel(QWidget* parent = nullptr);
    void setDocument(SPDocument* document);

protected:
    void showEvent(QShowEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void invalidate();
    void reset();
    void refresh();

    SPDocument* _document = nullptr;
    SymbolsWidget* _symbols;
    QTimer* _refreshTimer;
    bool _dirty = true;
    sigc::scoped_connection _resourcesChanged;
    sigc::scoped_connection _modified;
    sigc::scoped_connection _destroyed;
};

}

#endif
