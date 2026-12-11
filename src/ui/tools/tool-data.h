// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_UI_TOOLS_TOOL_DATA_H
#define INKSCAPE_UI_TOOLS_TOOL_DATA_H

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <glibmm/ustring.h>

enum class ToolEnum {
    Invalid,
    Select,
    Nodes,
    Booleans,
    Marker,
    Tweak,
    Spray,
    ShapesRect,
    Shapes3DBox,
    ShapesEllipse,
    ShapesStar,
    ShapesPolygon,
    ShapesSpiral,
    FreehandPencil,
    FreehandPen,
    Calligraphic,
    Text,
    Gradient,
    Mesh,
    Zoom,
    Measure,
    Dropper,
    Connector,
    PaintBucket,
    Eraser,
    LpeTool,
    Pages,
    Grid,
    Picker
};

struct ToolData {
    ToolEnum tool = ToolEnum::Invalid;
    int pref = 0;
    std::string pref_path;
    bool ownStyle = false; // Whether this tool has its own style (that can be used to draw new objects)
};

struct ToolNameHash {
    using is_transparent = void;
    size_t operator () (std::string_view name) const { return std::hash<std::string_view>{}(name); }
    size_t operator () (const std::string& name) const { return (*this)(std::string_view{name}); }
    size_t operator () (const char* name) const { return (*this)(std::string_view{name}); }
    size_t operator () (const Glib::ustring& name) const { return (*this)(name.raw()); }
};

const std::unordered_map<std::string, ToolData, ToolNameHash, std::equal_to<>>& get_tool_data();

const std::map<std::string, std::string>& get_tool_msg();

const std::string& pref_path_to_tool_name(std::string_view pref_path);

const ToolData* getToolData(std::string_view toolName);

#endif // INKSCAPE_UI_TOOLS_TOOL_DATA_H
