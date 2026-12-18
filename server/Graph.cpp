#include "Graph.h"

#include <algorithm>
#include <cmath>
#include <limits>

Graph::Graph() : activeJunctionCount_(0), activeRoadCount_(0) {}

int Graph::addJunction(const std::string& name, double x, double y) {
    if (name.empty() || !std::isfinite(x) || !std::isfinite(y)
        || junctions_.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return -1;
    }

    for (const Junction& junction : junctions_) {
        if (junction.active && junction.name == name) {
            return -1;
        }
    }

    const int id = static_cast<int>(junctions_.size());
    junctions_.push_back(Junction{id, name, x, y, true});
    adjacencyList_.push_back(std::vector<Neighbor>());

    for (std::vector<double>& row : adjacencyMatrix_) {
        row.push_back(-1.0);
    }

    std::vector<double> newRow(junctions_.size(), -1.0);
    newRow[id] = 0.0;
    adjacencyMatrix_.push_back(newRow);
    ++activeJunctionCount_;

    return id;
}

bool Graph::addRoad(int from, int to) {
    if (!isValidJunctionId(from) || !isValidJunctionId(to)
        || from == to || hasRoad(from, to)) {
        return false;
    }

    const Junction& first = junctions_[from];
    const Junction& second = junctions_[to];
    const double length = std::hypot(second.x - first.x, second.y - first.y);

    roads_.push_back(Road{from, to, length, false, true});
    adjacencyList_[from].push_back(Neighbor{to, length, false});
    adjacencyList_[to].push_back(Neighbor{from, length, false});
    adjacencyMatrix_[from][to] = length;
    adjacencyMatrix_[to][from] = length;
    ++activeRoadCount_;

    return true;
}

bool Graph::removeJunction(int id) {
    if (!isValidJunctionId(id)) {
        return false;
    }

    for (Road& road : roads_) {
        if (road.active && (road.from == id || road.to == id)) {
            removeRoad(road.from, road.to);
        }
    }

    junctions_[id].active = false;
    adjacencyList_[id].clear();
    for (std::size_t other = 0; other < adjacencyMatrix_.size(); ++other) {
        adjacencyMatrix_[id][other] = -1.0;
        adjacencyMatrix_[other][id] = -1.0;
    }
    --activeJunctionCount_;
    return true;
}

bool Graph::removeRoad(int from, int to) {
    if (!hasRoad(from, to)) {
        return false;
    }

    for (Road& road : roads_) {
        if (road.active
            && ((road.from == from && road.to == to)
                || (road.from == to && road.to == from))) {
            road.active = false;
            break;
        }
    }

    std::vector<Neighbor>& fromNeighbors = adjacencyList_[from];
    fromNeighbors.erase(
        std::remove_if(
            fromNeighbors.begin(),
            fromNeighbors.end(),
            [to](const Neighbor& neighbor) { return neighbor.id == to; }
        ),
        fromNeighbors.end()
    );

    std::vector<Neighbor>& toNeighbors = adjacencyList_[to];
    toNeighbors.erase(
        std::remove_if(
            toNeighbors.begin(),
            toNeighbors.end(),
            [from](const Neighbor& neighbor) { return neighbor.id == from; }
        ),
        toNeighbors.end()
    );
    adjacencyMatrix_[from][to] = -1.0;
    adjacencyMatrix_[to][from] = -1.0;
    --activeRoadCount_;
    return true;
}

bool Graph::setRoadBlocked(int from, int to, bool blocked) {
    if (!hasRoad(from, to)) {
        return false;
    }

    for (Road& road : roads_) {
        if (road.active
            && ((road.from == from && road.to == to)
                || (road.from == to && road.to == from))) {
            road.blocked = blocked;
            break;
        }
    }

    for (Neighbor& neighbor : adjacencyList_[from]) {
        if (neighbor.id == to) {
            neighbor.blocked = blocked;
        }
    }
    for (Neighbor& neighbor : adjacencyList_[to]) {
        if (neighbor.id == from) {
            neighbor.blocked = blocked;
        }
    }
    return true;
}

bool Graph::isRoadBlocked(int from, int to) const {
    if (!hasRoad(from, to)) {
        return false;
    }

    for (const Road& road : roads_) {
        if (road.active
            && ((road.from == from && road.to == to)
                || (road.from == to && road.to == from))) {
            return road.blocked;
        }
    }
    return false;
}

void Graph::clear() {
    junctions_.clear();
    roads_.clear();
    adjacencyList_.clear();
    adjacencyMatrix_.clear();
    activeJunctionCount_ = 0;
    activeRoadCount_ = 0;
}

bool Graph::isValidJunctionId(int id) const {
    return id >= 0
        && static_cast<std::size_t>(id) < junctions_.size()
        && junctions_[id].active;
}

bool Graph::hasRoad(int from, int to) const {
    return from != to && isValidJunctionId(from) && isValidJunctionId(to)
        && adjacencyMatrix_[from][to] >= 0.0;
}

double Graph::getDistance(int from, int to) const {
    if (!isValidJunctionId(from) || !isValidJunctionId(to)) {
        return -1.0;
    }
    return adjacencyMatrix_[from][to];
}

std::size_t Graph::junctionCount() const {
    return activeJunctionCount_;
}

std::size_t Graph::roadCount() const {
    return activeRoadCount_;
}

std::size_t Graph::junctionSlots() const {
    return junctions_.size();
}

const std::vector<Junction>& Graph::getJunctions() const {
    return junctions_;
}

const std::vector<Road>& Graph::getRoads() const {
    return roads_;
}

const std::vector<std::vector<Neighbor>>& Graph::getAdjacencyList() const {
    return adjacencyList_;
}

const std::vector<std::vector<double>>& Graph::getAdjacencyMatrix() const {
    return adjacencyMatrix_;
}
