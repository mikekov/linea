#ifndef LINEA_DOCUMENT_SYMBOLS_H
#define LINEA_DOCUMENT_SYMBOLS_H

#include <QString>
#include <string>
#include <vector>
#include <2geom/point.h>

class QMimeData;
class SPDocument;
class SPDesktop;
class SPSymbol;

namespace Linea::UI {

struct SymbolData {
    QString id;
    QString title;
    QString uniqueKey;
    Geom::Point dimensions;
    SPDocument* document = nullptr;
    SPSymbol* object = nullptr;
};

std::vector<SymbolData> document_symbols(SPDocument* document, bool translateTitles = false);

/// Rename a document symbol (its <title> element) with undo handling.
/// Returns true when the document was actually modified.
bool rename_symbol(SPSymbol* symbol, const char* title);

/// Delete a document symbol with undo handling.
void delete_symbol(SPSymbol* symbol);

/// If \a unique_key ("<source filename>\n<symbol id>", see SymbolData)
/// identifies a symbol already present in the desktop's document, create a
/// bare <use> referencing it at \a pos_dt (desktop coordinates) in the
/// current layer, select it, and return true. Otherwise returns false and
/// the caller should fall back to a full import.
bool insert_symbol_use(SPDesktop* desktop, const std::string& unique_key,
                       const Geom::Point& pos_dt);

/// Handle a symbol drop from a symbols view drag (mime format
/// "application/x-inkscape-symbol") at \a pos_dt (desktop coordinates):
/// creates a bare <use> when the payload identifies a symbol already in the
/// desktop's document, otherwise imports it via the clipboard. Returns false
/// when the payload is malformed.
bool insert_symbol_drop(SPDesktop* desktop, const QMimeData* mime,
                        const Geom::Point& pos_dt);

}

#endif
