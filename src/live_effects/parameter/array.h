// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Inkscape::LivePathEffectParameters
 *
 * Copyright (C) Johan Engelen 2008 <j.b.c.engelen@utwente.nl>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INKSCAPE_LIVEPATHEFFECT_PARAMETER_ARRAY_H
#define INKSCAPE_LIVEPATHEFFECT_PARAMETER_ARRAY_H

#include <cstddef>
#include <vector>
#include <glib.h>

#include "bad-uri-exception.h"
#include "helper/geom-nodesatellite.h"
#include "live_effects/parameter/parameter.h"
#include "live_effects/parameter/satellite-reference.h"
#include "object/uri.h"
#include "svg/stringstream.h"

namespace Inkscape::LivePathEffect {

namespace TpS {
// we need a separate namespace to avoid clashes with other LPEs
class KnotHolderEntityAttachBegin;
class KnotHolderEntityAttachEnd;
} // namespace TpS

template <typename StorageType>
class ArrayParam : public Parameter {
public:
    ArrayParam(const Glib::ustring& label, const Glib::ustring& tip, const Glib::ustring& key,
               Inkscape::UI::Widget::Registry* wr, Effect* effect, std::size_t n = 0)
        : Parameter(label, tip, key, wr, effect)
        , _vector(n)
        , _default_size(n) {}

    ArrayParam(const ArrayParam&);
    ArrayParam& operator = (const ArrayParam&);

    const std::vector<StorageType>& data() const { return _vector; }

    QWidget* param_newWidget() override {
        // this param has no UI to use
        return nullptr;
    }

    bool param_readSVGValue(const char* const strvalue) override {
        _vector.clear();
        const auto strarray = g_strsplit(strvalue, "|", 0);
        auto iter = strarray;

        while (*iter != nullptr) {
            Glib::ustring fixer = *iter;
            fixer.erase(0, fixer.find_first_not_of(" "));
            fixer.erase(fixer.find_last_not_of(" ") + 1);
            _vector.push_back(readsvg(fixer.c_str()));
            iter++;
        }
        g_strfreev(strarray);
        return true;
    }

    void param_update_default(const char* default_value) override {};

    Glib::ustring param_getSVGValue() const override {
        Inkscape::SVGOStringStream os;
        writesvg(os, _vector);
        return os.str();
    }

    Glib::ustring param_getDefaultSVGValue() const override { return ""; }

    void param_setValue(const std::vector<StorageType>& new_vector) { _vector = new_vector; }

    void param_set_default() override { param_setValue(std::vector<StorageType>(_default_size)); }

    void param_set_and_write_new_value(const std::vector<StorageType>& new_vector) {
        Inkscape::SVGOStringStream os;
        writesvg(os, new_vector);
        param_write_to_repr(os.str().c_str());
    }

    ParamType paramType() const override { return ParamType::ARRAY; };
    bool valid_index(int index) const { return _vector.size() > index; }

protected:
    friend class TpS::KnotHolderEntityAttachBegin;
    friend class TpS::KnotHolderEntityAttachEnd;
    std::vector<StorageType> _vector;
    std::size_t _default_size;

    void writesvg(SVGOStringStream& str, const std::vector<StorageType>& vector) const {
        for (std::size_t i = 0; i < vector.size(); ++i) {
            if (i != 0) {
                // separate items with pipe symbol
                str << " | ";
            }
            writesvgData(str, vector[i]);
        }
    }

    void writesvgData(SVGOStringStream& str, const float& vector_data) const { str << vector_data; }

    void writesvgData(SVGOStringStream& str, const double& vector_data) const { str << vector_data; }

    void writesvgData(SVGOStringStream& str, const Glib::ustring& vector_data) const { str << vector_data; }

    void writesvgData(SVGOStringStream& str, const Geom::Point& vector_data) const { str << vector_data; }

    void writesvgData(SVGOStringStream& str, const std::shared_ptr<SatelliteReference>& vector_data) const {
        if (vector_data && vector_data->isAttached()) {
            str << vector_data->getURI()->str();
            if (vector_data->getHasActive()) {
                str << ",";
                str << vector_data->getActive();
            }
        }
    }

    void writesvgData(SVGOStringStream& str, const std::vector<NodeSatellite>& vector_data) const {
        for (std::size_t i = 0; i < vector_data.size(); ++i) {
            if (i != 0) {
                // separate nodes with @ symbol ( we use | for paths)
                str << " @ ";
            }
            str << vector_data[i].getNodeSatellitesTypeGchar();
            str << ",";
            str << vector_data[i].is_time;
            str << ",";
            str << vector_data[i].selected;
            str << ",";
            str << vector_data[i].has_mirror;
            str << ",";
            str << vector_data[i].hidden;
            str << ",";
            str << vector_data[i].amount;
            str << ",";
            str << vector_data[i].angle;
            str << ",";
            str << static_cast<int>(vector_data[i].steps);
        }
    }

    StorageType readsvg(const char* str);
};

} // namespace Inkscape::LivePathEffect

#endif // INKSCAPE_LIVEPATHEFFECT_PARAMETER_ARRAY_H
