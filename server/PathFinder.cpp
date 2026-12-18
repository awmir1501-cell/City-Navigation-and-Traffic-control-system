#include "PathFinder.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "ds/MinHeap.h"
#include "ds/Queue.h"
#include "ds/Stack.h"

PathFinder::PathFinder(const Graph& graph) : graph_(graph) {}

RouteResult PathFinder::dijkstra(int from, int to) const {
    if (!graph_.isValidJunctionId(from) || !graph_.isValidJunctionId(to)) {
        return RouteResult{{}, 0.0, 0};
    }

    const double infinity = std::numeric_limits<double>::infinity();
    std::vector<double> distance(graph_.junctionSlots(), infinity);
    std::vector<int> previous(graph_.junctionSlots(), -1);
    MinHeap openSet;
    distance[from] = 0.0;
    openSet.push(0.0, from);

    HeapItem current = {0.0, -1};
    while (openSet.pop(current)) {
        if (current.priority > distance[current.value]) {
            continue;
        }
        if (current.value == to) {
            break;
        }

        const std::vector<Neighbor>& neighbors =
            graph_.getAdjacencyList()[current.value];
        for (const Neighbor& neighbor : neighbors) {
            if (neighbor.blocked || !graph_.isValidJunctionId(neighbor.id)) {
                continue;
            }

            const double newDistance = distance[current.value] + neighbor.length;
            if (newDistance < distance[neighbor.id]) {
                distance[neighbor.id] = newDistance;
                previous[neighbor.id] = current.value;
                openSet.push(newDistance, neighbor.id);
            }
        }
    }

    if (!std::isfinite(distance[to])) {
        return RouteResult{{}, 0.0, 0};
    }
    return buildRoute(from, to, previous);
}

RouteResult PathFinder::bfsFewestStops(int from, int to) const {
    if (!graph_.isValidJunctionId(from) || !graph_.isValidJunctionId(to)) {
        return RouteResult{{}, 0.0, 0};
    }

    std::vector<bool> visited(graph_.junctionSlots(), false);
    std::vector<int> previous(graph_.junctionSlots(), -1);
    Queue<int> frontier;
    visited[from] = true;
    frontier.enqueue(from);

    int current = -1;
    while (frontier.dequeue(current)) {
        if (current == to) {
            break;
        }

        for (const Neighbor& neighbor : graph_.getAdjacencyList()[current]) {
            if (neighbor.blocked || !graph_.isValidJunctionId(neighbor.id)
                || visited[neighbor.id]) {
                continue;
            }

            visited[neighbor.id] = true;
            previous[neighbor.id] = current;
            frontier.enqueue(neighbor.id);
        }
    }

    if (!visited[to]) {
        return RouteResult{{}, 0.0, 0};
    }
    return buildRoute(from, to, previous);
}

bool PathFinder::dfsIsConnected(int from, int to) const {
    if (!graph_.isValidJunctionId(from) || !graph_.isValidJunctionId(to)) {
        return false;
    }

    std::vector<bool> visited(graph_.junctionSlots(), false);
    Stack<int> frontier;
    frontier.push(from);

    int current = -1;
    while (frontier.pop(current)) {
        if (current == to) {
            return true;
        }
        if (visited[current]) {
            continue;
        }
        visited[current] = true;

        for (const Neighbor& neighbor : graph_.getAdjacencyList()[current]) {
            if (!neighbor.blocked && graph_.isValidJunctionId(neighbor.id)
                && !visited[neighbor.id]) {
                frontier.push(neighbor.id);
            }
        }
    }
    return false;
}

bool PathFinder::dfsIsConnectedRecursive(int from, int to) const {
    if (!graph_.isValidJunctionId(from) || !graph_.isValidJunctionId(to)) {
        return false;
    }

    std::vector<bool> visited(graph_.junctionSlots(), false);
    return dfsVisit(from, to, visited);
}

bool PathFinder::dfsVisit(
    int current,
    int target,
    std::vector<bool>& visited
) const {
    if (current == target) {
        return true;
    }
    visited[current] = true;

    for (const Neighbor& neighbor : graph_.getAdjacencyList()[current]) {
        if (!neighbor.blocked && graph_.isValidJunctionId(neighbor.id)
            && !visited[neighbor.id]
            && dfsVisit(neighbor.id, target, visited)) {
            return true;
        }
    }
    return false;
}

RouteResult PathFinder::buildRoute(
    int from,
    int to,
    const std::vector<int>& previous
) const {
    std::vector<int> reversedPath;
    int current = to;
    while (current != -1) {
        reversedPath.push_back(current);
        if (current == from) {
            break;
        }
        current = previous[current];
    }

    if (reversedPath.back() != from) {
        return RouteResult{{}, 0.0, 0};
    }

    std::reverse(reversedPath.begin(), reversedPath.end());
    double totalDistance = 0.0;
    for (std::size_t index = 1; index < reversedPath.size(); ++index) {
        totalDistance += graph_.getDistance(reversedPath[index - 1], reversedPath[index]);
    }
    return RouteResult{
        reversedPath,
        totalDistance,
        static_cast<int>(reversedPath.size()) - 1
    };
}
