// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Linea::Traits::Reference - traits class for dealing with reference types
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2004 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINEA_TRAITS_REFERENCE_H
#define SEEN_LINEA_TRAITS_REFERENCE_H

namespace Linea {

namespace Traits {

template <typename T>
struct Reference {
    typedef const T& RValue;
    typedef T& LValue;
    typedef T* Pointer;
    typedef const T* ConstPointer;
};

template <typename T>
struct Reference<T&> {
    typedef T& RValue;
    typedef T& LValue;
    typedef T* Pointer;
    typedef const T* ConstPointer;
};

} // namespace Traits

} // namespace Linea

#endif
