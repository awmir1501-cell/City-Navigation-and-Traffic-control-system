#ifndef CITY_SIM_STACK_H
#define CITY_SIM_STACK_H

#include <cstddef>
#include <vector>

// VIVA NOTE: A stack follows last-in, first-out order, which fits route history.
template <typename T>
class Stack {
public:
    // VIVA NOTE: push adds an item to the top; vector append is O(1) amortized.
    void push(const T& value) {
        items_.push_back(value);
    }

    // VIVA NOTE: pop removes the newest item; it takes O(1) amortized time.
    bool pop(T& value) {
        if (items_.empty()) {
            return false;
        }

        value = items_.back();
        items_.pop_back();
        return true;
    }

    // VIVA NOTE: top reads the newest item without removing it in O(1) time.
    bool top(T& value) const {
        if (items_.empty()) {
            return false;
        }

        value = items_.back();
        return true;
    }

    // VIVA NOTE: empty and size inspect the stack's stored count in O(1) time.
    bool empty() const {
        return items_.empty();
    }

    std::size_t size() const {
        return items_.size();
    }

    void clear() {
        items_.clear();
    }

private:
    std::vector<T> items_;
};

#endif
