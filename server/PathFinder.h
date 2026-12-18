#ifndef CITY_SIM_PATH_FINDER_H
#define CITY_SIM_PATH_FINDER_H

#include <vector>

#include "Graph.h"

struct RouteResult {
    std::vector<int> path;
    double distance;
    int steps;

    bool found() const {
        return !path.empty();
    }
};

class PathFinder {
public:
    explicit PathFinder(const Graph& graph);

    // VIVA NOTE: Dijkstra uses MinHeap and adjacency lists for shortest paths in O((V + E) log V).
    RouteResult dijkstra(int from, int to) const;

    // VIVA NOTE: BFS uses Queue and adjacency lists for fewest stops in O(V + E).
    RouteResult bfsFewestStops(int from, int to) const;

    // VIVA NOTE: Iterative DFS uses Stack and adjacency lists in O(V + E).
    bool dfsIsConnected(int from, int to) const;

    // VIVA NOTE: Recursive DFS checks connectivity using the call stack in O(V + E).
    bool dfsIsConnectedRecursive(int from, int to) const;

private:
    bool dfsVisit(int current, int target, std::vector<bool>& visited) const;
    RouteResult buildRoute(int from, int to, const std::vector<int>& previous) const;

    const Graph& graph_;
};

#endif
