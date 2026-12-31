#include "symbols-panel.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QLabel>
#include <QMimeData>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>

#include "document.h"
#include "symbols-widget.h"
#include "util/document-symbols.h"

namespace Linea::UI {

SymbolsPanel::SymbolsPanel(QWidget* parent)
    : QWidget(parent)
    , _symbols(new SymbolsWidget(this))
    , _refreshTimer(new QTimer(this)) {
    // Without acceptDrops the drag manager skips this widget entirely and
    // delivers drops to the next accepting ancestor — SPDesktopWidget.
    setAcceptDrops(true);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    auto heading = new QLabel(tr("Symbols"), this);
    heading->setProperty("class", "panel-heading");
    layout->addWidget(heading);
    _symbols->setCollectionVisible(false);
    _symbols->setSymbolsEditable(true);
    _symbols->setRenameRequested([this](const SymbolData& symbol, const QString& title) {
        rename_symbol(symbol.object, title.toUtf8().constData());
    });
    _symbols->setDeleteVisible(true);
    _symbols->setDeleteRequested([this](const SymbolData& symbol) {
        delete_symbol(symbol.object);
    });
    layout->addWidget(_symbols, 1);

    _refreshTimer->setSingleShot(true);
    connect(_refreshTimer, &QTimer::timeout, this, [this] { refresh(); });
}

void SymbolsPanel::setDocument(SPDocument* document) {
    if (_document == document) return;

    _resourcesChanged.disconnect();
    _modified.disconnect();
    _destroyed.disconnect();
    _refreshTimer->stop();
    _document = document;
    reset();
    if (_document) {
        _resourcesChanged = _document->connectResourcesChanged("symbol", [this] { reset(); });
        _modified = _document->connectModified([this](auto...) { invalidate(); });
        _destroyed = _document->connectDestroy([this] { setDocument(nullptr); });
    }
}

// A document change that keeps the symbol set intact (e.g. an in-place
// rename) refreshes rows in place — no clear, selection survives.
void SymbolsPanel::invalidate() {
    _dirty = true;
    if (isVisible()) {
        _refreshTimer->start(0);
    }
}

// A symbol was added or removed (or the document changed entirely) — drop
// stale SymbolData::object pointers eagerly, then refresh.
void SymbolsPanel::reset() {
    _symbols->clearSymbols();
    invalidate();
}

void SymbolsPanel::refresh() {
    if (!_dirty || !isVisible()) return;

    _dirty = false;
    _symbols->setSymbols(document_symbols(_document));
}

void SymbolsPanel::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    refresh();
}

// Swallow symbol drags dropped back on the panel — otherwise the event
// propagates to SPDesktopWidget::dropEvent and inserts into the document.
void SymbolsPanel::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasFormat("application/x-inkscape-symbol")) {
        event->setDropAction(Qt::IgnoreAction);
        event->accept();
        return;
    }
    QWidget::dragEnterEvent(event);
}

void SymbolsPanel::dragMoveEvent(QDragMoveEvent* event) {
    if (event->mimeData()->hasFormat("application/x-inkscape-symbol")) {
        event->setDropAction(Qt::IgnoreAction);
        event->accept();
        return;
    }
    QWidget::dragMoveEvent(event);
}

void SymbolsPanel::dropEvent(QDropEvent* event) {
    if (event->mimeData()->hasFormat("application/x-inkscape-symbol")) {
        event->setDropAction(Qt::IgnoreAction);
        event->accept();
        return;
    }
    QWidget::dropEvent(event);
}

}
