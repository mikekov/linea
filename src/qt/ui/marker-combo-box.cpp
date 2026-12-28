// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * MarkerComboBox — button with popup for selecting stroke markers
 */

#include "marker-combo-box.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QToolButton>
#include <cmath>

#include "document.h"
#include "helper/stock-items.h"
#include "io/resource.h"
#include "linked-number-pair.h"
#include "number-edit.h"
#include "object/sp-defs.h"
#include "object/sp-marker-loc.h"
#include "object/sp-marker.h"
#include "object/sp-root.h"
#include "popup-menu.h"
#include "simple-grid.h"
#include "spin-scale.h"
#include "svg/css-ostringstream.h"
#include "theme.h"
#include "ui_marker-combo-box.h"
#include "util/object-renderer.h"
#include "util/static-doc.h"
#include "widget-utils.h"

namespace Linea::UI {

namespace {

constexpr int ITEM_WIDTH = 32;
constexpr int ITEM_HEIGHT = 22;
constexpr int ITEM_GAP = 4;

// Render a "no marker" placeholder image showing a horizontal line with end caps
QImage createNoMarkerImage(int width, int height, qreal dpr, int location) {
    QImage img(
        std::lround(width * dpr), std::lround(height * dpr),
        QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(128, 128, 128), 2.0));

    double midY = height / 2.0;
    const double pad = 5.0;
    p.drawLine(QPointF(pad, midY), QPointF(width - pad, midY));

    double h = 5.0;
    if (location == SP_MARKER_LOC_START) {
        p.drawLine(QPointF(pad, midY - h), QPointF(pad, midY + h));
    } else if (location == SP_MARKER_LOC_END) {
        p.drawLine(QPointF(width - pad, midY - h), QPointF(width - pad, midY + h));
    }
    p.end();
    return img;
}

SPMarker* findMarker(SPDocument* document, const std::string& markerId) {
    if (!document || markerId.empty()) return nullptr;

    auto defs = document->getDefs();
    if (!defs) return nullptr;

    for (auto& child : defs->children) {
        if (auto marker = cast<SPMarker>(&child)) {
            auto id = marker->getId();
            if (id && markerId == id) return marker;
        }
    }
    return nullptr;
}

std::string getAttrib(SPMarker* marker, const char* attrib) {
    auto value = marker->getAttribute(attrib);
    return value.str();
}

double getAttribNum(SPMarker* marker, const char* attrib, double defaultValue = 0) {
    auto val = getAttrib(marker, attrib);
    return val.empty() ? defaultValue : strtod(val.c_str(), nullptr);
}

} // namespace

// --- MarkerComboBox ---

MarkerComboBox::MarkerComboBox(const std::string& id, int loc, QWidget* parent)
    : QWidget(parent)
    , _comboId(id)
    , _loc(loc) {
    construct();
}

MarkerComboBox::~MarkerComboBox() = default;

void MarkerComboBox::construct() {
    auto layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    _button = new QPushButton(this);
    _button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    _button->setMinimumSize(40, 24);
    _button->setMaximumSize(240, 24);
    layout->addWidget(_button);

    if (_loc == SP_MARKER_LOC_START) {
        _button->setToolTip(tr("Start marker is drawn on the first node of a path"));
    } else if (_loc == SP_MARKER_LOC_MID) {
        _button->setToolTip(
            tr("Middle markers are drawn on every node except the first and last"));
    } else if (_loc == SP_MARKER_LOC_END) {
        _button->setToolTip(tr("End marker is drawn on the last node of a path"));
    }

    _sandbox = Linea::ink_markers_preview_doc(_comboId);

    buildPopup();
    updateScaleLinkIcon();
    connectSignals();
    initMarkerList();
    updateButtonPreview();
}

void MarkerComboBox::buildPopup() {
    _popup = new PopupMenu(this);
    _popupUi = std::make_unique<Ui::MarkerPopup>();
    _popupContent = new QWidget();
    _popupUi->setupUi(_popupContent);
    if (_loc == SP_MARKER_LOC_START) {
        _popupUi->titleLabel->setText(tr("Start Marker"));
    } else if (_loc == SP_MARKER_LOC_MID) {
        _popupUi->titleLabel->setText(tr("Middle Marker"));
    } else if (_loc == SP_MARKER_LOC_END) {
        _popupUi->titleLabel->setText(tr("End Marker"));
    }
    _popupUi->removeMarkerButton->setFixedSize(defaultButtonSize);

    _docView.grid = _popupUi->docMarkerGrid;
    _docView.label = _popupUi->docMarkersLabel;
    _capView.grid = _popupUi->capGrid;
    _capView.label = _popupUi->capsLabel;
    _stockView.grid = _popupUi->markerGrid;
    _stockView.label = _popupUi->markersLabel;
    for (auto view : allViews()) {
        setupMarkerGrid(view);
    }

    // Everything below the expander — preview, name, parameters —
    // collapses as one section; containers animate in sync
    setupCollapsibleSection(
        _popupUi->paramsExpander, {_popupUi->previewBox, _popupUi->propsContainer},
        "/marker-combo-box/params_expanded", true);

    _popup->setContent(_popupContent);

    // Opacity editor gets its own popup, opened by the transparency button;
    // reparenting the .ui widgets moves them out of the properties grid
    _opacityPopup = new PopupMenu(this);
    auto opacityContent = new QWidget();
    auto opacityLayout = new QVBoxLayout(opacityContent);
    opacityLayout->setContentsMargins(0, 0, 0, 0);
    opacityLayout->setSpacing(4);
    opacityLayout->addWidget(_popupUi->opacityLabel);
    opacityLayout->addWidget(_popupUi->opacity);
    _opacityPopup->setContent(opacityContent);

    // Open popup on button click
    disconnect(_button, &QPushButton::clicked, this, nullptr);
    connect(_button, &QPushButton::clicked, this, [this]() {
        if (!_isUpToDate) refreshAfterModified();
        auto scoped(_update.block());
        auto marker = getCurrentMarker();
        syncGridSelection(marker);
        updateWidgetsFromMarker(marker);
        updatePreview();
        _popup->showBelowWidget(_button);
    });
}

void MarkerComboBox::setupMarkerGrid(MarkerGridView* view) {
    auto grid = view->grid;
    grid->setCellSize(ITEM_WIDTH, ITEM_HEIGHT);
    grid->setShowGap(false);
    grid->setGap(ITEM_GAP, ITEM_GAP);
    grid->setSelectable(true);
    grid->setHoverEnabled(true);
    grid->setHasFrame(true);
    if (grid != _popupUi->markerGrid) {
        int h = grid == _popupUi->docMarkerGrid ? 2 * ITEM_HEIGHT + ITEM_GAP : ITEM_HEIGHT;
        grid->setFixedHeight(h + 2);
    }

    // Set up the draw callback for marker cells
    grid->setDrawFunc(
        [this, view](
            QPainter* painter, std::uint32_t index, const Geom::IntRect& rect, bool selected) {
            if (index >= view->items.size()) return;

            auto& item = view->items[index];
            auto marker = findMarker(item.source, item.id);

            QImage img = marker ? renderMarker(marker, rect.width(), rect.height())
                                : renderNoMarker(rect.width(), rect.height());

            QRect qr(rect.left(), rect.top(), rect.width(), rect.height());
            if (selected) {
                painter->fillRect(qr, view->grid->palette().highlight());
            }
            painter->drawImage(qr, img);
        });

    grid->setTooltipFunc([this, view](int index) -> QString {
        if (index < 0 || static_cast<size_t>(index) >= view->items.size()) return {};
        auto& item = view->items[index];
        if (item.id == "none") return tr("No marker");
        QString prefix = item.stock ? tr("Stock marker:") : tr("Document marker:");
        return prefix + "\n" + QString::fromStdString(item.label);
    });

    // Grid selection: one logical selection across all grids,
    // so selecting a cell in one grid clears the others
    connect(grid, &SimpleGrid::cellSelected, this, [this, view](int) {
        if (_update.pending()) return;
        for (auto other : allViews()) {
            if (other != view) {
                other->grid->setSelectedCell(-1);
            }
        }
        Q_EMIT markerChanged();
    });

    connect(grid, &SimpleGrid::cellOpened, this, [this](int) {
        if (_update.pending()) return;
        Q_EMIT markerChanged();
    });
}

void MarkerComboBox::connectSignals() {
    // Opacity popup
    connect(_popupUi->transparencyButton, &QToolButton::clicked, this, [this]() {
        _opacityPopup->showLeftOfWidget(_popupUi->transparencyButton);
    });

    // Clear marker
    connect(_popupUi->removeMarkerButton, &QToolButton::clicked, this, [this]() {
        for (auto view : allViews()) {
            view->grid->setSelectedCell(-1);
        }
        _currentMarkerId.clear();
        updateButtonPreview();
        updatePreview();
        // _popup->hide();
        Q_EMIT markerChanged();
    });

    // Edit marker
    connect(_popupUi->editButton, &QToolButton::clicked, this, [this]() {
        _popup->hide();
        Q_EMIT editRequested();
    });

    // Scale
    connect(_popupUi->scalePair->first(), &NumberEdit::valueChanged, this, [this](double) {
        setScale(true);
    });
    connect(_popupUi->scalePair->second(), &NumberEdit::valueChanged, this, [this](double) {
        setScale(false);
    });
    connect(_popupUi->scalePair, &LinkedNumberPair::linkToggled, this, [this](bool checked) {
        if (_update.pending()) return;
        _scaleLinked = checked;
        sp_marker_set_uniform_scale(getActiveDocumentMarker(), _scaleLinked);
    });
    connect(_popupUi->scaleWithStroke, &QCheckBox::toggled, this, [this](bool checked) {
        if (_update.pending()) return;
        sp_marker_scale_with_stroke(getActiveDocumentMarker(), checked);
    });

    // Orientation
    connect(_popupUi->orientAutoRev, &QPushButton::toggled, this, [this](bool checked) {
        if (checked) setOrientation(false, "auto-start-reverse");
    });
    connect(_popupUi->orientAuto, &QPushButton::toggled, this, [this](bool checked) {
        if (checked) setOrientation(false, "auto");
    });
    connect(_popupUi->orientAngle, &QPushButton::toggled, this, [this](bool checked) {
        if (!checked) return;
        Linea::CSSOStringStream os;
        os << _popupUi->angle->value();
        setOrientation(true, os.str().c_str());
    });
    connect(_popupUi->angle, &NumberEdit::valueChanged, this, [this](double angle) {
        if (_update.pending() || !_popupUi->angle->isEnabled()) return;
        Linea::CSSOStringStream os;
        os << angle;
        sp_marker_set_orient(getActiveDocumentMarker(), os.str().c_str());
    });
    connect(_popupUi->flipHorz, &QPushButton::clicked, this, [this]() {
        sp_marker_flip_horizontally(getActiveDocumentMarker());
    });

    // Offset
    auto setOffset = [this]() {
        if (_update.pending()) return;
        sp_marker_set_offset(
            getActiveDocumentMarker(), _popupUi->offsetX->value(), _popupUi->offsetY->value());
    };
    connect(_popupUi->offsetX, &NumberEdit::valueChanged, this, setOffset);
    connect(_popupUi->offsetY, &NumberEdit::valueChanged, this, setOffset);

    // Opacity
    connect(_popupUi->opacity, &SpinScale::valueChanged, this, [this](double alpha) {
        if (_update.pending()) return;
        sp_marker_set_opacity(getActiveDocumentMarker(), alpha);
    });
}

void MarkerComboBox::setOrientation(bool enableAngle, const char* value) {
    if (_update.pending()) return;
    _popupUi->angle->setEnabled(enableAngle);
    sp_marker_set_orient(getActiveDocumentMarker(), value);
}

void MarkerComboBox::setScale(bool changeWidth) {
    if (_update.pending()) return;

    auto marker = getActiveDocumentMarker();
    if (!marker) return;

    auto sx = _popupUi->scalePair->first()->value();
    auto sy = _popupUi->scalePair->second()->value();
    auto width = getAttribNum(marker, "markerWidth");
    auto height = getAttribNum(marker, "markerHeight");

    if (_scaleLinked && width > 0.0 && height > 0.0) {
        auto scoped(_update.block());
        if (changeWidth) {
            sy = height * (sx / width);
            _popupUi->scalePair->second()->setValue(sy);
        } else {
            sx = width * (sy / height);
            _popupUi->scalePair->first()->setValue(sx);
        }
    }
    sp_marker_set_size(marker, sx, sy);
}

void MarkerComboBox::updateScaleLinkIcon() {
    _popupUi->scalePair->setLinked(_scaleLinked);
}

// --- Document / marker list ---

void MarkerComboBox::setDocument(SPDocument* doc) {
    if (_document == doc) return;

    _modifiedConnection.disconnect();
    _document = doc;

    if (_document) {
        _modifiedConnection =
            _document->getDefs()->connectModified([this](SPObject*, unsigned int) {
                _isUpToDate = false;
                if (_popup->isVisible()) {
                    updateButtonPreview();
                    updatePreview();
                } else {
                    updateButtonPreview();
                }
            });
    }

    _currentMarkerId.clear();
    refreshAfterModified();
}

void MarkerComboBox::setCurrent(SPObject* marker) {
    _currentMarkerId = marker ? marker->getId().str() : "";

    if (_popup->isVisible()) {
        if (!_isUpToDate) {
            refreshAfterModified();
        }
        auto sp_marker = cast<SPMarker>(marker);
        auto scoped(_update.block());
        updateWidgetsFromMarker(sp_marker);
        updatePreview();
        syncGridSelection(sp_marker);
    }
    updateButtonPreview();
}

void MarkerComboBox::initMarkerList() {
    // Note: each cache_static_doc call site maintains its own cache,
    // so the two libraries must be loaded through separate call sites, not a loop
    const auto markersDoc = Linea::Util::cache_static_doc([] {
        using namespace Linea::IO::Resource;
        auto source = get_path_string(SYSTEM, MARKERS, "markers.svg");
        return SPDocument::createNewDoc(source.c_str());
    });

    if (markersDoc) {
        _stockView.items = loadMarkerItems(markersDoc, true);
    }

    // caps apply to path ends only — skip them entirely for middle markers,
    // leaving the section empty so rebuildGrids() hides it
    if (_loc != SP_MARKER_LOC_MID) {
        const auto capsDoc = Linea::Util::cache_static_doc([] {
            using namespace Linea::IO::Resource;
            auto source = get_path_string(SYSTEM, MARKERS, "caps.svg");
            return SPDocument::createNewDoc(source.c_str());
        });

        if (capsDoc) {
            _capView.items = loadMarkerItems(capsDoc, true);
        }
    }
    refreshAfterModified();
}

std::vector<SPMarker*> MarkerComboBox::getMarkerList(SPDocument* source) {
    std::vector<SPMarker*> list;
    if (!source) return list;

    auto defs = source->getDefs();
    if (!defs) return list;

    for (auto& child : defs->children) {
        if (auto marker = cast<SPMarker>(&child)) {
            list.push_back(marker);
        }
    }
    return list;
}

std::vector<MarkerComboBox::MarkerItem>
MarkerComboBox::loadMarkerItems(SPDocument* source, bool stock) {
    std::vector<MarkerItem> items;
    for (auto m : getMarkerList(source)) {
        auto repr = m->getRepr();
        const char* markid = repr->attribute("inkscape:stockid").data();
        if (!markid) markid = repr->attribute("id").data();

        MarkerItem item;
        item.source = source;
        if (auto id = repr->attribute("id").data()) {
            item.id = id;
        }
        item.label = markid ? markid : "";
        item.stock = stock;

        items.push_back(std::move(item));
    }
    return items;
}

void MarkerComboBox::rebuildGrids() {
    for (auto view : allViews()) {
        view->grid->setCellCount(view->items.size());
        view->grid->invalidate();
        bool visible = !view->items.empty();
        view->grid->setVisible(visible);
        view->label->setVisible(visible);
    }
}

void MarkerComboBox::refreshAfterModified() {
    if (_update.pending()) return;

    auto scoped(_update.block());
    _docView.items = loadMarkerItems(_document, false);
    // the first cell is reserved for "no marker" —
    // selecting it removes the marker (getActiveMarkerUri maps it to "none")
    // MarkerItem none;
    // none.id = "none";
    // none.label = "No marker";
    // _docView.items.insert(_docView.items.begin(), std::move(none));
    rebuildGrids();
    updateButtonPreview();
    updatePreview();
    _isUpToDate = true;
}

// --- Rendering ---

QImage MarkerComboBox::renderMarker(
    SPMarker* marker, int width, int height, double scale,
    std::optional<uint32_t> checkerboard) {
    if (!marker || !_sandbox) return renderNoMarker(width, height);

    qreal dpr = devicePixelRatioF();

    Linea::Drawing drawing;
    unsigned visionkey = SPItem::display_key_new(1);
    drawing.setRoot(
        _sandbox->getRoot()->invoke_show(drawing, visionkey, SP_ITEM_SHOW_DISPLAY));

    QColor fg = isDarkTheme() ? Qt::white : Qt::black;
    // pixel_size is in logical pixels; create_marker_image multiplies by device_scale
    // internally
    auto surface = Linea::create_marker_image(
        _comboId, _sandbox.get(), fg, {width, height}, marker->getId().data(),
        marker->document, drawing, checkerboard, true, scale, std::lround(dpr), false);

    _sandbox->getRoot()->invoke_hide(visionkey);

    if (!surface) return renderNoMarker(width, height);

    // Convert Cairo surface to QImage
    surface->flush();
    auto data = surface->get_data();
    int w = surface->get_width();
    int h = surface->get_height();
    QImage img(data, w, h, surface->get_stride(), QImage::Format_ARGB32_Premultiplied);
    img = img.copy(); // detach from Cairo memory
    img.setDevicePixelRatio(dpr);
    return img;
}

QImage MarkerComboBox::renderNoMarker(int width, int height) {
    qreal dpr = devicePixelRatioF();
    return createNoMarkerImage(width, height, dpr, _loc);
}

// --- UI updates ---

void MarkerComboBox::updateButtonPreview() {
    auto marker = getCurrentMarker();
    QImage img = marker ? renderMarker(marker, ITEM_WIDTH, ITEM_HEIGHT)
                        : renderNoMarker(ITEM_WIDTH, ITEM_HEIGHT);
    _button->setIcon(QIcon(QPixmap::fromImage(img)));
    _button->setIconSize(QSize(ITEM_WIDTH, ITEM_HEIGHT));
}

void MarkerComboBox::updatePreview() {
    auto marker = getCurrentMarker();
    if (!marker) {
        _popupUi->previewLabel->clear();
        _popupUi->markerName->clear();
        return;
    }

    /* checkerboard:
    auto backgnd = palette().color(QPalette::Base);
    // Convert Qt's 0xAARRGGBB to Inkscape's 0xRRGGBBAA
    auto qt_rgba = backgnd.rgba();
    guint32 ink_rgba = ((qt_rgba & 0x00ffffff) << 8) | (qt_rgba >> 24);
    */
    QImage img = renderMarker(marker, 200, 70, 2.6);
    _popupUi->previewLabel->setPixmap(QPixmap::fromImage(img));
    updateMarkerName();
}

void MarkerComboBox::updateMarkerName() {
    auto marker = getCurrentMarker();
    if (!marker) {
        _popupUi->markerName->clear();
        return;
    }

    auto id = marker->getId();
    if (!id) return;

    for (auto view : allViews()) {
        for (auto& item : view->items) {
            if (item.id == id) {
                _popupUi->markerName->setText(QString::fromStdString(item.label));
                return;
            }
        }
    }
}

void MarkerComboBox::updateWidgetsFromMarker(SPMarker* marker) {
    bool enabled = marker != nullptr;
    _popupUi->scalePair->setEnabled(enabled);
    _popupUi->scaleWithStroke->setEnabled(enabled);
    _popupUi->orientAutoRev->setEnabled(enabled);
    _popupUi->orientAuto->setEnabled(enabled);
    _popupUi->orientAngle->setEnabled(enabled);
    _popupUi->angle->setEnabled(enabled);
    _popupUi->flipHorz->setEnabled(enabled);
    _popupUi->offsetX->setEnabled(enabled);
    _popupUi->offsetY->setEnabled(enabled);
    _popupUi->opacity->setEnabled(enabled);
    _popupUi->transparencyButton->setEnabled(enabled);
    _popupUi->editButton->setEnabled(enabled);
    _popupUi->removeMarkerButton->setEnabled(enabled);

    if (!marker) return;

    _popupUi->scalePair->first()->setValue(getAttribNum(marker, "markerWidth"));
    _popupUi->scalePair->second()->setValue(getAttribNum(marker, "markerHeight"));

    auto units = getAttrib(marker, "markerUnits");
    _popupUi->scaleWithStroke->setChecked(units == "strokeWidth" || units.empty());

    auto aspect = getAttrib(marker, "preserveAspectRatio");
    _scaleLinked = aspect != "none";
    updateScaleLinkIcon();

    _popupUi->offsetX->setValue(getAttribNum(marker, "refX"));
    _popupUi->offsetY->setValue(getAttribNum(marker, "refY"));
    _popupUi->opacity->setValue(getAttribNum(marker, "fill-opacity", 100.0));

    auto orient = getAttrib(marker, "orient");
    _popupUi->angle->setValue(strtod(orient.c_str(), nullptr));

    if (orient == "auto-start-reverse") {
        _popupUi->orientAutoRev->setChecked(true);
        _popupUi->angle->setEnabled(false);
    } else if (orient == "auto") {
        _popupUi->orientAuto->setChecked(true);
        _popupUi->angle->setEnabled(false);
    } else {
        _popupUi->orientAngle->setChecked(true);
        _popupUi->angle->setEnabled(true);
    }
}

// --- Selection / queries ---

SPMarker* MarkerComboBox::getCurrentMarker() const {
    return findMarker(_document, _currentMarkerId);
}

// Select the cell showing the given marker, clearing all other grids.
// Document markers take priority: a stock marker copied into the document
// can carry the same id as its library original, and the first match wins.
void MarkerComboBox::syncGridSelection(SPMarker* marker) {
    auto id = marker ? marker->getId() : nullptr;
    bool found = false;
    for (auto view : allViews()) {
        int idx = -1;
        if (!found) {
            if (id) {
                for (size_t i = 0; i < view->items.size(); ++i) {
                    if (view->items[i].id == id) {
                        idx = static_cast<int>(i);
                        found = true;
                        break;
                    }
                }
                // } else if (view == &_docView && !view->items.empty()) {
                //     // no marker applied — the reserved "no marker" cell is the current
                //     state idx = 0; found = true;
            }
        }
        view->grid->setSelectedCell(idx);
    }
}

SPMarker* MarkerComboBox::getActiveDocumentMarker() {
    auto item = getSelectedItem();
    if (!item || item->id.empty()) return nullptr;

    if (item->stock) {
        std::string markurn = "urn:inkscape:marker:" + item->id;
        return cast<SPMarker>(get_stock_item(_document, markurn.c_str(), true));
    } else {
        return findMarker(_document, item->id);
    }
}

const MarkerComboBox::MarkerItem* MarkerComboBox::getSelectedItem() const {
    for (auto view : allViews()) {
        int idx = view->grid->selectedCell();
        if (idx >= 0 && static_cast<size_t>(idx) < view->items.size()) {
            return &view->items[idx];
        }
    }
    return nullptr;
}

std::pair<std::string, std::string> MarkerComboBox::getActiveMarkerUri() {
    auto item = getSelectedItem();
    if (!item) return {};

    if (item->id == "none") {
        return {"none", "none"};
    }
    if (item->id.empty()) return {};

    bool stockid = item->stock;
    std::string markurn = stockid ? "urn:inkscape:marker:" + item->id : item->id;
    auto mark = cast<SPMarker>(get_stock_item(_document, markurn.c_str(), stockid));
    if (!mark) return {};

    auto repr = mark->getRepr();
    auto id = repr->attribute("id").data();
    if (!id) return {};

    std::string markerId = id;
    std::string markerUri = "url(#" + markerId + ")";

    if (stockid) {
        repr->setAttribute("inkscape:collect", "always");
    }
    // adjust marker's attributes (or add missing ones) to stay in sync with marker tool
    sp_validate_marker(mark, _document);

    return {markerUri, markerId};
}

} // namespace Linea::UI
