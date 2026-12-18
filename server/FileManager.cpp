#include "FileManager.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <utility>
#include <vector>

namespace {

const std::size_t maximumJunctions = 10000;
const std::size_t maximumRoads = 50000;

struct SavedJunction {
    int oldId;
    std::string name;
    double x;
    double y;
};

} // namespace

bool FileManager::saveMap(
    const Graph& graph,
    const std::string& path,
    std::string& error
) const {
    const std::filesystem::path filePath(path);
    std::error_code fileError;
    if (!filePath.parent_path().empty()) {
        std::filesystem::create_directories(filePath.parent_path(), fileError);
        if (fileError) {
            error = "Could not create map folder: " + fileError.message();
            return false;
        }
    }

    std::ofstream output(path.c_str());
    if (!output) {
        error = "Could not open map file for writing: " + path;
        return false;
    }

    output << std::setprecision(17);
    output << "CITYSIM 1\n";
    output << graph.junctionCount() << '\n';
    for (const Junction& junction : graph.getJunctions()) {
        if (junction.active) {
            output << junction.id << ' ' << std::quoted(junction.name) << ' '
                   << junction.x << ' ' << junction.y << '\n';
        }
    }

    output << graph.roadCount() << '\n';
    for (const Road& road : graph.getRoads()) {
        if (road.active) {
            output << road.from << ' ' << road.to << ' '
                   << (road.blocked ? 1 : 0) << '\n';
        }
    }

    if (!output) {
        error = "An error occurred while writing the map file.";
        return false;
    }
    return true;
}

bool FileManager::loadMap(
    Graph& graph,
    const std::string& path,
    std::string& error
) const {
    std::ifstream input(path.c_str());
    if (!input) {
        error = "Could not open map file: " + path;
        return false;
    }

    std::string signature;
    int version = 0;
    std::size_t junctionCount = 0;
    if (!(input >> signature >> version >> junctionCount)
        || signature != "CITYSIM" || version != 1
        || junctionCount > maximumJunctions) {
        error = "Map file header is invalid or unsupported.";
        return false;
    }

    std::vector<SavedJunction> savedJunctions;
    savedJunctions.reserve(junctionCount);
    int largestOldId = -1;
    for (std::size_t index = 0; index < junctionCount; ++index) {
        SavedJunction junction;
        if (!(input >> junction.oldId >> std::quoted(junction.name)
              >> junction.x >> junction.y)
            || junction.oldId < 0
            || static_cast<std::size_t>(junction.oldId) >= maximumJunctions
            || junction.name.empty()
            || junction.name.size() > 60
            || !std::isfinite(junction.x)
            || !std::isfinite(junction.y)
            || junction.x < 0.0 || junction.x > 1000.0
            || junction.y < 0.0 || junction.y > 600.0) {
            error = "Map file contains an invalid junction.";
            return false;
        }
        for (const SavedJunction& previous : savedJunctions) {
            if (previous.oldId == junction.oldId || previous.name == junction.name) {
                error = "Map file contains duplicate junction IDs or names.";
                return false;
            }
        }
        largestOldId = junction.oldId > largestOldId ? junction.oldId : largestOldId;
        savedJunctions.push_back(junction);
    }

    std::size_t roadCount = 0;
    if (!(input >> roadCount) || roadCount > maximumRoads) {
        error = "Map file road count is invalid.";
        return false;
    }

    Graph loadedGraph;
    std::vector<int> idMap(static_cast<std::size_t>(largestOldId + 1), -1);
    for (const SavedJunction& saved : savedJunctions) {
        const int newId = loadedGraph.addJunction(saved.name, saved.x, saved.y);
        if (newId < 0) {
            error = "Could not rebuild junctions from the map file.";
            return false;
        }
        idMap[saved.oldId] = newId;
    }

    for (std::size_t index = 0; index < roadCount; ++index) {
        int oldFrom = -1;
        int oldTo = -1;
        int blocked = 0;
        if (!(input >> oldFrom >> oldTo >> blocked)
            || oldFrom < 0 || oldTo < 0
            || static_cast<std::size_t>(oldFrom) >= idMap.size()
            || static_cast<std::size_t>(oldTo) >= idMap.size()
            || idMap[oldFrom] < 0 || idMap[oldTo] < 0
            || (blocked != 0 && blocked != 1)
            || !loadedGraph.addRoad(idMap[oldFrom], idMap[oldTo])) {
            error = "Map file contains an invalid or duplicate road.";
            return false;
        }
        if (blocked == 1) {
            loadedGraph.setRoadBlocked(idMap[oldFrom], idMap[oldTo], true);
        }
    }

    std::string extraData;
    if (input >> extraData) {
        error = "Map file contains unexpected trailing data.";
        return false;
    }

    graph = std::move(loadedGraph);
    return true;
}

void FileManager::loadDemo(Graph& graph) const {
    graph.clear();

    const int northGate = graph.addJunction("North Gate", 120.0, 100.0);
    const int centralPark = graph.addJunction("Central Park", 400.0, 120.0);
    const int university = graph.addJunction("University", 760.0, 100.0);
    const int market = graph.addJunction("Market", 220.0, 300.0);
    const int hospital = graph.addJunction("Hospital", 540.0, 300.0);
    const int airport = graph.addJunction("Airport", 880.0, 340.0);
    const int museum = graph.addJunction("Museum", 100.0, 500.0);
    const int stadium = graph.addJunction("Stadium", 400.0, 500.0);
    const int oldTown = graph.addJunction("Old Town", 720.0, 500.0);

    graph.addRoad(northGate, centralPark);
    graph.addRoad(centralPark, university);
    graph.addRoad(northGate, market);
    graph.addRoad(centralPark, market);
    graph.addRoad(centralPark, hospital);
    graph.addRoad(university, hospital);
    graph.addRoad(university, airport);
    graph.addRoad(market, hospital);
    graph.addRoad(market, museum);
    graph.addRoad(market, stadium);
    graph.addRoad(hospital, stadium);
    graph.addRoad(hospital, oldTown);
    graph.addRoad(airport, oldTown);
    graph.addRoad(museum, stadium);
    graph.addRoad(stadium, oldTown);
}
