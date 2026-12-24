// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2013 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_LINEA_XML_SP_REPR_ACTION_FNS_H
#define SEEN_LINEA_XML_SP_REPR_ACTION_FNS_H

namespace Linea {
namespace XML {

struct Document;
class Event;
class NodeObserver;

void replay_log_to_observer(const Event* log, NodeObserver& observer);
void undo_log_to_observer(const Event* log, NodeObserver& observer);

} // namespace XML
} // namespace Linea

void sp_repr_begin_transaction(Linea::XML::Document* doc);
void sp_repr_rollback(Linea::XML::Document* doc);
void sp_repr_commit(Linea::XML::Document* doc);
Linea::XML::Event* sp_repr_commit_undoable(Linea::XML::Document* doc);

void sp_repr_undo_log(Linea::XML::Event* log);
void sp_repr_replay_log(Linea::XML::Event* log);
Linea::XML::Event* sp_repr_coalesce_log(Linea::XML::Event* a, Linea::XML::Event* b);
void sp_repr_free_log(Linea::XML::Event* log);
void sp_repr_debug_print_log(const Linea::XML::Event* log);

#endif
