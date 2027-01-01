// VS2008's std::sort (f_0069a7c0). Which of two equal things comes first depends on it.
#pragma once
#include <utility>

namespace Engine {
namespace UI {

template <class T, class Less> class OriginalSort {
public:
    explicit OriginalSort(Less less) : m_less(less) {}

    // 0069f6a0. After too many rounds it goes on with a heap.
    void Sort(T* first, T* last, int rounds)
    {
        while (last - first > 32 && rounds > 0) {
            const std::pair<T*, T*> middle = Split(first, last);
            rounds /= 2;
            rounds += rounds / 2;
            if (middle.first - first < last - middle.second) {
                Sort(first, middle.first, rounds);
                first = middle.second;
            } else {
                Sort(middle.second, last, rounds);
                last = middle.first;
            }
        }
        if (last - first > 32)
            SortHeap(first, last);
        else if (last - first > 1)
            SortShort(first, last);
    }

private:
    static void Swap(T* a, T* b)
    {
        if (a != b)
            std::swap(*a, *b);
    }

    // f_0069a7c0
    void SortThree(T* a, T* b, T* c)
    {
        if (m_less(*b, *a))
            Swap(b, a);
        if (m_less(*c, *b))
            Swap(c, b);
        if (m_less(*b, *a))
            Swap(b, a);
    }
    // 0069d4e0
    void FindMedian(T* first, T* middle, T* last)
    {
        if (last - first > 40) {
            const int step = (int)(last - first + 1) / 8;
            SortThree(first, first + step, first + 2 * step);
            SortThree(middle - step, middle, middle + step);
            SortThree(last - 2 * step, last - step, last);
            SortThree(first + step, middle, last - step);
        } else {
            SortThree(first, middle, last);
        }
    }

    // 0069e550: gives the part in the middle, where all are equal
    std::pair<T*, T*> Split(T* first, T* last)
    {
        T* start = first + (last - first) / 2;
        FindMedian(first, start, last - 1);
        T* end = start + 1;
        while (first < start && !m_less(start[-1], *start) && !m_less(*start, start[-1]))
            --start;
        while (end < last && !m_less(*end, *start) && !m_less(*start, *end))
            ++end;
        T *above = end, *below = start;
        for (;;) {
            for (; above < last; ++above) {
                if (m_less(*start, *above))
                    continue;
                if (m_less(*above, *start))
                    break;
                Swap(end++, above);
            }
            for (; first < below; --below) {
                if (m_less(below[-1], *start))
                    continue;
                if (m_less(*start, below[-1]))
                    break;
                Swap(--start, below - 1);
            }
            if (below == first && above == last)
                return {start, end};
            if (below == first) {
                if (end != above)
                    Swap(start, end);
                ++end;
                Swap(start++, above++);
            } else if (above == last) {
                if (--below != --start)
                    Swap(below, start);
                Swap(start, --end);
            } else {
                Swap(above++, --below);
            }
        }
    }

    // 0069d600
    void SortShort(T* first, T* last)
    {
        for (T* next = first + 1; next != last; ++next) {
            const T value = *next;
            T* place = next;
            if (m_less(value, *first)) {
                for (; place != first; --place)
                    *place = place[-1];
            } else {
                // The original doesn't stop at the first one, which only a wrong function gets to.
                for (; place != first && m_less(value, place[-1]); --place)
                    *place = place[-1];
            }
            *place = value;
        }
    }

    // 0069d6c0, 0069a840
    void Sift(T* first, int place, int count, T value)
    {
        const int top = place;
        int next = 2 * place + 2;
        for (; next < count; next = 2 * next + 2) {
            if (m_less(first[next], first[next - 1]))
                --next;
            first[place] = first[next];
            place = next;
        }
        if (next == count) {
            first[place] = first[count - 1];
            place = count - 1;
        }
        for (int up = (place - 1) / 2; top < place && m_less(first[up], value); up = (place - 1) / 2) {
            first[place] = first[up];
            place = up;
        }
        first[place] = value;
    }
    // 0069f350, 0069e760, 0069f480, 0069e7c0
    void SortHeap(T* first, T* last)
    {
        const int count = (int)(last - first);
        for (int place = count / 2; place > 0;) {
            --place;
            Sift(first, place, count, first[place]);
        }
        for (int left = count - 1; left > 0; --left) {
            const T value = first[left];
            first[left] = *first;
            Sift(first, 0, left, value);
        }
    }

    Less m_less;
};

// 0069f860
template <class T, class Less> void SortLikeOriginal(T* first, T* last, Less less)
{
    OriginalSort<T, Less>(less).Sort(first, last, (int)(last - first));
}

}
}
