// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "gdkpixbuf-input.h"

#include <QImageReader>
#include <QString>
#include <glib/gprintf.h>
#include <glibmm/i18n.h>

#include "display/cairo-utils.h"
#include "document-undo.h"
#include "document.h"
#include "extension/input.h"
#include "extension/system.h"
#include "image-resolution.h"
#include "object/sp-image.h"
#include "object/sp-root.h"
#include "preferences.h"
#include "selection-chemistry.h"
#include "ui/monitor.h"
#include "util/units.h"

namespace Inkscape::Extension::Internal {

std::unique_ptr<SPDocument> GdkpixbufInput::open(Inkscape::Extension::Input* mod, const char* uri, bool) {
    // Determine whether the image should be embedded
    Inkscape::Preferences* prefs = Inkscape::Preferences::get();
    bool ask = prefs->getBool("/dialogs/import/ask");
    bool forcexdpi = prefs->getBool("/dialogs/import/forcexdpi");
    Glib::ustring link = prefs->getString("/dialogs/import/link");
    Glib::ustring scale = prefs->getString("/dialogs/import/scale");

    // If we asked about import preferences, get values and update preferences.
    if (mod->get_gui()) {
        ask = !mod->get_param_bool("do_not_ask", false);
        forcexdpi = (strcmp(mod->get_param_optiongroup("dpi"), "from_default") == 0);
        link = mod->get_param_optiongroup("link");
        scale = mod->get_param_optiongroup("scale");

        prefs->setBool("/dialogs/import/ask", ask);
        prefs->setBool("/dialogs/import/forcexdpi", forcexdpi);
        prefs->setString("/dialogs/import/link", link);
        prefs->setString("/dialogs/import/scale", scale);
    }

    bool embed = (link == "embed");

    std::unique_ptr<SPDocument> doc;
    std::unique_ptr<Inkscape::Pixbuf> pb(Inkscape::Pixbuf::create_from_file(uri));

    // TODO: the pixbuf is created again from the base64-encoded attribute in SPImage.
    // Find a way to create the pixbuf only once.

    if (pb) {
        doc = SPDocument::createNewDoc(nullptr, true);
        DocumentUndo::ScopedInsensitive _no_undo(doc.get());

        double width = pb->width();
        double height = pb->height();
        double defaultxdpi = Linea::UI::get_effective_default_dpi();

        double xscale = 1;
        double yscale = 1;

        if (!forcexdpi) {
            auto ir = ImageResolution{uri};
            if (ir.ok()) {
                xscale = 960.0 / std::round(10.0 * ir.x()); // round-off to 0.1 dpi
                yscale = 960.0 / std::round(10.0 * ir.y());
                // prevent crash on image with too small dpi (bug 1479193)
                if (ir.x() <= .05) xscale = 960.0;
                if (ir.y() <= .05) yscale = 960.0;
            }
        } else {
            xscale = 96.0 / defaultxdpi;
            yscale = 96.0 / defaultxdpi;
        }

        width *= xscale;
        height *= yscale;

        // Create image node
        Inkscape::XML::Document* xml_doc = doc->getReprDoc();
        Inkscape::XML::Node* image_node = xml_doc->createElement("svg:image");
        image_node->setAttributeSvgDouble("width", width);
        image_node->setAttributeSvgDouble("height", height);

        // Set default value as we honor "preserveAspectRatio".
        image_node->setAttribute("preserveAspectRatio", "none");

        // This is actually 'image-rendering'.
        if (scale.compare("auto") != 0) {
            SPCSSAttr* css = sp_repr_css_attr_new();
            sp_repr_css_set_property(css, "image-rendering", scale.c_str());
            sp_repr_css_set(image_node, css, "style");
            sp_repr_css_attr_unref(css);
        }

        if (embed) {
            sp_embed_image(image_node, pb.get());
        } else {
            // convert filename to uri
            gchar* _uri = g_filename_to_uri(uri, nullptr, nullptr);
            if (_uri) {
                image_node->setAttribute("xlink:href", _uri);
                g_free(_uri);
            } else {
                image_node->setAttribute("xlink:href", uri);
            }
        }

        // Add it to the current layer
        Inkscape::XML::Node* layer_node = xml_doc->createElement("svg:g");
        layer_node->setAttribute("inkscape:groupmode", "layer");
        layer_node->setAttribute("inkscape:label", "Image");
        doc->getRoot()->appendChildRepr(layer_node);
        layer_node->appendChild(image_node);
        Inkscape::GC::release(image_node);
        Inkscape::GC::release(layer_node);
        fit_canvas_to_drawing(doc.get());

        // Set viewBox if it doesn't exist
        if (!doc->getRoot()->viewBox_set) {
            // std::cerr << "Viewbox not set, setting" << std::endl;
            doc->setViewBox(Geom::Rect::from_xywh(0, 0, doc->getWidth().value(doc->getDisplayUnit()),
                                                  doc->getHeight().value(doc->getDisplayUnit())));
        }
    } else {
        printf("GdkPixbuf loader failed\n");
    }

    return doc;
}

#include "clear-n_.h"

void GdkpixbufInput::init() {
    static const auto formats = QImageReader::supportedImageFormats();
    for (const auto& format : formats) {
        auto name = format.toLower().toStdString();
        if (name == "svg" || name == "svgz") {
            continue;
        }

        std::string mime = name == "jpg" || name == "jpeg" ? "image/jpeg"
                           : name == "png"                 ? "image/png"
                           : name == "gif"                 ? "image/gif"
                           : name == "webp"                ? "image/webp"
                                                           : "image/" + name;
        auto caption = g_strdup_printf(_("%s bitmap image import"), name.c_str());
        auto
            xmlString =
                g_strdup_printf(
                    "<inkscape-extension xmlns=\"" INKSCAPE_EXTENSION_URI "\">\n"
                    "<name>%s</name>\n"
                    "<id>org.inkscape.input.qt.%s</id>\n"
                    "<param name='link' type='optiongroup' gui-text='" N_(
                        "Image Import Type:") "' >"
                                              "<option value='embed' >" N_(
                                                  "Embed") "</option>"
                                                           "<option value='link' >" N_(
                                                               "Link") "</option></param>\n"
                                                                       "<param name='dpi' type='optiongroup' "
                                                                       "gui-text='" N_(
                                                                           "Image DPI:") "' >"
                                                                                         "<option value='from_file' "
                                                                                         ">" N_("From file") "</option>"
                                                                                                             "<option "
                                                                                                             "value='"
                                                                                                             "from_"
                                                                                                             "default' "
                                                                                                             ">" N_("De"
                                                                                                                    "fa"
                                                                                                                    "ul"
                                                                                                                    "t "
                                                                                                                    "im"
                                                                                                                    "po"
                                                                                                                    "rt"
                                                                                                                    " r"
                                                                                                                    "es"
                                                                                                                    "ol"
                                                                                                                    "ut"
                                                                                                                    "io"
                                                                                                                    "n") "</option></param>\n"
                                                                                                                         "<param name='scale' type='optiongroup' gui-text='" N_(
                                                                                                                             "Image Rendering Mode:") "' >"
                                                                                                                                                      "<option value='auto' >" N_("None (auto)") "</option>"
                                                                                                                                                                                                 "<option value='optimizeQuality' >" N_("Smooth (optimizeQuality)") "</option>"
                                                                                                                                                                                                                                                                    "<option value='optimizeSpeed' >" N_("Blocky (optimizeSpeed)") "</option></param>\n"
                                                                                                                                                                                                                                                                                                                                   "<param name=\"do_not_ask\" gui-description='" N_("Hide the dialog next time and always apply the same actions.") "' gui-text=\"" N_(
                                                                                                                                                                                                                                                                                                                                       "Hold down 'Shift' key to ask again") "\" type=\"bool\" >false</param>\n"
                                                                                                                                                                                                                                                                                                                                                                             "<input><extension>.%s</extension><mimetype>%s</mimetype>"
                                                                                                                                                                                                                                                                                                                                                                             "<filetypename>%s (*.%s)</filetypename><filetypetooltip>%s</filetypetooltip></input>\n"
                                                                                                                                                                                                                                                                                                                                                                             "</inkscape-extension>",
                    caption, name.c_str(), name.c_str(), mime.c_str(), name.c_str(), name.c_str(), caption);
        Inkscape::Extension::build_from_mem(xmlString, std::make_unique<GdkpixbufInput>());
        g_free(xmlString);
        g_free(caption);
    }
}

#if 0
void
GdkpixbufInput::init()
{
    static std::vector< Gdk::PixbufFormat > formatlist = Gdk::Pixbuf::get_formats();
    for (auto i: formatlist) {
        GdkPixbufFormat *pixformat = i.gobj();

        gchar *name =        gdk_pixbuf_format_get_name(pixformat);
        gchar *description = gdk_pixbuf_format_get_description(pixformat);
        gchar **extensions =  gdk_pixbuf_format_get_extensions(pixformat);
        gchar **mimetypes =   gdk_pixbuf_format_get_mime_types(pixformat);

        for (int i = 0; extensions[i] != nullptr; i++) {
        for (int j = 0; mimetypes[j] != nullptr; j++) {

            /* thanks but no thanks, we'll handle SVG extensions... */
            if (strcmp(extensions[i], "svg") == 0) {
                continue;
            }
            if (strcmp(extensions[i], "svgz") == 0) {
                continue;
            }
            if (strcmp(extensions[i], "svg.gz") == 0) {
                continue;
            }
            gchar *caption = g_strdup_printf(_("%s bitmap image import"), name);

            // clang-format off
            gchar *xmlString = g_strdup_printf(
                "<inkscape-extension xmlns=\"" INKSCAPE_EXTENSION_URI "\">\n"
                    "<name>%s</name>\n"
                    "<id>org.inkscape.input.gdkpixbuf.%s</id>\n"

                    "<param name='link' type='optiongroup' gui-text='" N_("Image Import Type:") "' gui-description='" N_("Embed results in stand-alone, larger SVG files. Link references a file outside this SVG document and all files must be moved together.") "' >\n"
                        "<option value='embed' >" N_("Embed") "</option>\n"
                        // TRANSLATORS: Image is displayed, and stored as a link or embedded
                        "<option value='link' >" N_("Link") "</option>\n"
                    "</param>\n"

                    "<param name='dpi' type='optiongroup' gui-text='" N_("Image DPI:") "' gui-description='" N_("Take information from file or use default bitmap import resolution as defined in the preferences.") "' >\n"
                        "<option value='from_file' >" N_("From file") "</option>\n"
                        "<option value='from_default' >" N_("Default import resolution") "</option>\n"
                    "</param>\n"

                    "<param name='scale' type='optiongroup' gui-text='" N_("Image Rendering Mode:") "' gui-description='" N_("When an image is upscaled, apply smoothing or keep blocky (pixelated). (Will not work in all browsers.)") "' >\n"
                        "<option value='auto' >" N_("None (auto)") "</option>\n"
                        "<option value='optimizeQuality' >" N_("Smooth (optimizeQuality)") "</option>\n"
                        "<option value='optimizeSpeed' >" N_("Blocky (optimizeSpeed)") "</option>\n"
                    "</param>\n"

                    "<param name=\"do_not_ask\" gui-description='" N_("Hide the dialog next time and always apply the same actions.") "' gui-text=\"" N_("Hold down 'Shift' key to ask again") "\" type=\"bool\" >false</param>\n"
                    "<input>\n"
                        "<extension>.%s</extension>\n"
                        "<mimetype>%s</mimetype>\n"
                        "<filetypename>%s (*.%s)</filetypename>\n"
                        "<filetypetooltip>%s</filetypetooltip>\n"
                    "</input>\n"
                "</inkscape-extension>",
                caption,
                extensions[i],
                extensions[i],
                mimetypes[j],
                name,
                extensions[i],
                description
                );
            // clang-format off

            Inkscape::Extension::build_from_mem(xmlString, std::make_unique<GdkpixbufInput>());
            g_free(xmlString);
            g_free(caption);
        }}

        g_free(name);
        g_free(description);
        g_strfreev(mimetypes);
        g_strfreev(extensions);
    }
}
#endif

} // namespace Inkscape::Extension::Internal
