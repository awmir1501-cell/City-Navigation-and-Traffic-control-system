#include "MST.h"

#include "ds/MinHeap.h"
#include "ds/UnionFind.h"

MSTResult KruskalMST::build(const Graph& graph) const {
    MinHeap edgesByLength;
    const std::vector<Road>& roads = graph.getRoads();

    for (std::size_t index = 0; index < roads.size(); ++index) {
        if (roads[index].active && !roads[index].blocked) {
            edgesByLength.push(
                roads[index].length,
                static_cast<int>(index)
            );
        }
    }

    UnionFind groups(graph.junctionSlots());
    MSTResult result;
    result.totalCost = 0.0;
    result.components = graph.junctionCount();
    result.connected = result.components <= 1;

    HeapItem item = {0.0, -1};
    while (edgesByLength.pop(item)) {
        const Road& road = roads[item.value];
        if (groups.unite(road.from, road.to)) {
            result.edges.push_back(road);
            result.totalCost += road.length;
            --result.components;
        }
    }

    result.connected = result.components <= 1;
    return result;
}
