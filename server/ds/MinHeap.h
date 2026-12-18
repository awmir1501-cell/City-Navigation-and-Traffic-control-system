#ifndef CITY_SIM_MIN_HEAP_H
#define CITY_SIM_MIN_HEAP_H

#include <cstddef>
#include <vector>

struct HeapItem {
    double priority;
    int value;
};

// VIVA NOTE: A min-heap keeps the smallest priority at the root for Dijkstra's algorithm.
class MinHeap {
public:
    // VIVA NOTE: push appends an item then restores heap order in O(log n) time.
    void push(double priority, int value) {
        HeapItem item = {priority, value};
        items_.push_back(item);
        siftUp(items_.size() - 1);
    }

    // VIVA NOTE: pop removes the smallest item and restores heap order in O(log n).
    bool pop(HeapItem& item) {
        if (items_.empty()) {
            return false;
        }

        item = items_.front();
        items_.front() = items_.back();
        items_.pop_back();

        if (!items_.empty()) {
            siftDown(0);
        }

        return true;
    }

    // VIVA NOTE: top returns the smallest item without changing the heap in O(1).
    bool top(HeapItem& item) const {
        if (items_.empty()) {
            return false;
        }

        item = items_.front();
        return true;
    }

    // VIVA NOTE: empty and size inspect the heap's stored item count in O(1) time.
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
    // VIVA NOTE: The heap compares priority then value in O(1) to keep ordering predictable.
    bool hasHigherPriority(const HeapItem& first, const HeapItem& second) const {
        if (first.priority != second.priority) {
            return first.priority < second.priority;
        }
        return first.value < second.value;
    }

    // VIVA NOTE: siftUp swaps with parents until order is restored in O(log n) time.
    void siftUp(std::size_t index) {
        while (index > 0) {
            const std::size_t parent = (index - 1) / 2;
            if (!hasHigherPriority(items_[index], items_[parent])) {
                break;
            }

            HeapItem temporary = items_[index];
            items_[index] = items_[parent];
            items_[parent] = temporary;
            index = parent;
        }
    }

    // VIVA NOTE: siftDown moves the root toward a smaller child in O(log n) time.
    void siftDown(std::size_t index) {
        while (true) {
            const std::size_t leftChild = index * 2 + 1;
            const std::size_t rightChild = index * 2 + 2;
            std::size_t smallest = index;

            if (leftChild < items_.size()
                && hasHigherPriority(items_[leftChild], items_[smallest])) {
                smallest = leftChild;
            }

            if (rightChild < items_.size()
                && hasHigherPriority(items_[rightChild], items_[smallest])) {
                smallest = rightChild;
            }

            if (smallest == index) {
                break;
            }

            HeapItem temporary = items_[index];
            items_[index] = items_[smallest];
            items_[smallest] = temporary;
            index = smallest;
        }
    }

    std::vector<HeapItem> items_;
};

#endif
