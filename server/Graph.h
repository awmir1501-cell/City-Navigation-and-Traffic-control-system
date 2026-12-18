#ifndef CITY_SIM_GRAPH_H
#define CITY_SIM_GRAPH_H

#include <cstddef>
#include <string>
#include <vector>

struct Junction {
    int id;
    std::string name;
    double x;
    double y;
    bool active;
};

struct Road {
    int from;
    int to;
    double length;
    bool blocked;
    bool active;
};

struct Neighbor {
    int id;
    double length;
    bool blocked;
};

// VIVA NOTE: Graph stores each road in an adjacency list and an adjacency matrix.
class Graph {
public:
    Graph();

    // VIVA NOTE: addJunction grows both graph representations so they stay synchronized in O(V).
    int addJunction(const std::string& name, double x, double y);

    // VIVA NOTE: addRoad updates the list for neighbor traversal and matrix for direct lookup in O(1) amortized.
    bool addRoad(int from, int to);

    // VIVA NOTE: removeJunction removes its active roads while keeping every other junction ID stable.
    bool removeJunction(int id);

    // VIVA NOTE: removeRoad removes an undirected edge from both graph representations in O(E + degree).
    bool removeRoad(int from, int to);

    // VIVA NOTE: setRoadBlocked marks an existing edge so route algorithms can skip it.
    bool setRoadBlocked(int from, int to, bool blocked);
    bool isRoadBlocked(int from, int to) const;

    void clear();

    // VIVA NOTE: isValidJunctionId checks an ID against the junction array in O(1) time.
    bool isValidJunctionId(int id) const;

    // VIVA NOTE: hasRoad checks the matrix for an existing edge in O(1) time.
    bool hasRoad(int from, int to) const;

    // VIVA NOTE: getDistance reads the stored edge weight from the matrix in O(1) time.
    double getDistance(int from, int to) const;

    std::size_t junctionCount() const;
    std::size_t roadCount() const;
    std::size_t junctionSlots() const;
    const std::vector<Junction>& getJunctions() const;
    const std::vector<Road>& getRoads() const;
    const std::vector<std::vector<Neighbor>>& getAdjacencyList() const;
    const std::vector<std::vector<double>>& getAdjacencyMatrix() const;

private:
    std::vector<Junction> junctions_;
    std::vector<Road> roads_;
    std::vector<std::vector<Neighbor>> adjacencyList_;
    std::vector<std::vector<double>> adjacencyMatrix_;
    std::size_t activeJunctionCount_;
    std::size_t activeRoadCount_;
};

#endif
