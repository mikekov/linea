// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Channels — fixed-capacity inline storage for a color's channel values.
 */

#ifndef LINEA_COLORS_CHANNELS_H
#define LINEA_COLORS_CHANNELS_H

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <stdexcept>

namespace Inkscape::Colors {

/**
 * Fixed-capacity container holding a color's channel values: up to four
 * color channels plus alpha. Offers the subset of the std::vector interface
 * used by the color code, but stores the values inline and never allocates.
 * Growing beyond capacity throws std::length_error; out-of-range positions
 * and popping an empty container throw std::out_of_range.
 */
class Channels {
public:
    using value_type = double;
    using size_type = size_t;
    using iterator = double*;
    using const_iterator = const double*;

    static constexpr size_type capacity = 5;

    Channels() = default;
    Channels(std::initializer_list<double> init) { assign(init.begin(), init.end()); }
    explicit Channels(size_type size, double value = 0.0) { resize(size, value); }
    template <std::input_iterator It>
    Channels(It first, It last) {
        assign(first, last);
    }

    size_type size() const noexcept { return _size; }
    bool empty() const noexcept { return _size == 0; }

    double* data() noexcept { return _v; }
    const double* data() const noexcept { return _v; }

    double& operator [] (size_type i) noexcept { return _v[i]; }
    const double& operator [] (size_type i) const noexcept { return _v[i]; }
    double& front() noexcept { return _v[0]; }
    const double& front() const noexcept { return _v[0]; }
    double& back() noexcept { return _v[_size - 1]; }
    const double& back() const noexcept { return _v[_size - 1]; }

    iterator begin() noexcept { return _v; }
    const_iterator begin() const noexcept { return _v; }
    const_iterator cbegin() const noexcept { return _v; }
    iterator end() noexcept { return _v + _size; }
    const_iterator end() const noexcept { return _v + _size; }
    const_iterator cend() const noexcept { return _v + _size; }

    void clear() noexcept { _size = 0; }

    void push_back(double value) {
        if (_size == capacity) {
            throw std::length_error("Channels capacity exceeded");
        }
        _v[_size++] = value;
    }
    void emplace_back(double value) { push_back(value); }

    void pop_back() {
        if (_size == 0) {
            throw std::out_of_range("Channels::pop_back on empty");
        }
        --_size;
    }

    iterator insert(const_iterator pos, double value) {
        const auto i = static_cast<size_type>(pos - _v);
        if (i > _size) {
            throw std::out_of_range("Channels::insert position out of range");
        }
        if (_size == capacity) {
            throw std::length_error("Channels capacity exceeded");
        }
        std::move_backward(_v + i, _v + _size, _v + _size + 1);
        _v[i] = value;
        ++_size;
        return _v + i;
    }

    iterator erase(const_iterator first, const_iterator last) {
        const auto i = static_cast<size_type>(first - _v);
        const auto j = static_cast<size_type>(last - _v);
        if (i > j || j > _size) {
            throw std::out_of_range("Channels::erase range out of range");
        }
        std::move(_v + j, _v + _size, _v + i);
        _size -= j - i;
        return _v + i;
    }
    iterator erase(const_iterator pos) { return erase(pos, pos + 1); }

    void resize(size_type size, double value = 0.0) {
        if (size > capacity) {
            throw std::length_error("Channels capacity exceeded");
        }
        if (size > _size) {
            std::fill(_v + _size, _v + size, value);
        }
        _size = size;
    }

    template <std::input_iterator It>
    void assign(It first, It last) {
        _size = 0;
        for (; first != last && _size < capacity; ++first) {
            _v[_size++] = *first;
        }
        if (first != last) {
            throw std::length_error("Channels capacity exceeded");
        }
    }

    friend bool operator == (const Channels& a, const Channels& b) noexcept {
        return a._size == b._size && std::equal(a._v, a._v + a._size, b._v);
    }

private:
    double _v[capacity] = {};
    size_type _size = 0;
};

} // namespace Inkscape::Colors

#endif // LINEA_COLORS_CHANNELS_H
