// Binary max-heap, written for this project. `Less(a, b)` is true when a ranks below b.
#pragma once
#include <utility>
#include <vector>

namespace pd {

template <typename T, typename Less>
class MaxHeap {
public:
    explicit MaxHeap(Less less = Less()) : less_(less) {}

    bool empty() const { return items_.empty(); }
    size_t size() const { return items_.size(); }

    void push(T item) {
        items_.push_back(std::move(item));
        size_t i = items_.size() - 1;
        while (i > 0) {
            const size_t parent = (i - 1) / 2;
            if (!less_(items_[parent], items_[i])) break;
            std::swap(items_[parent], items_[i]);
            i = parent;
        }
    }

    // Removes and returns the largest item. The heap must not be empty.
    T pop() {
        T top = std::move(items_.front());
        items_.front() = std::move(items_.back());
        items_.pop_back();
        size_t i = 0;
        while (true) {
            size_t largest = i;
            for (size_t child = 2 * i + 1; child <= 2 * i + 2; ++child) {
                if (child < items_.size() && less_(items_[largest], items_[child])) largest = child;
            }
            if (largest == i) break;
            std::swap(items_[i], items_[largest]);
            i = largest;
        }
        return top;
    }

private:
    std::vector<T> items_;
    Less less_;
};

}  // namespace pd
