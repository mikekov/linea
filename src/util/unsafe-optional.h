// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Optional-like type with manual construction/destruction for low-level code.
 */
#ifndef LINEA_UTIL_UNSAFE_OPTIONAL_H
#define LINEA_UTIL_UNSAFE_OPTIONAL_H

#include <cstddef>
#include <new>
#include <utility>

namespace Linea::Util {

template <typename T>
class alignas(alignof(T)) UnsafeOptional {
public:
    UnsafeOptional() = default;

    UnsafeOptional(const UnsafeOptional&) = delete;
    UnsafeOptional& operator = (const UnsafeOptional&) = delete;

    template <typename... Args>
    void construct(Args&&... args) {
        new (get()) T(std::forward<Args>(args)...);
    }

    void destruct() { get()->~T(); }

    std::byte* get_bytes() { return &_storage[0]; }
    const std::byte* get_bytes() const { return &_storage[0]; }

    T* get() { return std::launder(reinterpret_cast<T*>(get_bytes())); }
    const T* get() const { return std::launder(reinterpret_cast<const T*>(get_bytes())); }

    T* operator ->() { return get(); }
    const T* operator ->() const { return get(); }

    T& operator * () { return *get(); }
    const T& operator * () const { return *get(); }

private:
    std::byte _storage[sizeof(T)];
};

} // namespace Linea::Util

#endif // LINEA_UTIL_UNSAFE_OPTIONAL_H
