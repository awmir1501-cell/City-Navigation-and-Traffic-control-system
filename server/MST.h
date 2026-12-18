#ifndef CITY_SIM_MST_H
#define CITY_SIM_MST_H

#include <cstddef>
#include <vector>

#include "Graph.h"

struct MSTResult {
    std::vector<Road> edges;
    double totalCost;
    std::size_t components;
    bool connected;
};

// VIVA NOTE: KruskalMST uses MinHeap and UnionFind to build a cheapest spanning tree.
class KruskalMST {
public:
    // VIVA NOTE: kruskalMST sorts edges by weight and avoids cycles in O(E log E) time.
    MSTResult build(const Graph& graph) const;
};

#endif
