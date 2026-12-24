// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_LIVEPATHEFFECT_OBJECT_H
#define LINEA_LIVEPATHEFFECT_OBJECT_H

/*
 * Linea::LivePathEffect
 *
 * Copyright (C) Johan Engelen 2007-2008 <j.b.c.engelen@utwente.nl>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "effect-enum.h"
#include "object/sp-object.h"
#include "xml/node-observer.h"

namespace Linea {
namespace XML {
class Node;
struct Document;
} // namespace XML
namespace LivePathEffect {
class Effect;
}
} // namespace Linea

class LPENodeObserver : public Linea::XML::NodeObserver {
    friend class LivePathEffectObject;
    ~LPENodeObserver() override = default; // can only exist as a direct base of LivePathEffectObject

    void notifyAttributeChanged(Linea::XML::Node& node, GQuark key, Linea::Util::ptr_shared oldval,
                                Linea::Util::ptr_shared newval) final;
};

class LivePathEffectObject final
    : public SPObject
    , private LPENodeObserver {
public:
    LivePathEffectObject();
    ~LivePathEffectObject() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    Linea::LivePathEffect::EffectType effecttype{Linea::LivePathEffect::INVALID_LPE};

    bool effecttype_set{false};
    bool deleted{false};
    bool isOnClipboard() const { return _isOnClipboard; };
    // dont check values only structure and ID
    bool is_similar(LivePathEffectObject* that);

    LivePathEffectObject* fork_private_if_necessary(unsigned int nr_of_allowed_users = 1);

    /* Note that the returned pointer can be NULL in a valid LivePathEffectObject contained in a valid list of
     * lpeobjects in an lpeitem! So one should always check whether the returned value is NULL or not */
    Linea::LivePathEffect::Effect* get_lpe() { return lpe; }
    const Linea::LivePathEffect::Effect* get_lpe() const { return lpe; };

    Linea::LivePathEffect::Effect* lpe{nullptr}; // this can be NULL in a valid LivePathEffectObject

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void release() override;

    void set(SPAttr key, const char* value) override;

    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned int flags) override;

private:
    void setOnClipboard();
    bool _isOnClipboard = false;
    friend LPENodeObserver; // for static_cast
    LPENodeObserver& nodeObserver() { return *this; }
};

#endif // LINEA_LIVEPATHEFFECT_OBJECT_H
