// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * ColorPickerPanel — hosts a ColorPage and an optional color wheel/plate,
 * plus a bottom bar with dropper, hex-RGB edit and color-space selector.
 */

#ifndef LINEA_UI_COLOR_PICKER_PANEL_H
#define LINEA_UI_COLOR_PICKER_PANEL_H

#include <QString>
#include <QWidget>
#include <memory>
#include <string>
#include <sigc++/signal.h>

#include "color-holder.h"
#include "color-plate.h"
#include "colors/color.h"
#include "colors/spaces/enum.h"
#include "flat-color.h"

QT_BEGIN_NAMESPACE
class QMenu;
class QSpacerItem;
namespace Ui {
class ColorPickerPanel;
}
QT_END_NAMESPACE

class SPDesktop;
namespace Inkscape::UI::Tools { class DropperTool; }
namespace Linea { class RecentColors; }

namespace Linea::UI {

class ColorPage;

/**
 * A widget hosting a ColorPage with an optional color plate/wheel on top and
 * a bottom bar containing a dropper button, RGB hex entry and color-space selector.
 */
class ColorPickerPanel : public QWidget {
    Q_OBJECT
public:

    static std::unique_ptr<ColorPickerPanel> create(Inkscape::Colors::Space::Type space, bool show_plate,
                                                    std::shared_ptr<ColorHolder> color, QWidget* parent = nullptr);

    ~ColorPickerPanel() override;

    void setDesktop(SPDesktop* desktop);
    void setColor(const Inkscape::Colors::Color& color);
    // optional title shown above the picker; hidden while empty
    void setTitle(const QString& title);
    // enable/disable pick-from-canvas dropper on the swatch
    void setDropperVisible(bool show);
    // request color type/space change
    void setPickerType(Inkscape::Colors::Space::Type type);
    // request color plate visibility; the plate's shape comes from the space
    void setPlateVisible(bool show);
    bool isPlateVisible() const { return _showPlate; }
    Inkscape::Colors::Space::Type spaceType() const { return _spaceType; }
    // enable/disable recent colors widget
    void showRecentColors(bool show);
    // enable/disable document swatches widget
    void showSwatches(bool show);

    // emitted when a recent-colors or document-swatch tile is clicked; Color
    // entries are also pushed into the holder, a Swatch is the host's to
    // apply as a var() reference
    sigc::signal<void(const FlatColor&)>& flatColorClicked();

    sigc::signal<void(Inkscape::Colors::Space::Type)>& colorSpaceChanged();
    // emitted after setPlateVisible toggles the plate; lets hosts persist visibility
    sigc::signal<void(bool)>& plateVisibilityChanged();

Q_SIGNALS:
    void colorSpaceChangedQt(int spaceType);

private:
    explicit ColorPickerPanel(Inkscape::Colors::Space::Type space, bool show_plate, std::shared_ptr<ColorHolder> color,
                              QWidget* parent);

    void buildBottomBar();
    void createColorPage(Inkscape::Colors::Space::Type type, ColorPlateType plateType);
    void removeWidgets();
    void switchPage(Inkscape::Colors::Space::Type space, bool show_plate);
    void syncPlateToggle();
    void updateColor();
    void bindStrips();
    void bindRecentColors();
    void bindSwatches();
    void updateRecentColors();
    void updateSwatches();
    void setRecentVisible(bool show);
    void setSwatchVisible(bool show);
    void onFlatColorClicked(const FlatColor& entry);
    void pickColor();
    void cancelPick();
    void endPick();

    // UI from .ui file
    std::unique_ptr<Ui::ColorPickerPanel> _ui;

    Inkscape::Colors::Space::Type _spaceType = Inkscape::Colors::Space::Type::NONE;
    bool _showPlate = false;
    std::shared_ptr<ColorHolder> _colorSet;
    SPDesktop* _desktop = nullptr;

    ColorPlate* _plate = nullptr;    // owned by the layout
    QSpacerItem* _topGap = nullptr;  // spacing above the plate, when present
    ColorPage* _page = nullptr;
    // custom widgets created in code (not uic-constructible), owned by colorEntryFrame
    std::unique_ptr<QMenu> _spacesMenu;
    QMenu* _swatchMenu = nullptr;

    sigc::scoped_connection _colorChanged;
    sigc::scoped_connection _colorPicking;
    sigc::scoped_connection _colorPickingCancel;
    // document-driven strips state; _recentColors is owned by the bound document
    Linea::RecentColors* _recentColors = nullptr;
    sigc::scoped_connection _recentChanged;
    sigc::scoped_connection _swatchesChanged;
    sigc::scoped_connection _docReplaced;
    bool _showRecent = false;
    bool _showSwatches = false;
    bool _dropper = true;
    Inkscape::UI::Tools::DropperTool* _pickTool = nullptr; // valid only while _colorPicking is connected
    sigc::signal<void(const FlatColor&)> _flatColorClicked;
    sigc::signal<void(Inkscape::Colors::Space::Type)> _colorSpaceChanged;
    sigc::signal<void(bool)> _plateVisibilityChanged;
};

// persisted "show color plate" toggle for a picker under 'pref_path_base';
// the plate's shape comes from the space's spec, not from preferences
bool get_show_plate_preference(const std::string& pref_path_base, bool def);

// persist the toggle
void set_show_plate_preference(const std::string& pref_path_base, bool show);

// gamut drawing preferences for plates in unbounded spaces
PlateGamut get_plate_gamut_preference();

} // namespace Linea::UI

#endif // LINEA_UI_COLOR_PICKER_PANEL_H
