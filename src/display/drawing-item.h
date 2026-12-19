// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Canvas item belonging to an SVG drawing element.
 *//*
 * Authors:
 *   Krzysztof Kosiński <tweenk.pl@gmail.com>
 *
 * Copyright (C) 2011 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INKSCAPE_DISPLAY_DRAWING_ITEM_H
#define INKSCAPE_DISPLAY_DRAWING_ITEM_H

#include <exception>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <boost/container/small_vector.hpp>
#include <boost/intrusive/list.hpp>
#include <boost/intrusive/set.hpp>
#include <boost/operators.hpp>
#include <glibmm/ustring.h>
#include <2geom/affine.h>
#include <2geom/rect.h>

#include "colors/color.h"
#include "style-enums.h"
#include "tags.h"

namespace Glib {
class ustring;
}

struct FillStrokePaints;
class SPStyle;
class SPItem;

namespace Inkscape {

class Drawing;
class DrawingCache;
class DrawingItem;
class DrawingPattern;
class DrawingContext;

namespace Filters {
class Filter;
}
namespace Util {
template <typename>
class SnapshotContext;
}

enum class Antialiasing : unsigned char { None, Fast, Good, Best };

struct RenderContext {
    Colors::Color outline_color;
    std::optional<Antialiasing> antialiasing_override;
    bool dithering = false;
};

struct UpdateContext {
    Geom::Affine ctm;
    std::optional<Geom::Affine> stroke_ctm;
};

struct CacheData;

struct CacheRecord : boost::totally_ordered<CacheRecord> {
    bool operator < (const CacheRecord& other) const { return score < other.score; }
    bool operator == (const CacheRecord& other) const { return score == other.score; }
    operator DrawingItem*() const { return item; }
    double score;
    size_t cache_size;
    DrawingItem* item;

    using SetHook = boost::intrusive::set_member_hook<>;
    SetHook _cache_hook;
};
using CacheSet = boost::intrusive::multiset<
    CacheRecord, boost::intrusive::member_hook<CacheRecord, CacheRecord::SetHook, &CacheRecord::_cache_hook>,
    boost::intrusive::compare<std::greater<CacheRecord>>>;

struct InvalidItemException : std::exception {
    const char* what() const noexcept override { return "Invalid item in drawing"; }
};

class DrawingItem {
public:
    enum RenderFlags {
        RENDER_DEFAULT = 0,
        RENDER_CACHE_ONLY = 1 << 0,
        RENDER_BYPASS_CACHE = 1 << 1,
        RENDER_FILTER_BACKGROUND = 1 << 2,
        RENDER_OUTLINE = 1 << 3,
        RENDER_NO_FILTERS = 1 << 4,
        RENDER_VISIBLE_HAIRLINES = 1 << 5
    };
    enum StateFlags {
        STATE_NONE = 0,
        STATE_BBOX = 1 << 0,       // bounding boxes are up-to-date
        STATE_CACHE = 1 << 1,      // cache extents and clean area are up-to-date
        STATE_PICK = 1 << 2,       // can process pick requests
        STATE_RENDER = 1 << 3,     // can be rendered
        STATE_BACKGROUND = 1 << 4, // filter background data is up to date
        STATE_ALL = (1 << 5) - 1,
        STATE_TOTAL_INV = 1 << 5, // used as a reset flag only
    };
    enum PickFlags {
        PICK_NORMAL = 0,       // normal pick
        PICK_STICKY = 1 << 0,  // sticky pick - ignore visibility and sensitivity
        PICK_AS_CLIP = 1 << 1, // pick with no stroke and opaque fill regardless of item style
        PICK_OUTLINE = 1 << 2  // pick in outline mode
    };

    DrawingItem(Drawing& drawing);
    DrawingItem(const DrawingItem&) = delete;
    DrawingItem& operator = (const DrawingItem&) = delete;
    void unlink(); /// Unlink this node and its subtree from the rendering tree and destroy.
    virtual int tag() const { return tag_of<decltype(*this)>; }

    const Geom::OptIntRect& bbox() const { return _bbox; }
    const Geom::OptIntRect& drawbox() const { return _drawbox; }
    const Geom::OptRect& itemBounds() const { return _item_bbox; }
    const Geom::Affine& ctm() const { return _ctm; }
    const Geom::Affine& strokeCtm() const { return _stroke_ctm ? *_stroke_ctm : _ctm; }
    Geom::Affine transform() const { return _transform ? *_transform : Geom::identity(); }
    Drawing& drawing() const { return _drawing; }
    DrawingItem* parent() const { return _parent; }
    bool isAncestorOf(const DrawingItem* item) const;
    int getUpdateComplexity() const { return _update_complexity; }
    bool unisolatedBlend() const;

    void appendChild(DrawingItem* item);
    void prependChild(DrawingItem* item);
    void clearChildren();

    bool visible() const { return _visible; }
    void setVisible(bool visible);
    bool sensitive() const { return _sensitive; }
    void setSensitive(bool sensitive);

    virtual void setStyle(const SPStyle* style, const SPStyle* context_style = nullptr);
    void setChildrenStyle(const SPStyle* context_style);
    void setOpacity(float opacity);
    void setOpacityOverride(std::optional<double> opacity);

    inline double getOpacity() const { return _opacity_override ? *_opacity_override : _opacity; }
    inline bool hasOpacity() const { return getOpacity() < 0.995; }
    void setAntialiasing(Antialiasing antialias);
    void setIsolation(bool isolation); // CSS Compositing and Blending
    void setBlendMode(SPBlendMode blend_mode);
    void setTransform(const Geom::Affine& trans);
    void setStrokeTransform(std::optional<Geom::Affine> trans);
    void setClip(DrawingItem* item);
    void setMask(DrawingItem* item);
    void setFillPattern(DrawingPattern* pattern);
    void setStrokePattern(DrawingPattern* pattern);
    void setZOrder(unsigned zorder);
    void shiftFromEnd(unsigned count, unsigned position);
    void setItemBounds(const Geom::OptRect& bounds);
    /// Install the renderer for the filter at position @a slot in the item's
    /// filter list; passing nullptr clears that slot.
    void setFilterRenderer(size_t slot, std::unique_ptr<Filters::Filter> renderer);
    void clearFilterRenderers();

    void setKey(unsigned key) { _key = key; }
    unsigned key() const { return _key; }
    void setItem(SPItem* item) { _item = item; }
    SPItem* getItem() const { return _item; } // SPItem

    void update(const Geom::IntRect& area = Geom::IntRect::infinite(), const UpdateContext& ctx = UpdateContext(),
                unsigned flags = STATE_ALL, unsigned reset = 0);
    unsigned render(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags = 0,
                    const DrawingItem* stop_at = nullptr) const;
    unsigned render(DrawingContext& dc, const Geom::IntRect& area, unsigned flags = 0) const;
    void clip(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area) const;
    DrawingItem* pick(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world, unsigned flags = 0);

    Glib::ustring name() const;                        // For debugging
    void recursivePrintTree(unsigned level = 0) const; // For debugging

private:
    /** Set "context" paints, used for the SVG2 'context-fill' and 'context-stroke' paint values.
     *
     * @note For thread safety, this function must be called from the message queue of a Drawing, i.e., via defer().
     */
    virtual void _setContextPaints(const FillStrokePaints& /*context_paints*/) {}

protected:
    enum class ChildType : unsigned char {
        ORPHAN = 0, // No parent - implies !parent.
        NORMAL = 1, // Contained in children of parent.
        CLIP = 2,   // Referenced by clip of parent.
        MASK = 3,   // Referenced by mask of parent.
        FILL = 4,   // Referenced by fill pattern of parent.
        STROKE = 5, // Referenced by stroke pattern of parent.
        ROOT = 6    // Referenced by root of drawing.
    };
    enum RenderResult { RENDER_OK = 0, RENDER_STOP = 1 };
    virtual ~DrawingItem(); // Private to prevent deletion of items that are still in use by a snapshot.
    void _renderOutline(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags) const;
    void _restoreStrokeTransform(DrawingContext& dc, bool non_scaling) const;
    void _markForUpdate(unsigned state, bool propagate);
    void _markForRendering();
    void _invalidateFilterBackground(const Geom::IntRect& area);
    double _cacheScore();
    Geom::OptIntRect _cacheRect() const;
    void _setCached(bool cached, bool persistent = false);
    virtual unsigned _updateItem(const Geom::IntRect& area, const UpdateContext& ctx, unsigned flags, unsigned reset) {
        return 0;
    }
    virtual unsigned _renderItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags,
                                 const DrawingItem* stop_at) const {
        return RENDER_OK;
    }
    virtual void _clipItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area) const {}
    virtual DrawingItem* _pickItem(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world,
                                   unsigned flags) {
        return nullptr;
    }
    virtual bool _canClip() const { return false; }
    virtual void _dropPatternCache() {}

    /** Recursively pass additional "context" paints to all children.
     *
     * @note For thread safety, this function must be called from the message queue of a Drawing, i.e., via defer().
     */
    void _setContextPaintsOnChildren(const FillStrokePaints& context_paints) {
        for (auto& child : _children) {
            child._setContextPaints(context_paints);
            child._setContextPaintsOnChildren(context_paints);
        }
    }

    Drawing& _drawing;
    DrawingItem* _parent;

    using ListHook = boost::intrusive::list_member_hook<>;
    ListHook _child_hook;

    using ChildrenList =
        boost::intrusive::list<DrawingItem,
                               boost::intrusive::member_hook<DrawingItem, ListHook, &DrawingItem::_child_hook>>;
    ChildrenList _children;

    // Todo: Try to get rid of all of these variables, moving them into the object tree.
    unsigned _key;                 ///< Auxiliary key used by the object tree for showing clips/masks/patterns.
    SPItem* _item;                 ///< Used to associate DrawingItems with SPItems that created them
    const SPStyle* _style;         // Not used by DrawingGlyphs
    const SPStyle* _context_style; // Used for 'context-fill', 'context-stroke'

    float _opacity;
    std::optional<double> _opacity_override;
    std::unique_ptr<Geom::Affine> _transform; ///< Incremental transform from parent to this item's coords
    Geom::Affine _ctm;                        ///< Total transform from item coords to display coords
    std::unique_ptr<Geom::Affine> _stroke_transform;
    std::unique_ptr<Geom::Affine> _stroke_ctm;
    Geom::OptIntRect _bbox;                   ///< Bounding box in display (pixel) coords including stroke
    Geom::OptIntRect _drawbox; ///< Full visual bounding box - enlarged by filters, shrunk by clips and masks
    // Bounding box as of the last time it was invalidated for rendering (e.g. before a transform
    // change takes effect), pending being unioned into the next _markForRendering() dirty rect.
    // This ensures fast/large moves invalidate the whole swept path (the bounding rect of the old
    // and new positions), not just the two endpoint boxes with a potential gap between them.
    Geom::OptIntRect _pending_dirty;
    Geom::OptRect _item_bbox; ///< Geometric bounding box in item's user space.
                              ///  This is used to compute the filter effect region and render in
                              ///  objectBoundingBox units.

    DrawingItem* _clip;
    DrawingItem* _mask;
    DrawingPattern* _fill_pattern;
    DrawingPattern* _stroke_pattern;
    /// Filter renderers in filter-list order; inline storage for the common
    /// single-filter case. May contain null entries for detached slots.
    boost::container::small_vector<std::unique_ptr<Inkscape::Filters::Filter>, 1> _filters;
    std::unique_ptr<CacheData> _cache;
    int _update_complexity = 0;
    bool _contains_unisolated_blend : 1;

    CacheSet::iterator _cache_iterator;
    CacheRecord _cache_record;

    bool style_vector_effect_size : 1;
    bool style_vector_effect_rotate : 1;
    bool style_vector_effect_fixed : 1;

    unsigned _state : 8;
    unsigned _propagate_state : 8;
    ChildType _child_type : 3;
    unsigned _background_new : 1;        ///< Whether enable-background: new is set for this element
    unsigned _background_accumulate : 1; ///< Whether this element accumulates background
                                         ///  (has any ancestor with enable-background: new)
    unsigned _visible : 1;
    unsigned _sensitive : 1;          ///< Whether this item responds to events
    unsigned _cached_persistent : 1;  ///< If set, will always be cached regardless of score
    unsigned _has_cache_iterator : 1; ///< If set, _cache_iterator is valid
    unsigned _pick_children : 1;      ///< For groups: if true, children are returned from pick(),
                                      ///  otherwise the group is returned
    Antialiasing _antialias : 2;      ///< antialiasing level (default is Good)

    bool _isolation : 1;
    SPBlendMode _blend_mode;
    Glib::ustring _class_name{"Unknown"};

    template <typename F>
    void defer(F&& f) {
        // Introduce artificial dependence on a template parameter to allow definition with Drawing forward-declared.
        auto& drawing = static_cast<std::enable_if_t<(sizeof(F) > 0), Drawing&>>(_drawing);
        drawing.defer(std::forward<F>(f));
    }

    friend class Drawing;
    template <typename>
    friend class Util::SnapshotContext;
};

/// Apply antialias setting to Cairo.
void apply_antialias(DrawingContext& dc, Antialiasing antialias);

/// Propagate element's shape rendering attribute into internal anti-aliasing setting of DrawingItem.
void propagate_antialias(SPShapeRendering shape_rendering, DrawingItem& item);

} // namespace Inkscape

#endif // INKSCAPE_DISPLAY_DRAWING_ITEM_H
