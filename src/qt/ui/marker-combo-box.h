// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * MarkerComboBox — button with popup for selecting stroke markers
 */

#ifndef LINEA_UI_MARKER_COMBO_BOX_H
#define LINEA_UI_MARKER_COMBO_BOX_H

#include <QWidget>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <sigc++/scoped_connection.h>

#include "ui/operation-blocker.h"

class SPDesktop;
class SPDocument;
class SPMarker;
class SPObject;
class QPushButton;

QT_BEGIN_NAMESPACE
namespace Ui {
class MarkerPopup;
}
QT_END_NAMESPACE

namespace Linea::UI {

class PopupMenu;
class SimpleGrid;

/**
 * ComboBox-like widget for selecting stroke markers.
 *
 * Shows a button with the current marker preview. Clicking it opens a popup
 * with a grid of available markers and property editors (size, orientation,
 * offset, opacity).
 */
class MarkerComboBox : public QWidget {
    Q_OBJECT

public:
    MarkerComboBox(const std::string& id, int loc, QWidget* parent = nullptr);
    ~MarkerComboBox() override;

    void setDocument(SPDocument* doc);
    void setCurrent(SPObject* marker);

    // Get active marker URI and ID
    std::pair<std::string, std::string> getActiveMarkerUri();

    bool inUpdate() const { return _update.pending(); }
    const std::string& getId() const { return _comboId; }
    int getLoc() const { return _loc; }

    QPushButton* button() { return _button; }

Q_SIGNALS:
    void markerChanged();
    void editRequested();

private:
    struct MarkerItem {
        SPDocument* source = nullptr;
        std::string id;
        std::string label;
        bool stock = false;
    };

    // a grid widget plus the items it displays
    struct MarkerGridView {
        SimpleGrid* grid = nullptr;
        QWidget* label = nullptr;
        std::vector<MarkerItem> items;
    };

    void construct();
    void connectSignals();
    void buildPopup();
    void setupMarkerGrid(MarkerGridView* view);

    // Marker list management
    void initMarkerList();
    std::vector<SPMarker*> getMarkerList(SPDocument* source);
    std::vector<MarkerItem> loadMarkerItems(SPDocument* source, bool stock);
    void rebuildGrids();

    // UI update
    void updateButtonPreview();
    void updatePreview();
    void updateMarkerName();
    void updateWidgetsFromMarker(SPMarker* marker);
    void updateScaleLinkIcon();
    void refreshAfterModified();

    // Selection
    const MarkerItem* getSelectedItem() const;
    SPMarker* getCurrentMarker() const;
    SPMarker* getActiveDocumentMarker();
    void syncGridSelection(SPMarker* marker);

    std::array<MarkerGridView*, 3> allViews() { return {&_docView, &_capView, &_stockView}; }
    std::array<const MarkerGridView*, 3> allViews() const { return {&_docView, &_capView, &_stockView}; }

    // Rendering
    QImage renderMarker(SPMarker* marker, int width, int height, double scale = 1.5,
                        std::optional<uint32_t> checkerboard = {});
    QImage renderNoMarker(int width, int height);

    // Marker modification
    void setScale(bool changeWidth);
    void setOrientation(bool enableAngle, const char* value);

    // Data
    std::string _comboId;
    int _loc;
    SPDocument* _document = nullptr;
    std::string _currentMarkerId;
    std::unique_ptr<SPDocument> _sandbox;
    MarkerGridView _docView;   // markers defined in the current document
    MarkerGridView _capView;   // stock markers from caps.svg
    MarkerGridView _stockView; // stock markers from markers.svg
    bool _scaleLinked = true;
    bool _isUpToDate = false;

    // UI
    std::unique_ptr<Ui::MarkerPopup> _popupUi;
    QPushButton* _button = nullptr;
    PopupMenu* _popup = nullptr;
    PopupMenu* _opacityPopup = nullptr;
    QWidget* _popupContent = nullptr;
    OperationBlocker _update;

    // Connections
    sigc::scoped_connection _modifiedConnection;
};

} // namespace Linea::UI

#endif // LINEA_UI_MARKER_COMBO_BOX_H
