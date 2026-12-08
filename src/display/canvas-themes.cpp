// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * CanvasThemes — predefined canvas colors loaded from canvas-themes.css.
 */

#include "canvas-themes.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>

#include "object/sp-namedview.h"

namespace Inkscape {

namespace {

/// Field name in the css file -> member of CanvasThemeColors
const QHash<QString, Colors::Color CanvasThemeColors::*>& themeFields() {
    static const QHash<QString, Colors::Color CanvasThemeColors::*> fields = {
        {"page", &CanvasThemeColors::page},   {"border", &CanvasThemeColors::border},
        {"desk", &CanvasThemeColors::desk},   {"grid", &CanvasThemeColors::grid},
        {"guide", &CanvasThemeColors::guide}, {"guide-hi", &CanvasThemeColors::guideHi},
    };
    return fields;
}

/**
 * Fill a CanvasThemeColors (pre-populated with defaults) from one
 * `.selector { name: color; ... }` block in the css text.
 */
CanvasThemeColors parseTheme(const QString& css, const QString& selector) {
    CanvasThemeColors colors;

    static const QRegularExpression declRe(R"(([\w-]+)\s*:\s*([^;]+))");
    const QRegularExpression blockRe('\\' + selector + "\\s*\\{([^}]*)\\}");

    auto block = blockRe.match(css);
    if (!block.hasMatch()) {
        return colors;
    }

    auto decls = declRe.globalMatch(block.captured(1));
    while (decls.hasNext()) {
        auto decl = decls.next();
        auto field = themeFields().value(decl.captured(1));
        if (!field) {
            continue;
        }
        if (auto color = Colors::Color::parse(decl.captured(2).trimmed().toStdString())) {
            colors.*field = *color;
        }
    }
    return colors;
}

CanvasThemeColors loadTheme(const QString& selector) {
    QFile file(":/styles/canvas-themes.css");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return parseTheme(QString::fromUtf8(file.readAll()), selector);
    }
    g_warning("Failed to load canvas-themes.css, using built-in defaults");
    return CanvasThemeColors{};
}

} // anonymous namespace

const CanvasThemeColors& canvasThemeColors(CanvasTheme theme) {
    static const CanvasThemeColors light = loadTheme(".light");
    static const CanvasThemeColors dark = loadTheme(".dark");
    return theme == CanvasTheme::Dark ? dark : light;
}

} // namespace Inkscape
