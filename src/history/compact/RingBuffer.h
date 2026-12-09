/*
    SPDX-FileCopyrightText: 2026 Søren Holm

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <QtGlobal>

#include <algorithm>
#include <vector>

namespace Konsole
{
/**
 * A queue in a single circular buffer. Adding at the back and removing at
 * either end never moves other elements, and once the buffer has grown to
 * the needed size, it does not allocate either.
 */
template<typename T>
class RingBuffer
{
public:
    size_t size() const
    {
        return _size;
    }
    bool empty() const
    {
        return _size == 0;
    }

    T &operator[](size_t i)
    {
        return _data[index(i)];
    }
    const T &operator[](size_t i) const
    {
        return _data[index(i)];
    }
    T &at(size_t i)
    {
        Q_ASSERT(i < _size);
        return (*this)[i];
    }
    const T &at(size_t i) const
    {
        Q_ASSERT(i < _size);
        return (*this)[i];
    }
    T &back()
    {
        return at(_size - 1);
    }

    void push_back(const T &value)
    {
        append(&value, 1);
    }

    void append(const T *values, size_t count)
    {
        reserve(_size + count);
        const size_t start = index(_size);
        const size_t untilEnd = std::min(count, _data.size() - start);
        std::copy(values, values + untilEnd, _data.begin() + start);
        std::copy(values + untilEnd, values + count, _data.begin());
        _size += count;
    }

    // Copies @p count elements starting at @p first to @p out
    void copy(size_t first, size_t count, T *out) const
    {
        Q_ASSERT(first + count <= _size);
        const size_t start = index(first);
        const size_t untilEnd = std::min(count, _data.size() - start);
        std::copy(_data.begin() + start, _data.begin() + start + untilEnd, out);
        std::copy(_data.begin(), _data.begin() + (count - untilEnd), out + untilEnd);
    }

    void popFront(size_t count)
    {
        Q_ASSERT(count <= _size);
        _head = index(count);
        _size -= count;
    }
    void popBack(size_t count)
    {
        Q_ASSERT(count <= _size);
        _size -= count;
    }
    void clear()
    {
        _head = 0;
        _size = 0;
    }

private:
    // Valid for i <= _data.size()
    size_t index(size_t i) const
    {
        i += _head;
        return i < _data.size() ? i : i - _data.size();
    }

    void reserve(size_t size)
    {
        if (size <= _data.size()) {
            return;
        }
        std::vector<T> data(std::max({size, _data.size() + _data.size() / 2, size_t(64)}));
        copy(0, _size, data.data());
        _data = std::move(data);
        _head = 0;
    }

    std::vector<T> _data;
    size_t _head = 0;
    size_t _size = 0;
};
}

#endif
