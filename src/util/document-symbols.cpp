#include "document-symbols.h"

#include <QDataStream>
#include <QMimeData>
#include <glibmm/i18n.h>

#include "context-fns.h"
#include "desktop.h"
#include "document-undo.h"
#include "document.h"
#include "layer-manager.h"
#include "object/sp-root.h"
#include "object/sp-symbol.h"
#include "object/viewbox.h"
#include "selection.h"
#include "ui/clipboard.h"
#include "util/cast.h"

namespace Linea::UI {
namespace {

void collect_symbols(SPObject* object, std::vector<SPSymbol*>& result) {
    if (!object) {
        return;
    }
    if (auto symbol = cast<SPSymbol>(object)) {
        result.push_back(symbol);
    }
    for (auto& child : object->children) {
        collect_symbols(&child, result);
    }
}

} // namespace

std::vector<SymbolData> document_symbols(SPDocument* document, bool translateTitles) {
    std::vector<SymbolData> result;
    if (!document) {
        return result;
    }

    std::vector<SPSymbol*> symbols;
    collect_symbols(document->getRoot(), symbols);
    result.reserve(symbols.size());
    for (auto symbol : symbols) {
        if (!symbol) {
            continue;
        }
        auto id = symbol->getId();
        if (!id.has_content()) {
            continue;
        }

        auto title = symbol->title();
        auto shortTitle =
            title ? QString::fromUtf8(
                        translateTitles ? g_dpgettext2(nullptr, "Symbol", title->c_str())
                                        : title->c_str())
                  : QString::fromUtf8(id.data());
        auto dimensions = Geom::Point{64, 64};
        if (auto bounds = symbol->documentVisualBounds()) {
            dimensions = bounds->dimensions();
        }

        auto filename = document->getDocumentFilename();
        SymbolData data;
        data.id = QString::fromUtf8(id.data());
        data.title = shortTitle;
        data.uniqueKey =
            QString::fromStdString((filename ? filename : "") + std::string{"\n"} + id.str());
        data.dimensions = dimensions;
        data.document = document;
        data.object = symbol;
        result.push_back(std::move(data));
    }
    return result;
}

bool rename_symbol(SPSymbol* symbol, const char* title) {
    if (!symbol || !symbol->document) {
        return false;
    }
    if (!symbol->setTitle(title)) {
        return false;
    }
    DocumentUndo::done(symbol->document, RC_("Undo", "Rename symbol"), "");
    return true;
}

void delete_symbol(SPSymbol* symbol) {
    // Capture the document first — deleteObject() tears the object down.
    auto document = symbol ? symbol->document : nullptr;
    if (!document) {
        return;
    }
    symbol->deleteObject();
    DocumentUndo::done(document, RC_("Undo", "Delete symbol"), "");
}

bool insert_symbol_use(
    SPDesktop* desktop, const std::string& unique_key, const Geom::Point& pos_dt) {
    auto document = desktop ? desktop->getDocument() : nullptr;
    if (!document) {
        return false;
    }

    // The key is "<source filename>\n<symbol id>" (see document_symbols()).
    auto nl = unique_key.find('\n');
    if (nl == std::string::npos) {
        return false;
    }
    auto source_name = unique_key.substr(0, nl);
    auto symbol_id = unique_key.substr(nl + 1);
    auto doc_name = document->getDocumentFilename();
    if (source_name != (doc_name ? std::string(doc_name) : std::string())) {
        return false;
    }
    auto symbol = cast<SPSymbol>(document->getObjectById(symbol_id.c_str()));
    if (!symbol) {
        return false;
    }
    if (!Linea::have_viable_layer(desktop, desktop->messageStack())) {
        return false;
    }

    auto pos = pos_dt * document->dt2doc();
    Geom::Point dims{64, 64};
    if (auto bounds = symbol->documentVisualBounds()) {
        dims = bounds->dimensions();
    }

    auto xml_doc = document->getReprDoc();
    auto use = xml_doc->createElement("svg:use");
    use->setAttribute("xlink:href", Glib::ustring("#") + symbol->getId().data());
    // Center the symbol on the drop point, like the import path does via
    // the inkscape:clipboard offsets.
    use->setAttributeSvgDouble("x", pos.x() - dims.x() / 2);
    use->setAttributeSvgDouble("y", pos.y() - dims.y() / 2);

    // Same sizing rule as ClipboardManagerImpl::copySymbol: if the symbol
    // has a viewBox but no width/height, the use needs explicit dimensions
    // or it renders at 100% document size.
    auto repr = symbol->getRepr();
    if (auto viewBoxAttr = repr->attribute("viewBox").data();
        viewBoxAttr &&
        !(repr->attribute("height").data() || repr->attribute("width").data())) {
        SPViewBox vb;
        vb.set_viewBox(viewBoxAttr);
        if (vb.viewBox_set) {
            use->setAttributeSvgDouble("width", vb.viewBox.width());
            use->setAttributeSvgDouble("height", vb.viewBox.height());
        }
    }
    // Set a default style in <use> rather than <symbol> so it can be changed.
    // Prefer the style preserved on the symbol when it was imported from a symbol set.
    auto style = repr->attribute("inkscape:symbol-style");
    if (!style.has_content()) {
        style = document->getReprRoot()->attribute("style");
    }
    if (style.has_content()) {
        use->setAttribute("style", style.data());
    }

    desktop->layerManager().currentLayer()->getRepr()->appendChild(use);
    document->ensureUpToDate();
    desktop->getSelection()->setReprList({use});
    Linea::GC::release(use);

    DocumentUndo::done(document, RC_("Undo", "Drop Symbol"), "");
    return true;
}

bool insert_symbol_drop(SPDesktop* desktop, const QMimeData* mime, const Geom::Point& pos_dt) {
    if (!desktop || !mime || !mime->hasFormat("application/x-inkscape-symbol")) {
        return false;
    }

    QDataStream stream(mime->data("application/x-inkscape-symbol"));
    QString symbol_id;
    QString symbol_key;
    stream >> symbol_id >> symbol_key;
    if (stream.status() != QDataStream::Ok || symbol_id.isEmpty() || symbol_key.isEmpty()) {
        return false;
    }

    // Symbols already in this document only need a <use>, not a reimport.
    if (!insert_symbol_use(desktop, symbol_key.toStdString(), pos_dt)) {
        ClipboardManager::get()->insertSymbol(desktop, pos_dt, false);
        DocumentUndo::done(desktop->getDocument(), RC_("Undo", "Drop Symbol"), "");
    }
    return true;
}

} // namespace Linea::UI
