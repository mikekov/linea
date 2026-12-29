// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * DashSelector — widget for selecting stroke dash patterns.
 */

#include "dash-selector.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <cmath>
#include <numeric>
#include <sstream>

#include "drawing-area.h"
#include "popup-menu.h"
#include "svg/css-ostringstream.h"
#include "ui_dash-selector.h"
#include "util/style-utils.h"

namespace Linea::UI {

namespace {

// Default custom pattern
const std::vector<double> DEFAULT_CUSTOM_PATTERN = {1, 2, 1, 4};
constexpr int ITEM_HEIGHT = 16;

// Helper to draw a dash pattern within a given rectangle
void drawDashPattern(QPainter& p, const QRect& rect, const std::vector<double>& pattern, const QColor& color,
                     double offset = 0.0, int penWidth = 2) {
    p.setPen(QPen(color, penWidth, Qt::SolidLine, Qt::FlatCap));

    if (pattern.empty()) {
        // Solid line
        p.drawLine(rect.left(), rect.center().y(), rect.right(), rect.center().y());
        return;
    }

    double total = 0;
    for (double d : pattern) {
        total += d;
    }
    if (total <= 0) return;

    double scale = 2.0; // Match Gtkmm/Cairo: 2 units = 1 pixel
    double y = rect.center().y();
    double patternLength = total * scale;
    double offsetPixels = offset * scale;
    int repetitions = static_cast<int>(std::ceil((rect.width() + offsetPixels) / patternLength)) + 1;

    bool isDash = true;
    double currentX = rect.left() - offsetPixels;

    for (int rep = 0; rep < repetitions && currentX < rect.right(); ++rep) {
        for (double dashValue : pattern) {
            double segLen = dashValue * scale;

            if (currentX + segLen < rect.left()) {
                currentX += segLen;
                isDash = !isDash;
                continue;
            }

            if (currentX < rect.left()) {
                segLen -= (rect.left() - currentX);
                currentX = rect.left();
            }
            if (currentX + segLen > rect.right()) {
                segLen = rect.right() - currentX;
            }

            if (isDash && segLen > 0) {
                p.drawLine(QPointF(currentX, y), QPointF(currentX + segLen, y));
            }

            currentX += dashValue * scale;
            isDash = !isDash;

            if (currentX >= rect.right()) break;
        }
    }
}

} // namespace

// ---------------------------------------------------------------------------
// DashPatternItem - internal implementation
// ---------------------------------------------------------------------------

class DashPatternItem : public QWidget {
    Q_OBJECT

public:
    explicit DashPatternItem(int index, DashSelector* selector, bool isCustom, const QString& label,
                             QWidget* parent = nullptr)
        : QWidget(parent)
        , _index(index)
        , _selector(selector)
        , _isCustom(isCustom)
        , _label(label) {
        setFixedHeight(ITEM_HEIGHT);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
    }

    void setSelected(bool selected) {
        if (_selected != selected) {
            _selected = selected;
            update();
        }
    }

    int index() const { return _index; }
    bool isSelected() const { return _selected; }

Q_SIGNALS:
    void clicked(int index);

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        if (_selected) {
            p.fillRect(rect(), palette().highlight());
            p.setPen(palette().highlightedText().color());
        } else if (_hovered) {
            p.fillRect(rect(), palette().alternateBase());
            p.setPen(palette().windowText().color());
        } else {
            p.setPen(palette().windowText().color());
        }

        // Draw label if present (e.g., "Custom"), otherwise draw pattern
        if (!_label.isEmpty()) {
            p.drawText(rect(), Qt::AlignCenter, _label);
        } else if (_selector && _index >= 0 && static_cast<size_t>(_index) < _selector->_dashPatterns.size()) {
            QRect r = rect().adjusted(4, 4, -4, -4);
            drawDashPattern(p, r, _selector->_dashPatterns[_index], p.pen().color());
        }
    }

    void mousePressEvent(QMouseEvent*) override { Q_EMIT clicked(_index); }

    void enterEvent(QEnterEvent*) override {
        _hovered = true;
        update();
    }

    void leaveEvent(QEvent*) override {
        _hovered = false;
        update();
    }

private:
    int _index;
    DashSelector* _selector;
    bool _isCustom;
    QString _label;
    bool _selected = false;
    bool _hovered = false;
};

// ---------------------------------------------------------------------------
// DashSelector
// ---------------------------------------------------------------------------

DashSelector::DashSelector(QWidget* parent)
    : QWidget(parent) {
    construct();
}

DashSelector::~DashSelector() = default;

void DashSelector::construct() {
    setObjectName("DashSelector");

    _dashButton = new QPushButton(this);
    _dashButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    _dashButton->setMinimumSize(60, 24);
    _dashButton->setMaximumHeight(24);
    _dashButton->setToolTip(tr("Select dash pattern"));
    _dashButton->setFocusPolicy(Qt::StrongFocus);
    setFocusProxy(_dashButton);
    _dashButton->installEventFilter(this);
    connect(_dashButton, &QPushButton::clicked, this, [this]() {
        if (_popup) {
            // Popup tracks the button's width, like a combo box
            _popupContent->setFixedWidth(_dashButton->width() - 25);
            _popup->showBelowWidget(_dashButton);
        }
    });

    // Dash preview area
    _dashArea = new DrawingArea(_dashButton);
    _dashArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    _dashArea->setAttribute(Qt::WA_TransparentForMouseEvents);
    _dashArea->setDrawCallback([this](QPainter* p, const QRect& rect) {
        QColor color = palette().windowText().color();
        if (!_placeholder.isEmpty()) {
            p->setPen(color);
            p->drawText(rect, Qt::AlignCenter, _placeholder);
        } else {
            drawDashPattern(*p, rect.adjusted(2, 2, -2, -2), _dashPattern, color, _offset, 2);
        }
    });

    auto buttonLayout = new QHBoxLayout(_dashButton);
    buttonLayout->setContentsMargins(4, 0, 4, 0);
    buttonLayout->setSpacing(0);
    buttonLayout->addWidget(_dashArea);
    auto iconLabel = new QLabel(_dashButton);
    iconLabel->setPixmap(QIcon(":/icons/pan-down").pixmap(16, 16));
    iconLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    buttonLayout->addWidget(iconLabel);

    auto layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(_dashButton);

    loadDashPatterns(); // Must load patterns BEFORE building popup grid
    buildPopupMenu();
    setDashPattern({}, 0.0);
}

void DashSelector::buildPopupMenu() {
    _popup = new PopupMenu(this);
    _popupUi = std::make_unique<Ui::DashSelectorPopup>();
    _popupContent = new QWidget();
    _popupUi->setupUi(_popupContent);

    createPatternGrid();

    _popup->setContent(_popupContent);
    _popup->installEventFilter(this);
}

void DashSelector::createPatternGrid() {
    auto placeholder = _popupUi->patternGridPlaceholder;
    auto gridLayout = new QGridLayout(placeholder);
    gridLayout->setContentsMargins(0, 0, 0, 0);
    gridLayout->setSpacing(2);

    // Build complete _dashPatterns list before creating items
    // This ensures indices match between _dashPatterns and _patternItems

    // Custom pattern always sits at the end of the list
    _customPos = static_cast<int>(_dashPatterns.size());
    _dashPatterns.push_back(DEFAULT_CUSTOM_PATTERN);

    // Now create items with stable indices
    int col = 0;
    int row = 0;
    for (size_t i = 0; i < _dashPatterns.size(); ++i) {
        bool isCustom = static_cast<int>(i) == _customPos;
        QString label = isCustom ? tr("Custom") : QString();
        auto item = new DashPatternItem(static_cast<int>(i), this, isCustom, label, placeholder);
        connect(item, &DashPatternItem::clicked, this, &DashSelector::onPatternItemClicked);
        gridLayout->addWidget(item, row, col);
        _patternItems.push_back(item);

        ++row;
    }
}

void DashSelector::loadDashPatterns() {
    _dashPatterns = load_dash_patterns();

    // Ensure solid line (empty pattern) is always first
    if (_dashPatterns.empty() || !_dashPatterns[0].empty()) {
        _dashPatterns.insert(_dashPatterns.begin(), {});
    }

    // Add defaults if still just solid
    if (_dashPatterns.size() <= 1) {
        _dashPatterns.insert(_dashPatterns.end(), {
                                                      {3, 3},
                                                      {1, 3},
                                                      {6, 3, 1, 3},
                                                      {6, 3, 1, 3, 1, 3},
                                                  });
    }
}

void DashSelector::setDashPattern(const std::vector<double>& dash, double offset) {
    auto scoped = _update.block();

    // Find matching pattern in _dashPatterns
    const double delta =
        std::accumulate(dash.begin(), dash.end(), 0.0) / (10000.0 * (dash.empty() ? 1.0 : dash.size()));

    int position = _customPos;
    for (size_t i = 0; i < _dashPatterns.size(); ++i) {
        if (std::equal(dash.begin(), dash.end(), _dashPatterns[i].begin(), _dashPatterns[i].end(),
                       [=](double a, double b) { return std::abs(a - b) < delta; })) {
            position = static_cast<int>(i);
            break;
        }
    }

    // An unmatched pattern is the user's custom pattern — keep it in the
    // custom slot so selecting "Custom" reapplies it
    if (position == _customPos && _customPos >= 0) {
        _dashPatterns[_customPos] = dash;
    }

    // Update selection visuals
    for (auto item : _patternItems) {
        item->setSelected(item->index() == position);
    }

    _dashPattern = dash;
    _offset = dash.empty() ? 0.0 : offset;

    updateButtonDisplay();
}

void DashSelector::updateButtonDisplay() {
    if (_dashArea) _dashArea->update();
}

void DashSelector::setPlaceholder(const QString& placeholder) {
    _placeholder = placeholder;
    updateButtonDisplay();
}

// Parse dash pattern from string
std::vector<double> DashSelector::parseDashPattern(const QString& input) {
    std::vector<double> output;
    if (input.isEmpty()) return output;

    std::istringstream stream(input.toStdString());
    while (stream) {
        double val;
        stream >> val;
        if (stream) {
            output.push_back(val);
        }
    }
    return output;
}

// Format dash pattern to string
QString DashSelector::formatDashPattern(const std::vector<double>& pattern) {
    if (pattern.empty()) return QString();

    Linea::CSSOStringStream ost;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (i > 0) ost << " ";
        // Trim float dust left by dash rescaling after stroke width changes
        // (2.9999999999 for what was 3); the stored value keeps full precision
        ost << std::round(pattern[i] * 1e6) / 1e6;
    }
    return QString::fromStdString(ost.str());
}

void DashSelector::paintEvent(QPaintEvent*) {}

void DashSelector::applyPatternIndex(int index) {
    for (auto item : _patternItems) {
        item->setSelected(item->index() == index);
    }

    // Every index has a backing pattern: _dashPatterns[_customPos] holds the
    // stored custom pattern (DEFAULT_CUSTOM_PATTERN until the user sets one)
    if (index >= 0 && static_cast<size_t>(index) < _dashPatterns.size()) {
        _dashPattern = _dashPatterns[index];
    }

    _offset = 0.0;

    updateButtonDisplay();
}

void DashSelector::onPatternItemClicked(int index) {
    auto scoped = _update.block();
    applyPatternIndex(index);
    _popup->hide();
    Q_EMIT dashChanged();
}

// Step to the previous/next pattern, driven by cursor keys. Applies
// immediately and updates the selection highlight; the popup stays as is.
void DashSelector::stepPattern(int direction) {
    if (_dashPatterns.empty()) {
        return;
    }

    int current = -1;
    for (auto item : _patternItems) {
        if (item->isSelected()) {
            current = item->index();
            break;
        }
    }

    const int last = static_cast<int>(_dashPatterns.size()) - 1;
    const int next = current < 0 ? (direction > 0 ? 0 : last) : std::clamp(current + direction, 0, last);
    if (next == current) {
        return;
    }

    auto scoped = _update.block();
    applyPatternIndex(next);
    Q_EMIT dashChanged();
}

bool DashSelector::eventFilter(QObject* watched, QEvent* event) {
    // Cursor keys change the style while the control has focus — on the
    // button when the popup is closed, on the popup window when it is open
    // (the pattern items are plain NoFocus widgets, so keys land there).
    if (event->type() == QEvent::KeyPress && (watched == _dashButton || watched == _popup)) {
        auto keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Up || keyEvent->key() == Qt::Key_Down) {
            stepPattern(keyEvent->key() == Qt::Key_Up ? -1 : 1);
            return true;
        }
        // Enter commits the (already applied) selection and closes the popup
        if (watched == _popup && (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter)) {
            _popup->hide();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace Linea::UI

#include "dash-selector.moc"
