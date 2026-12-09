/*
    SPDX-FileCopyrightText: 2026 Søren Holm

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef RINGVECTOR_H
#define RINGVECTOR_H

#include <QtGlobal>

#include <algorithm>
#include <vector>

namespace Konsole
{
/**
 * A vector whose elements can be rotated in O(1), as needed for scrolling
 * the screen one line at a time.
 *
 * Indexing is relative to a moving start offset. The iterator based
 * functions first restore the elements to their natural order, which is
 * O(size()), so use them only for rare operations like resizing.
 */
template<typename T>
class RingVector
{
public:
    explicit RingVector(size_t size)
        : _data(size)
    {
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
        Q_ASSERT(i < _data.size());
        return _data[index(i)];
    }
    const T &at(size_t i) const
    {
        Q_ASSERT(i < _data.size());
        return _data[index(i)];
    }
    T &back()
    {
        return (*this)[_data.size() - 1];
    }
    size_t size() const
    {
        return _data.size();
    }
    bool empty() const
    {
        return _data.empty();
    }

    /**
     * Same as std::rotate(begin() + first, begin() + middle, begin() + last).
     * O(1) per rotated element when the range starts at 0 and ends at or
     * near the end, as when scrolling the whole screen.
     */
    void rotate(size_t first, size_t middle, size_t last)
    {
        const size_t n = middle - first;
        const size_t after = _data.size() - last;
        if (n == 0 || middle == last) {
            return;
        }
        if (first == 0 && after <= last - n) {
            // Rotate everything, then move the elements after 'last' back into place
            _offset = index(n);
            if (after > 0) {
                moveLeft(last - n, last - n + after, _data.size());
            }
        } else {
            moveLeft(first, middle, last);
        }
    }

    // Restore the natural order, then use the vector's functions
    auto begin()
    {
        return linear().begin();
    }
    auto end()
    {
        return linear().end();
    }
    template<typename... Args>
    auto insert(Args &&...args)
    {
        return linear().insert(std::forward<Args>(args)...);
    }
    template<typename... Args>
    auto erase(Args &&...args)
    {
        return linear().erase(std::forward<Args>(args)...);
    }
    void resize(size_t size)
    {
        linear().resize(size);
    }

private:
    size_t index(size_t i) const
    {
        i += _offset;
        return i < _data.size() ? i : i - _data.size();
    }

    std::vector<T> &linear()
    {
        std::rotate(_data.begin(), _data.begin() + _offset, _data.end());
        _offset = 0;
        return _data;
    }

    // std::rotate() for indices relative to the offset, moving each element once
    void moveLeft(size_t first, size_t middle, size_t last)
    {
        std::vector<T> moved;
        moved.reserve(middle - first);
        for (size_t i = first; i < middle; ++i) {
            moved.push_back(std::move((*this)[i]));
        }
        for (size_t i = middle; i < last; ++i) {
            (*this)[i - (middle - first)] = std::move((*this)[i]);
        }
        for (size_t i = 0; i < moved.size(); ++i) {
            (*this)[last - moved.size() + i] = std::move(moved[i]);
        }
    }

    std::vector<T> _data;
    size_t _offset = 0;
};
}

#endif
