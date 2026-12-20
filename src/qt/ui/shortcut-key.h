// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A read-only field that captures a single keyboard shortcut.
 */

#ifndef LINEA_UI_SHORTCUT_KEY_H
#define LINEA_UI_SHORTCUT_KEY_H

#include <QKeySequence>
#include <QWidget>
#include <memory>

class QAction;
class QKeyEvent;

namespace Ui {
class ShortcutKey;
}

namespace Linea::UI {

/**
 * One shortcut capture field.
 *
 * Displays the recorded chord in native text and records a new one on
 * keypress — modifiers alone are ignored while waiting for the chord's key.
 * Escape and Return/Enter emit canceled()/accepted() and are never recorded,
 * with or without modifiers. A trailing warning icon flags binding conflicts
 * via setWarning(). The listening ring (setListening) marks the field that
 * currently captures input.
 */
class ShortcutKey : public QWidget {
    Q_OBJECT

public:
    explicit ShortcutKey(QWidget* parent = nullptr);
    ~ShortcutKey() override;

    QKeySequence shortcut() const { return _shortcut; }
    void setShortcut(const QKeySequence& seq);
    void clear();

    // Conflict row under the field — warning icon plus elided text naming
    // the clashes; empty tip hides it (its space is reserved).
    void setWarning(const QString& tip);

    // The ring marking the active capture field.
    void setListening(bool on);

    // Record a key press into the field; also used for keys forwarded from
    // the hosting popup window. Returns true when the key was consumed.
    bool handleKeyPress(QKeyEvent* ke);

Q_SIGNALS:
    void captured();    // the field's shortcut changed interactively (recorded or cleared)
    void activated();   // became the capture target (focus, click, or keypress)
    void deactivated(); // focus truly left the field (deferred check)
    void accepted();    // Return/Enter pressed unmodified
    void canceled();    // Escape pressed unmodified

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    std::unique_ptr<Ui::ShortcutKey> _ui;
    QAction* _clear = nullptr;
    QKeySequence _shortcut;
};

} // namespace Linea::UI

#endif // LINEA_UI_SHORTCUT_KEY_H
