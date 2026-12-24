// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Linea::XML::InvalidOperationException - invalid operation for node type
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2010 Authors
 * Copyright 2004-2005 MenTaLguY <mental@rydia.net>
 * 
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINEA_XML_INVALID_OPERATION_EXCEPTION_H
#define SEEN_LINEA_XML_INVALID_OPERATION_EXCEPTION_H

#include <exception>
#include <stdexcept>

namespace Linea {

namespace XML {

class InvalidOperationException : public std::logic_error {
public:
    InvalidOperationException(const std::string& message)
        : std::logic_error(message) {}
};

} // namespace XML

} // namespace Linea

#endif
