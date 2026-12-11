// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Color picker button with ColorPickerPanel popup
 */

#ifndef LINEA_UI_COLOR_PICKER_H
#define LINEA_UI_COLOR_PICKER_H

#include <QPushButton>
#include <QString>
#include <QWidget>
#include <memory>
#include <sigc++/signal.h>

#include "colors/color.h"
#include "popup-menu.h"
#include "ui/operation-blocker.h"

class SPDesktop;

namespace Linea {
class Swatch;
}

namespace Linea::UI {
class ColorHolder;
}

namespace Linea::UI {

class ColorPreview;
class ColorPickerPanel;

class ColorPicker : public QPushButton {
    Q_OBJECT

public:
    explicit ColorPicker(QWidget* parent = nullptr);

    ColorPicker(SPDesktop* desktop, QString title, QString tip, const Inkscape::Colors::Color& initial, bool undo,
                bool use_transparency = true, QWidget* parent = nullptr);
    ~ColorPicker() override;

    void setColor(const Inkscape::Colors::Color& color);
    void open();
    void close();
    void setTitle(QString title);
    void setIcon(const QString& icon_name);
    void setDesktop(SPDesktop* desktop);
    void setUndo(bool undo);
    void setUseTransparency(bool use_transparency);
    // Show a document-swatch strip in the popup; swatch clicks come out on
    // signalSwatchClicked instead of changing the color.
    void showSwatches(bool show);

    Inkscape::Colors::Color getCurrentColor() const;

    sigc::connection connectChanged(sigc::slot<void(const Inkscape::Colors::Color&)> slot);
    sigc::signal<void(void)> signalOpenPopup();
    sigc::signal<void(void)> signalClosePopup();
    sigc::signal<void(const Linea::Swatch&)>& signalSwatchClicked() { return _signal_swatch; }

protected:
    void changeEvent(QEvent* event) override;

Q_SIGNALS:
    void colorChanged(Inkscape::Colors::Color color);

private:
    void init();
    void onSelectedColorChanged();
    void onColorChanged(const Inkscape::Colors::Color& color);
    void constructPopup();
    void setPreview(std::uint32_t rgba);
    std::uint32_t displayRgba() const;

    SPDesktop* _desktop = nullptr;
    ColorPreview* _preview = nullptr;
    std::uint32_t _previewRgba = 0;
    QString _title;
    sigc::signal<void(const Inkscape::Colors::Color&)> _changed_signal;
    bool _undo = false;
    OperationBlocker _update;
    bool _use_transparency = true;
    std::shared_ptr<ColorHolder> _colors;
    PopupMenu* _popup = nullptr;
    ColorPickerPanel* _color_selector = nullptr;
    sigc::signal<void(void)> _signal_open;
    sigc::signal<void(void)> _signal_close;
    sigc::signal<void(const Linea::Swatch&)> _signal_swatch;
    bool _show_swatches = false;
};

} // namespace Linea::UI

#endif // LINEA_UI_COLOR_PICKER_H
