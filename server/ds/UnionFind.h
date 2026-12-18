#ifndef CITY_SIM_UNION_FIND_H
#define CITY_SIM_UNION_FIND_H

#include <cstddef>
#include <vector>

// VIVA NOTE: Union-Find tracks connected groups and helps Kruskal avoid cycles.
class UnionFind {
public:
    // VIVA NOTE: Initialization makes each item its own set and takes O(n) time.
    explicit UnionFind(std::size_t itemCount)
        : parent_(itemCount), rank_(itemCount, 0) {
        for (std::size_t item = 0; item < itemCount; ++item) {
            parent_[item] = static_cast<int>(item);
        }
    }

    // VIVA NOTE: find uses path compression to get a representative in amortized O(alpha(n)).
    int find(int item) {
        if (!isValid(item)) {
            return -1;
        }

        if (parent_[item] != item) {
            parent_[item] = find(parent_[item]);
        }
        return parent_[item];
    }

    // VIVA NOTE: unite uses rank and path compression to join sets in amortized O(alpha(n)).
    bool unite(int first, int second) {
        int firstRoot = find(first);
        int secondRoot = find(second);

        if (firstRoot == -1 || secondRoot == -1 || firstRoot == secondRoot) {
            return false;
        }

        if (rank_[firstRoot] < rank_[secondRoot]) {
            parent_[firstRoot] = secondRoot;
        } else if (rank_[firstRoot] > rank_[secondRoot]) {
            parent_[secondRoot] = firstRoot;
        } else {
            parent_[secondRoot] = firstRoot;
            ++rank_[firstRoot];
        }

        return true;
    }

    // VIVA NOTE: connected compares representatives in amortized O(alpha(n)) time.
    bool connected(int first, int second) {
        int firstRoot = find(first);
        int secondRoot = find(second);
        return firstRoot != -1 && firstRoot == secondRoot;
    }

    // VIVA NOTE: size returns the stored item count in O(1) time.
    std::size_t size() const {
        return parent_.size();
    }

private:
    // VIVA NOTE: isValid checks an index against the vector size in O(1) time.
    bool isValid(int item) const {
        return item >= 0 && static_cast<std::size_t>(item) < parent_.size();
    }

    std::vector<int> parent_;
    std::vector<int> rank_;
};

#endif
