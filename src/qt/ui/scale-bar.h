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

#ifndef LINEA_UI_SCALE_BAR_H
#define LINEA_UI_SCALE_BAR_H

#include <QWidget>

QT_BEGIN_NAMESPACE
class QMouseEvent;
class QWheelEvent;
QT_END_NAMESPACE

namespace Linea::UI {

/**
 * Simple scale widget that shows the range in discrete blocks.
 *
 * Supports mouse click and drag to set value, scroll wheel to adjust,
 * and customizable block count and block height.
 */
class ScaleBar : public QWidget {
    Q_OBJECT

public:
    explicit ScaleBar(QWidget* parent = nullptr);
    ~ScaleBar() override = default;

    void setMinimum(double min);
    void setMaximum(double max);
    void setValue(double value);
    void setRange(double min, double max);

    double minimum() const { return _minimum; }
    double maximum() const { return _maximum; }
    double value() const { return _value; }

    void setMaxBlockCount(int n);
    void setBlockHeight(int height);

    // Logarithmic scale coordinates: position maps to value exponentially
    // instead of linearly. Zero stays a valid first value; singleStep sets
    // the smallest positive value fed to the log function. For ranges
    // straddling zero the scale is mirrored: the bar's center is zero and
    // each half ramps out to its endpoint.
    bool logarithmic() const { return _logarithmic; }
    void setLogarithmic(bool logarithmic);

    double singleStep() const { return _singleStep; }
    void setSingleStep(double step);

    void setMixedMode(bool mixed);

Q_SIGNALS:
    void valueChanged(double value);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void changeEvent(QEvent* event) override;
    QSize sizeHint() const override;

private:
    void drawScale(QPainter* painter, bool stripped);
    void setValueFromPosition(double x);
    double valueToFraction(double value) const;
    double fractionToValue(double fraction) const;
    double logOrigin() const;
    double logMagnitudeOrigin() const;
    bool symmetricLog() const;
    QColor getSelectedColor() const;
    QColor getUnselectedColor() const;
    QBrush createStripeBrush(const QColor& color);

    double _minimum = 0.0;
    double _maximum = 100.0;
    double _value = 0.0;

    int _blockCount = 0;
    int _blockHeight = 10;
    double _singleStep = 1.0;
    bool _logarithmic = false;
    bool _mixedMode = false;

    bool _isDragging = false;
};

} // namespace Linea::UI

#endif // LINEA_UI_SCALE_BAR_H
