// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Conversion utilities between Qt QFont and Pango font spec strings.
 */

#include "font-qt-bridge.h"

#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <array>
#include <cmath>
#include <pangomm/font.h>
#include <pangomm/fontdescription.h>

#include "font-factory.h"

namespace Linea {

namespace {
// Qt stretch percentages indexed by PangoStretch, from ultra-condensed to ultra-expanded.
constexpr std::array stretches = {50, 62, 75, 87, 100, 112, 125, 150, 200};

// The input is case-folded; generics always use Pango's substitution rules.
constexpr std::array generic_families = {
    "sans",       "sans-serif", "sans serif",   "serif",    "monospace",
    "cursive",    "fantasy",    "system-ui",    "ui-serif", "ui-sans-serif",
    "ui-rounded", "emoji",      "ui-monospace", "math",     "fangsong"};

// GUI-thread cache of Qt's canonical family names and validated Pango substitutions.
struct FontCache : QObject {
    FontCache() {
        // Qt changes invalidate the cache immediately; rebuilding waits until the next lookup.
        QObject::connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, this, [this] {
            valid = false;
            resolutions.clear();
        });
    }

    // Rebuild after either a Qt notification or a change to Pango's font-map serial.
    void refresh(unsigned currentSerial) {
        if (valid && serial == currentSerial) return;

        families.clear();
        resolutions.clear();
        auto available = QFontDatabase::families();
        for (const auto& family : available) {
            families.insert(family.toCaseFolded(), family);
        }
        auto system = QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
        fallback = families.value(system.toCaseFolded());
        if (fallback.isEmpty() && !available.isEmpty()) {
            fallback = available.front();
        }
        serial = currentSerial;
        valid = true;
    }

    unsigned serial = 0;
    bool valid = false;
    QHash<QString, QString> families;
    QHash<QString, QString> resolutions;
    QString fallback;
};
} // namespace

// The input is case-folded; generics always use Pango's substitution rules.
bool is_generic_family(const QString& name) {
    return std::find(generic_families.begin(), generic_families.end(), name) !=
           generic_families.end();
}

// Store the selected family and point size in Pango syntax; style attributes are not
// serialized here.
Glib::ustring qfont_to_pango_string(const QFont& font) {
    int pt = font.pointSize();
    if (pt <= 0) {
        pt = 12;
    }
    return Glib::ustring::compose("%1 %2", font.family().toStdString(), pt);
}

// Resolve generic, missing, and fallback-list requests before Qt measures or draws them.
// Only the returned QFont is changed; document/model family names remain untouched.
QFont resolve_qfont_families(QFont font) {
    auto families = font.families().join(',');
    if (families.isEmpty()) return font;

    auto font_map = FontFactory::get().get_font_map();
    auto serial = font_map->get_serial();
    static FontCache cache;
    cache.refresh(serial);

    auto name = families.trimmed().toCaseFolded();
    if (!families.contains(',') && !is_generic_family(name) &&
        cache.families.contains(families.toCaseFolded())) {
        return font;
    }

    auto key = font.toString() + '/' + QString::number(font.stretch());
    auto found = cache.resolutions.constFind(key);
    QString resolved;
    if (found != cache.resolutions.cend()) {
        resolved = *found;
    } else {
        Pango::FontDescription desc;
        desc.set_family(families.toStdString());
        auto stretch = font.stretch() ? font.stretch() : QFont::Unstretched;
        auto closest =
            std::min_element(stretches.begin(), stretches.end(), [stretch](int a, int b) {
                return std::abs(a - stretch) < std::abs(b - stretch);
            });
        desc.set_stretch(static_cast<Pango::Stretch>(closest - stretches.begin()));
        desc.set_weight(static_cast<Pango::Weight>(font.weight()));
        desc.set_style(
            font.style() == QFont::StyleItalic    ? Pango::Style::ITALIC
            : font.style() == QFont::StyleOblique ? Pango::Style::OBLIQUE
                                                  : Pango::Style::NORMAL);
        if (!font.styleName().isEmpty()) {
            Pango::FontDescription face(font.styleName().toStdString());
            face.unset_fields(Pango::FontMask::FAMILY | Pango::FontMask::SIZE);
            desc.merge(face, true);
        }
        // Pango and Qt can expose different names for the same font. Never pass an
        // unrecognized result to Qt: that would trigger its expensive alias discovery.
        auto substitute = QString::fromStdString(getSubstituteFontName(desc.gobj()));
        resolved = cache.families.value(substitute.toCaseFolded(), cache.fallback);
        cache.resolutions.insert(key, resolved);
    }
    font.setFamilies(resolved.isEmpty() ? QStringList{} : QStringList{resolved});
    return font;
}

// Parse a Pango description, transfer its size/style attributes, and resolve its family for
// Qt.
QFont pango_string_to_qfont(const Glib::ustring& spec) {
    QFont font;
    Pango::FontDescription desc(spec);
    auto family = desc.get_family();
    if (!family.empty()) {
        font.setFamily(QString::fromStdString(family));
    }
    double size = desc.get_size() / static_cast<double>(Pango::SCALE);
    if (size > 0) {
        font.setPointSizeF(size);
    }
    font.setStretch(stretches[static_cast<std::size_t>(desc.get_stretch())]);
    font.setWeight(static_cast<QFont::Weight>(desc.get_weight()));
    auto style = desc.get_style();
    font.setStyle(
        style == Pango::Style::ITALIC    ? QFont::StyleItalic
        : style == Pango::Style::OBLIQUE ? QFont::StyleOblique
                                         : QFont::StyleNormal);
    return resolve_qfont_families(font);
}

} // namespace Linea
