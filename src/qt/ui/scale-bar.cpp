// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * ScaleBar — Simple scale widget that shows the range in discrete blocks
 */
/*
 * Authors:
 *   Michael Kowalski
 *
 * Copyright (C) 2025 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "scale-bar.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>

namespace Linea::UI {

namespace {

constexpr int MIN_BLOCK_SIZE = 3;
constexpr int BLOCK_GAP = 1;

// One half of the symmetric log ramp: fraction in [0,1] maps to a
// magnitude in [origin, endpoint], linearly when that side is degenerate.
double rampToValue(double fraction, double origin, double endpoint) {
    if (endpoint <= origin) return endpoint * fraction;
    return origin * std::pow(endpoint / origin, fraction);
}

double rampToFraction(double magnitude, double origin, double endpoint) {
    if (endpoint <= origin) return endpoint > 0 ? magnitude / endpoint : 0;
    return std::log(std::max(magnitude, origin) / origin) / std::log(endpoint / origin);
}

} // namespace

ScaleBar::ScaleBar(QWidget* parent)
    : QWidget(parent) {
    setObjectName("ScaleBar");
    setAttribute(Qt::WA_TranslucentBackground, true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(20); // Ensure minimum height
    setMouseTracking(true);
}

void ScaleBar::setMinimum(double min) {
    if (_minimum != min) {
        _minimum = min;
        update();
    }
}

void ScaleBar::setMaximum(double max) {
    if (_maximum != max) {
        _maximum = max;
        update();
    }
}

void ScaleBar::setValue(double value) {
    _mixedMode = false;
    value = qBound(_minimum, value, _maximum);
    if (!qFuzzyCompare(_value, value)) {
        _value = value;
        update();
        Q_EMIT valueChanged(_value);
    }
}

void ScaleBar::setRange(double min, double max) {
    setMinimum(min);
    setMaximum(max);
}

void ScaleBar::setMaxBlockCount(int n) {
    n = qBound(0, n, 1000);
    if (_blockCount != n) {
        _blockCount = n;
        update();
    }
}

void ScaleBar::setBlockHeight(int height) {
    if (_blockHeight != height) {
        _blockHeight = height;
        update();
    }
}

void ScaleBar::setLogarithmic(bool logarithmic) {
    if (_logarithmic != logarithmic) {
        _logarithmic = logarithmic;
        update();
    }
}

void ScaleBar::setSingleStep(double step) {
    if (_singleStep != step) {
        _singleStep = step;
        update();
    }
}

// Smallest magnitude the mirrored log ramps start from: singleStep, so the
// innermost selectable values sit about one step away from zero.
double ScaleBar::logMagnitudeOrigin() const {
    return std::max(_singleStep, 1e-9);
}

// The scale mirrors about zero when the range straddles it: the bar's
// center maps to zero and each half ramps out to that side's endpoint.
bool ScaleBar::symmetricLog() const {
    return _logarithmic && _minimum < 0 && _maximum > 0;
}

// Smallest positive value fed to the log function: singleStep for
// zero-inclusive ranges, or the minimum itself when it's already positive.
// Zero when the log scale is degenerate and linear mapping must be used.
double ScaleBar::logOrigin() const {
    if (!_logarithmic) return 0;
    double origin = _minimum > 0 ? _minimum : logMagnitudeOrigin();
    if (_maximum <= origin) return 0;
    return origin;
}

double ScaleBar::valueToFraction(double value) const {
    auto range = _maximum - _minimum;
    if (range <= 0) return 0;
    if (symmetricLog()) {
        // magnitudes below the origin collapse onto the zero position
        auto origin = logMagnitudeOrigin();
        return value > 0 ? 0.5 + 0.5 * rampToFraction(value, origin, _maximum)
                         : 0.5 - 0.5 * rampToFraction(-value, origin, -_minimum);
    }
    if (double origin = logOrigin()) {
        if (value <= _minimum) return 0;
        // positive values below the origin collapse onto the zero position
        return std::log(std::max(value, origin) / origin) / std::log(_maximum / origin);
    }
    return (value - _minimum) / range;
}

double ScaleBar::fractionToValue(double fraction) const {
    if (symmetricLog()) {
        // the bar's center is zero, then magnitudes jump in at the log
        // origin on each side and grow out to their endpoints
        auto origin = logMagnitudeOrigin();
        if (fraction == 0.5) return 0;
        return fraction > 0.5 ? rampToValue(2 * fraction - 1, origin, _maximum)
                              : -rampToValue(1 - 2 * fraction, origin, -_minimum);
    }
    if (double origin = logOrigin()) {
        // fraction zero is exactly the minimum — zero stays a valid first
        // value, then positive values jump in at the log origin and grow
        if (fraction <= 0) return _minimum;
        return origin * std::pow(_maximum / origin, fraction);
    }
    return _minimum + fraction * (_maximum - _minimum);
}

void ScaleBar::setMixedMode(bool mixed) {
    if (_mixedMode != mixed) {
        _mixedMode = mixed;
        update();
    }
}

void ScaleBar::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    // Force widget to have visible size
    if (height() < 1 || width() < 1) {
        return;
    }

    drawScale(&painter, _mixedMode);
}

void ScaleBar::changeEvent(QEvent* event) {
    if (event->type() == QEvent::EnabledChange) {
        update();
    }
    QWidget::changeEvent(event);
}

void ScaleBar::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        _isDragging = true;
        setValueFromPosition(event->position().x());
    }
}

void ScaleBar::mouseMoveEvent(QMouseEvent* event) {
    if (_isDragging && (event->buttons() & Qt::LeftButton)) {
        setValueFromPosition(event->position().x());
    }
}

void ScaleBar::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        _isDragging = false;
    }
}

void ScaleBar::wheelEvent(QWheelEvent* event) {
    auto range = _maximum - _minimum;
    if (range <= 0) return;

    // growth direction: up or right
    auto delta = std::abs(event->angleDelta().x()) > std::abs(event->angleDelta().y())
                     ? -event->angleDelta().x()
                     : event->angleDelta().y();

    // Convert delta to a fraction-of-range change — identical to the linear
    // range/100 step in linear mode, and a log-space step in logarithmic mode
    auto fraction = valueToFraction(_value) + delta / 100.0;
    setValue(fractionToValue(fraction));
}

QSize ScaleBar::sizeHint() const {
    return QSize(100, _blockHeight + 4);
}

QBrush ScaleBar::createStripeBrush(const QColor& color) {
    // Create a diagonal stripe pattern
    QPixmap stripePixmap(18, 18);
    stripePixmap.fill(Qt::transparent);

    QPainter stripePainter(&stripePixmap);
    stripePainter.setPen(QPen(color, 2.0));
    stripePainter.setRenderHint(QPainter::Antialiasing, true);

    // Draw diagonal lines
    for (int i = -9; i < 27; i += 6) {
        stripePainter.drawLine(i, 0, i + 18, 18);
    }

    stripePainter.end();
    return QBrush(stripePixmap);
}

void ScaleBar::drawScale(QPainter* painter, bool stripped) {
    const int width = this->width();
    const int height = this->height();

    if (width < MIN_BLOCK_SIZE || height < MIN_BLOCK_SIZE) return;

    auto range = _maximum - _minimum;
    if (range <= 0) return;

    auto selectedColor = getSelectedColor();
    auto unselectedColor = getUnselectedColor();

    auto padding = height > _blockHeight ? (height - _blockHeight) / 2 : 0;
    auto position = valueToFraction(_value);

    const int y = padding;
    const int blockHeight = height - 2 * padding;

    auto n = _blockCount;
    if (n > 1) {
        auto blockWidth = width / n - BLOCK_GAP;
        while (blockWidth < MIN_BLOCK_SIZE) {
            n /= 2;
            if (!n) return;
            blockWidth = width / n;
        }

        for (int i = 0; i < n; ++i) {
            double idx = i;
            auto x0 = idx * width / n;
            auto x1 = (idx + 1) * width / n;
            auto rect = QRectF(x0, y, x1 - x0 - 1, blockHeight);
            auto pos = (x0 + x1) / 2.0 / width;
            // draw blocks and block placeholders
            auto& color = position >= pos ? selectedColor : unselectedColor;

            if (stripped) {
                // Draw diagonal stripes
                painter->fillRect(rect, createStripeBrush(color));
            } else {
                painter->fillRect(rect, color);
            }
        }
    } else {
        // Continuous mode (n == 0 or n == 1)
        int x0 = 0;
        int len = width * position;
        // draw one block only
        if (position > 0) {
            // selected portion
            auto rect = QRect(x0, y, len, blockHeight);
            if (stripped) {
                painter->fillRect(rect, createStripeBrush(selectedColor));
            } else {
                painter->fillRect(rect, selectedColor);
            }
        }
        if (position < 1) {
            // gray bar
            auto rect = QRect(x0 + len, y, width - len, blockHeight);
            if (stripped) {
                painter->fillRect(rect, createStripeBrush(unselectedColor));
            } else {
                painter->fillRect(rect, unselectedColor);
            }
        }
        // mark zero's location with a 1px transparent gap when the range
        // straddles it, even where the selected fill covers the position
        if (_minimum < 0 && _maximum > 0) {
            auto zeroX = qRound(width * valueToFraction(0));
            painter->setCompositionMode(QPainter::CompositionMode_Clear);
            painter->fillRect(zeroX, y, 1, blockHeight, Qt::transparent);
            painter->setCompositionMode(QPainter::CompositionMode_SourceOver);
        }
    }
}

void ScaleBar::setValueFromPosition(double x) {
    x = qBound(0.0, x, static_cast<double>(width()));
    auto w = width();
    if (w <= 0) return;

    // Snap to block boundaries in fraction space, so snapping follows the
    // visual blocks in both linear and logarithmic coordinates.
    double fraction = x / w;
    if (_blockCount > 0) {
        double step = _blockCount > 1 ? 1.0 / _blockCount : 1.0;
        double mod = fmod(fraction, step);
        fraction -= mod;
        if (mod > step / 4) {
            fraction += step;
        }
    }
    // snap within half a pixel of the center onto the zero slot
    if (symmetricLog() && std::abs(fraction - 0.5) <= 0.5 / w) {
        fraction = 0.5;
    }

    setValue(fractionToValue(fraction));
}

QColor ScaleBar::getSelectedColor() const {
    auto group = isEnabled() ? QPalette::Active : QPalette::Disabled;
    // When disabled, use a muted color instead of the accent/highlight
    return palette().color(group, QPalette::Accent);
}

QColor ScaleBar::getUnselectedColor() const {
    auto group = isEnabled() ? QPalette::Active : QPalette::Disabled;
    return palette().color(group, QPalette::Mid);
}

} // namespace Linea::UI
