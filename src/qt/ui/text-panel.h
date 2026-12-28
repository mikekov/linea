// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Text panel — font, typography and text decoration editor
 */

#ifndef LINEA_UI_TEXT_PANEL_H
#define LINEA_UI_TEXT_PANEL_H

#include <QPushButton>
#include <QWidget>
#include <memory>
#include <vector>
#include <glibmm/ustring.h>
#include <sigc++/scoped_connection.h>

#include "ui/operation-blocker.h"
#include "util/text-utils.h"

class FontInstance;

class QAction;

namespace Linea {
struct FontInfo;
}

class SPDesktop;
class SPDocument;
class SPItem;
class SPObject;
class SPText;
class SPCSSAttr;
class SPIFontVariationSettings;

QT_BEGIN_NAMESPACE
namespace Ui {
class TextPanel;
}
QT_END_NAMESPACE

namespace Linea::Util {
class Unit;
}
namespace Linea::UI::Tools {
class TextTool;
}

namespace Linea::Props {
class Binder;
struct SelectionState;
} // namespace Linea::Props

namespace Linea::UI {

class CharacterViewer;
class EditorPanel;
class FontBrowser;
class PopupMenu;
class UnitTracker;

/**
 * Text properties panel.
 *
 * Logic for querying and applying text CSS, font discovery,
 * unit conversion and decoration handling.
 */
class TextPanel : public QWidget {
    Q_OBJECT

public:
    explicit TextPanel(QWidget* parent = nullptr);
    ~TextPanel() override;

    void setDocument(SPDocument* document);
    void setDesktop(SPDesktop* desktop);

    /// Declarative binding (called by AppearancePanel after creating the Binder).
    void bind(Props::Binder& binder);

    /// Push text-tool cursor state (kerning, char rotation, justify) that
    /// cannot be expressed as bound properties.
    void updateTypographyState(Linea::UI::Tools::TextTool* text_tool);

private:
    void setupConnections();
    void setupUnitTrackers();
    void setupFontDiscovery();

    void updateTypographyState();

    // query helpers
    Linea::UI::Tools::TextTool* getTextTool() const;

    // font helpers
    void populateFamilies();
    void populateStyles(int family_data_index);
    void syncFontFamily(const Props::SelectionState& s);
    void syncFontStyle(const Props::SelectionState& s);
    void syncFontVariations(const Props::SelectionState& s);
    void updateFontVariants(
        const Glib::ustring& fontspec, const SPIFontVariationSettings* variations = nullptr);
    void selectFontspec(const QString& fontspec);
    void updateMissingFontIndicator(const Glib::ustring& name);
    int findFamilyIndex(const Glib::ustring& name) const;
    int findStyleIndex(const Glib::ustring& name) const;
    const Linea::FontInfo* getSelectedFont() const;
    const Linea::FontInfo* findFontByStyle(const Glib::ustring& style_name) const;

    bool canUpdate() const;

    // character viewer
    void showCharacterViewer();
    void insertCharacters(const QString& text);

    // text editor popup
    void showTextEditor();
    void applyEditedText();

    std::unique_ptr<Ui::TextPanel> _ui;
    UnitTracker* _tracker_fs = nullptr;
    UnitTracker* _tracker_lh = nullptr;
    Props::Binder* _binder = nullptr;
    SPDocument* _document = nullptr;
    SPDesktop* _desktop = nullptr;

    std::vector<std::vector<Linea::FontInfo>> _font_families;
    std::vector<Glib::ustring> _family_names;
    std::vector<Glib::ustring> _style_names;
    std::vector<int> _style_font_indices;
    // Embedded in the family combo's line edit while it shows a font that
    // is not installed; added/removed on demand, owned by the panel.
    QAction* _missingFontAction = nullptr;
    int _style_index = -2;
    // Tracks the line-height unit for the unitChanged handler's relative↔absolute
    // conversion. Updated by the handler itself (not by the binder push path).
    // See the TODO comment at the unitChanged handler in text-panel.cpp.
    int _lineheight_unit = 0;

    sigc::scoped_connection _font_stream;
    OperationBlocker _update;
    int _variableFontsMaxHeight = 0;
    // Popup hosting _ui->typographyPanel (reparented on the fly) while
    // the inline section is collapsed; shown via typographyOptionsBtn.
    PopupMenu* _typographyPopup = nullptr;
    FontBrowser* _fontBrowser = nullptr;
    PopupMenu* _fontBrowserPopup = nullptr;
    CharacterViewer* _charViewer = nullptr;
    PopupMenu* _charViewerPopup = nullptr;
    // Keeps the viewer's font instance alive while the popup is open;
    // CharacterViewer holds only a raw pointer to it.
    std::shared_ptr<FontInstance> _charFont;

    EditorPanel* _editor = nullptr;
    PopupMenu* _editorPopup = nullptr;
    // The text element loaded into the editor; tracked via connectRelease
    // so it is dropped if the element is deleted while the popup is open.
    SPItem* _editorItem = nullptr;
    sigc::scoped_connection _editorItemRelease;
};

} // namespace Linea::UI

#endif // LINEA_UI_TEXT_PANEL_H
