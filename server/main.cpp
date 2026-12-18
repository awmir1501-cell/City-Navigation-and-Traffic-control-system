#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <mutex>
#include <string>
#include <vector>

#include "FileManager.h"
#include "Graph.h"
#include "MST.h"
#include "PathFinder.h"
#include "Search.h"
#include "Traffic.h"
#include "ds/Stack.h"
#include <httplib.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

namespace {

struct RouteSelection {
    bool valid;
    int from;
    int to;
    std::string mode;
    RouteResult result;

    RouteSelection()
        : valid(false), from(-1), to(-1), mode("shortest"), result{{}, 0.0, 0} {}
};

void sendJson(httplib::Response& response, int status, const json& body) {
    response.status = status;
    response.set_content(body.dump(2), "application/json");
}

void sendError(httplib::Response& response, int status, const std::string& message) {
    sendJson(response, status, json{{"error", message}});
}

bool readInteger(const json& value, int& result) {
    if (value.is_number_unsigned()) {
        const unsigned long long parsed = value.get<unsigned long long>();
        if (parsed > static_cast<unsigned long long>(std::numeric_limits<int>::max())) {
            return false;
        }
        result = static_cast<int>(parsed);
        return true;
    }

    if (!value.is_number_integer()) {
        return false;
    }

    const long long parsed = value.get<long long>();
    if (parsed < std::numeric_limits<int>::min()
        || parsed > std::numeric_limits<int>::max()) {
        return false;
    }

    result = static_cast<int>(parsed);
    return true;
}

bool readIntegerText(const std::string& text, int& result) {
    if (text.empty()) {
        return false;
    }

    long long value = 0;
    for (char character : text) {
        if (character < '0' || character > '9') {
            return false;
        }
        value = value * 10 + (character - '0');
        if (value > std::numeric_limits<int>::max()) {
            return false;
        }
    }
    result = static_cast<int>(value);
    return true;
}

bool readCoordinate(const json& body, const char* key, double& result) {
    if (!body.contains(key) || !body[key].is_number()) {
        return false;
    }
    result = body[key].get<double>();
    return std::isfinite(result);
}

bool parseJsonBody(
    const httplib::Request& request,
    json& body,
    httplib::Response& response
) {
    body = json::parse(request.body, nullptr, false);
    if (body.is_discarded()) {
        sendError(response, 400, "Request body must contain valid JSON.");
        return false;
    }
    if (!body.is_object()) {
        sendError(response, 400, "Request body must be a JSON object.");
        return false;
    }
    return true;
}

RouteResult findRoute(const Graph& graph, int from, int to, const std::string& mode) {
    PathFinder pathFinder(graph);
    if (mode == "fewest") {
        return pathFinder.bfsFewestStops(from, to);
    }
    return pathFinder.dijkstra(from, to);
}

json routeJson(
    const RouteResult& route,
    int from,
    int to,
    const std::string& mode
) {
    return {
        {"found", route.found()},
        {"from", from},
        {"to", to},
        {"mode", mode},
        {"path", route.path},
        {"distance", route.distance},
        {"steps", route.steps},
        {"junctions", route.found() ? route.path.size() : 0}
    };
}

void recalculateCurrentRoute(const Graph& graph, RouteSelection& current) {
    if (!current.valid) {
        return;
    }
    if (!graph.isValidJunctionId(current.from) || !graph.isValidJunctionId(current.to)) {
        current.valid = false;
        return;
    }
    current.result = findRoute(graph, current.from, current.to, current.mode);
}

void refreshAfterGraphChange(
    const Graph& graph,
    TrafficManager& traffic,
    JunctionSearch& search,
    RouteSelection& current,
    Stack<RouteSelection>& history,
    Clock::time_point& lastSimulationUpdate,
    bool clearHistory = false
) {
    traffic.resetForGraph(graph);
    search.rebuild(graph);
    if (clearHistory) {
        history.clear();
    }
    recalculateCurrentRoute(graph, current);
    lastSimulationUpdate = Clock::now();
}

json makeMapJson(const Graph& graph) {
    json junctions = json::array();
    for (const Junction& junction : graph.getJunctions()) {
        if (!junction.active) {
            continue;
        }
        junctions.push_back({
            {"id", junction.id},
            {"name", junction.name},
            {"x", junction.x},
            {"y", junction.y}
        });
    }

    json roads = json::array();
    for (const Road& road : graph.getRoads()) {
        if (!road.active) {
            continue;
        }
        roads.push_back({
            {"from", road.from},
            {"to", road.to},
            {"length", road.length},
            {"blocked", road.blocked}
        });
    }

    return {
        {"junctions", junctions},
        {"roads", roads},
        {"distanceMatrix", graph.getAdjacencyMatrix()},
        {"counts", {
            {"junctions", graph.junctionCount()},
            {"roads", graph.roadCount()}
        }}
    };
}

json carStateJson(const Car& car) {
    if (car.segmentIndex + 1 >= car.route.size()) {
        return json::object();
    }
    return {
        {"id", car.id},
        {"from", car.route[car.segmentIndex]},
        {"to", car.route[car.segmentIndex + 1]},
        {"progress", car.progress},
        {"type", car.emergency ? "emergency" : "normal"},
        {"waiting", car.waiting}
    };
}

json simulationStateJson(const TrafficManager& traffic) {
    json cars = json::array();
    for (const Car& car : traffic.getCars()) {
        if (car.active) {
            cars.push_back(carStateJson(car));
        }
    }

    json signals = json::array();
    for (const TrafficSignal& signal : traffic.getSignals()) {
        if (!signal.active) {
            continue;
        }
        signals.push_back({
            {"junctionId", signal.junctionId},
            {"state", signal.green ? "green" : "red"},
            {"queueLength", signal.regularQueue.size() + signal.emergencyQueue.size()},
            {"regularQueueLength", signal.regularQueue.size()},
            {"emergencyQueueLength", signal.emergencyQueue.size()}
        });
    }

    return {
        {"running", traffic.isRunning()},
        {"cars", cars},
        {"signals", signals}
    };
}

} // namespace

int main() {
    httplib::Server server;
    Graph graph;

    FileManager fileManager;
    std::string fileError;
    if (!fileManager.loadMap(graph, "data/map.txt", fileError)) {
        std::cerr << "Map startup warning: " << fileError << '\n';
    }

    JunctionSearch junctionSearch;
    junctionSearch.rebuild(graph);
    KruskalMST mst;
    TrafficManager traffic;
    traffic.resetForGraph(graph);
    RouteSelection currentRoute;
    Stack<RouteSelection> routeHistory;
    std::mutex stateMutex;
    Clock::time_point lastSimulationUpdate = Clock::now();

    // VIVA NOTE: GET returns a consistent snapshot of junctions, roads, and the distance matrix.
    server.Get("/api/map", [&graph, &stateMutex](
        const httplib::Request&,
        httplib::Response& response
    ) {
        std::lock_guard<std::mutex> lock(stateMutex);
        sendJson(response, 200, makeMapJson(graph));
    });

    // VIVA NOTE: This route validates input and adds a named vertex to the Graph.
    server.Post("/api/junction", [&](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        json body;
        if (!parseJsonBody(request, body, response)) {
            return;
        }
        if (!body.contains("name") || !body["name"].is_string()) {
            sendError(response, 400, "Field 'name' must be a string.");
            return;
        }

        const std::string name = body["name"].get<std::string>();
        if (name.find_first_not_of(" \t\r\n") == std::string::npos || name.size() > 60) {
            sendError(response, 400, "Junction name must be non-empty and at most 60 characters.");
            return;
        }

        double x = 0.0;
        double y = 0.0;
        if (!readCoordinate(body, "x", x) || !readCoordinate(body, "y", y)) {
            sendError(response, 400, "Fields 'x' and 'y' must be finite numbers.");
            return;
        }
        if (x < 0.0 || x > 1000.0 || y < 0.0 || y > 600.0) {
            sendError(response, 400, "Junction coordinates must be inside the 1000 by 600 map.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        const int id = graph.addJunction(name, x, y);
        if (id < 0) {
            sendError(response, 409, "A junction with that name already exists.");
            return;
        }
        refreshAfterGraphChange(
            graph, traffic, junctionSearch, currentRoute, routeHistory, lastSimulationUpdate
        );
        sendJson(response, 201, json{{"id", id}, {"name", name}});
    });

    // VIVA NOTE: Removing a vertex also removes its incident roads and preserves other IDs.
    server.Delete(R"(/api/junction/(\d+))", [&](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        int id = -1;
        if (request.matches.size() < 2 || !readIntegerText(request.matches[1], id)) {
            sendError(response, 400, "Junction ID in the URL is invalid.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        if (!graph.removeJunction(id)) {
            sendError(response, 404, "Junction does not exist.");
            return;
        }
        refreshAfterGraphChange(
            graph, traffic, junctionSearch, currentRoute, routeHistory, lastSimulationUpdate
        );
        sendJson(response, 200, json{{"removed", id}});
    });

    // VIVA NOTE: This route calculates a road's Euclidean weight and updates both graph stores.
    server.Post("/api/road", [&](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        json body;
        if (!parseJsonBody(request, body, response)) {
            return;
        }
        if (!body.contains("from") || !body.contains("to")) {
            sendError(response, 400, "Fields 'from' and 'to' are required.");
            return;
        }

        int from = -1;
        int to = -1;
        if (!readInteger(body["from"], from) || !readInteger(body["to"], to)) {
            sendError(response, 400, "Road endpoints must be integer junction IDs.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        if (!graph.isValidJunctionId(from) || !graph.isValidJunctionId(to)) {
            sendError(response, 400, "Road endpoint does not identify an existing junction.");
            return;
        }
        if (!graph.addRoad(from, to)) {
            sendError(response, 409, "Road is invalid or already exists.");
            return;
        }
        refreshAfterGraphChange(
            graph, traffic, junctionSearch, currentRoute, routeHistory, lastSimulationUpdate
        );
        sendJson(response, 201, json{
            {"from", from},
            {"to", to},
            {"length", graph.getDistance(from, to)}
        });
    });

    // VIVA NOTE: This route removes an undirected road from the list and matrix.
    server.Delete("/api/road", [&](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        json body;
        if (!parseJsonBody(request, body, response)) {
            return;
        }
        int from = -1;
        int to = -1;
        if (!body.contains("from") || !body.contains("to")
            || !readInteger(body["from"], from) || !readInteger(body["to"], to)) {
            sendError(response, 400, "Road endpoints must be integer junction IDs.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        if (!graph.removeRoad(from, to)) {
            sendError(response, 404, "Road does not exist.");
            return;
        }
        refreshAfterGraphChange(
            graph, traffic, junctionSearch, currentRoute, routeHistory, lastSimulationUpdate
        );
        sendJson(response, 200, json{{"removed", true}, {"from", from}, {"to", to}});
    });

    // VIVA NOTE: Blocking changes edge availability so every route algorithm skips that road.
    server.Post("/api/road/block", [&](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        json body;
        if (!parseJsonBody(request, body, response)) {
            return;
        }
        int from = -1;
        int to = -1;
        if (!body.contains("from") || !body.contains("to")
            || !readInteger(body["from"], from) || !readInteger(body["to"], to)) {
            sendError(response, 400, "Road endpoints must be integer junction IDs.");
            return;
        }
        if (body.contains("blocked") && !body["blocked"].is_boolean()) {
            sendError(response, 400, "Field 'blocked' must be true or false.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        if (!graph.hasRoad(from, to)) {
            sendError(response, 404, "Road does not exist.");
            return;
        }
        const bool blocked = body.contains("blocked")
            ? body["blocked"].get<bool>()
            : !graph.isRoadBlocked(from, to);
        graph.setRoadBlocked(from, to, blocked);
        refreshAfterGraphChange(
            graph, traffic, junctionSearch, currentRoute, routeHistory, lastSimulationUpdate
        );
        sendJson(response, 200, json{
            {"from", from},
            {"to", to},
            {"blocked", blocked},
            {"currentRoute", currentRoute.valid
                ? routeJson(currentRoute.result, currentRoute.from, currentRoute.to, currentRoute.mode)
                : json(nullptr)}
        });
    });

    // VIVA NOTE: This route selects Dijkstra or BFS and pushes the old result onto the Stack.
    server.Post("/api/route", [&](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        json body;
        if (!parseJsonBody(request, body, response)) {
            return;
        }
        int from = -1;
        int to = -1;
        if (!body.contains("from") || !body.contains("to")
            || !readInteger(body["from"], from) || !readInteger(body["to"], to)) {
            sendError(response, 400, "Route endpoints must be integer junction IDs.");
            return;
        }
        std::string mode = "shortest";
        if (body.contains("mode")) {
            if (!body["mode"].is_string()) {
                sendError(response, 400, "Field 'mode' must be 'shortest' or 'fewest'.");
                return;
            }
            mode = body["mode"].get<std::string>();
        }
        if (mode != "shortest" && mode != "fewest") {
            sendError(response, 400, "Mode must be 'shortest' or 'fewest'.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        if (!graph.isValidJunctionId(from) || !graph.isValidJunctionId(to)) {
            sendError(response, 400, "Route endpoint does not identify an existing junction.");
            return;
        }
        RouteResult route = findRoute(graph, from, to, mode);
        if (!route.found()) {
            sendError(response, 404, "No unblocked route connects those junctions.");
            return;
        }
        if (currentRoute.valid) {
            routeHistory.push(currentRoute);
        }
        currentRoute.valid = true;
        currentRoute.from = from;
        currentRoute.to = to;
        currentRoute.mode = mode;
        currentRoute.result = route;
        sendJson(response, 200, routeJson(route, from, to, mode));
    });

    // VIVA NOTE: Both DFS implementations answer the same connectivity query for comparison.
    server.Post("/api/connected", [&graph, &stateMutex](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        json body;
        if (!parseJsonBody(request, body, response)) {
            return;
        }
        int from = -1;
        int to = -1;
        if (!body.contains("from") || !body.contains("to")
            || !readInteger(body["from"], from) || !readInteger(body["to"], to)) {
            sendError(response, 400, "Connection endpoints must be integer junction IDs.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        PathFinder pathFinder(graph);
        if (!graph.isValidJunctionId(from) || !graph.isValidJunctionId(to)) {
            sendError(response, 400, "Connection endpoint does not identify an existing junction.");
            return;
        }
        sendJson(response, 200, json{
            {"connected", pathFinder.dfsIsConnected(from, to)},
            {"recursive", pathFinder.dfsIsConnectedRecursive(from, to)}
        });
    });

    // VIVA NOTE: Back pops the previous route selection and recalculates it against the current graph.
    server.Post("/api/back", [&](
        const httplib::Request&,
        httplib::Response& response
    ) {
        std::lock_guard<std::mutex> lock(stateMutex);
        RouteSelection previous;
        while (routeHistory.pop(previous)) {
            if (!graph.isValidJunctionId(previous.from)
                || !graph.isValidJunctionId(previous.to)) {
                continue;
            }
            previous.result = findRoute(
                graph, previous.from, previous.to, previous.mode
            );
            if (!previous.result.found()) {
                continue;
            }
            currentRoute = previous;
            sendJson(response, 200, routeJson(
                currentRoute.result,
                currentRoute.from,
                currentRoute.to,
                currentRoute.mode
            ));
            return;
        }
        sendError(response, 404, "There is no previous route in history.");
    });

    // VIVA NOTE: Search uses the BST and hand-written Merge Sort or Quick Sort.
    server.Get("/api/search", [&junctionSearch, &stateMutex](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        const std::string query = request.has_param("q")
            ? request.get_param_value("q")
            : "";
        const std::string sortBy = request.has_param("sort")
            ? request.get_param_value("sort")
            : "name";
        if (sortBy != "name" && sortBy != "id") {
            sendError(response, 400, "Sort must be 'name' or 'id'.");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        const std::vector<JunctionRecord> results =
            junctionSearch.search(query, sortBy);
        json junctions = json::array();
        for (const JunctionRecord& junction : results) {
            junctions.push_back({{"id", junction.id}, {"name", junction.name}});
        }
        sendJson(response, 200, json{
            {"results", junctions},
            {"sort", sortBy},
            {"algorithm", sortBy == "name"
                ? "BST + Merge Sort, O(n log n)"
                : "BST + Quick Sort, average O(n log n)"}
        });
    });

    // VIVA NOTE: The MST endpoint runs Kruskal with MinHeap and UnionFind.
    server.Get("/api/mst", [&graph, &mst, &stateMutex](
        const httplib::Request&,
        httplib::Response& response
    ) {
        std::lock_guard<std::mutex> lock(stateMutex);
        const MSTResult result = mst.build(graph);
        json edges = json::array();
        for (const Road& road : result.edges) {
            edges.push_back({
                {"from", road.from},
                {"to", road.to},
                {"length", road.length}
            });
        }
        sendJson(response, 200, json{
            {"edges", edges},
            {"totalCost", result.totalCost},
            {"components", result.components},
            {"connected", result.connected}
        });
    });

    // VIVA NOTE: Polling advances C++ simulation time and returns cars, signal states, and queues.
    server.Get("/api/sim/state", [&](
        const httplib::Request&,
        httplib::Response& response
    ) {
        std::lock_guard<std::mutex> lock(stateMutex);
        const Clock::time_point now = Clock::now();
        double elapsed = std::chrono::duration<double>(
            now - lastSimulationUpdate
        ).count();
        lastSimulationUpdate = now;
        elapsed = std::min(elapsed, 0.25);
        traffic.update(graph, elapsed);
        sendJson(response, 200, simulationStateJson(traffic));
    });

    // VIVA NOTE: Controls start, stop, clear, or spawn normal and emergency vehicles.
    server.Post("/api/sim/control", [&](
        const httplib::Request& request,
        httplib::Response& response
    ) {
        json body;
        if (!parseJsonBody(request, body, response)) {
            return;
        }
        if (!body.contains("action") || !body["action"].is_string()) {
            sendError(response, 400, "Field 'action' must be a string.");
            return;
        }
        const std::string action = body["action"].get<std::string>();

        std::lock_guard<std::mutex> lock(stateMutex);
        if (action == "start") {
            traffic.start();
            lastSimulationUpdate = Clock::now();
            sendJson(response, 200, json{{"running", true}});
            return;
        }
        if (action == "stop") {
            traffic.stop();
            sendJson(response, 200, json{{"running", false}});
            return;
        }
        if (action == "clear") {
            traffic.resetForGraph(graph);
            sendJson(response, 200, json{{"cleared", true}});
            return;
        }
        if (action != "spawn" && action != "spawnEmergency") {
            sendError(response, 400, "Action must be start, stop, clear, spawn, or spawnEmergency.");
            return;
        }

        int from = -1;
        int to = -1;
        if (!body.contains("from") || !body.contains("to")
            || !readInteger(body["from"], from) || !readInteger(body["to"], to)) {
            sendError(response, 400, "Vehicle spawn requires integer 'from' and 'to' IDs.");
            return;
        }
        int carId = -1;
        std::string error;
        const bool emergency = action == "spawnEmergency";
        if (!traffic.spawnCar(graph, from, to, emergency, carId, error)) {
            sendError(response, 400, error);
            return;
        }
        sendJson(response, 201, json{
            {"carId", carId},
            {"type", emergency ? "emergency" : "normal"}
        });
    });

    // VIVA NOTE: Save delegates plain-text map persistence to FileManager.
    server.Post("/api/save", [&](
        const httplib::Request&,
        httplib::Response& response
    ) {
        std::lock_guard<std::mutex> lock(stateMutex);
        std::string error;
        if (!fileManager.saveMap(graph, "data/map.txt", error)) {
            sendError(response, 500, error);
            return;
        }
        sendJson(response, 200, json{{"saved", true}, {"path", "data/map.txt"}});
    });

    // VIVA NOTE: Load validates the file before replacing the current graph.
    server.Post("/api/load", [&](
        const httplib::Request&,
        httplib::Response& response
    ) {
        std::lock_guard<std::mutex> lock(stateMutex);
        std::string error;
        if (!fileManager.loadMap(graph, "data/map.txt", error)) {
            sendError(response, 400, error);
            return;
        }
        refreshAfterGraphChange(
            graph, traffic, junctionSearch, currentRoute, routeHistory, lastSimulationUpdate, true
        );
        sendJson(response, 200, makeMapJson(graph));
    });

    // VIVA NOTE: The demo endpoint creates a connected sample city for viva demonstrations.
    server.Post("/api/demo", [&](
        const httplib::Request&,
        httplib::Response& response
    ) {
        std::lock_guard<std::mutex> lock(stateMutex);
        fileManager.loadDemo(graph);
        refreshAfterGraphChange(
            graph, traffic, junctionSearch, currentRoute, routeHistory, lastSimulationUpdate, true
        );
        sendJson(response, 200, makeMapJson(graph));
    });

    // VIVA NOTE: The same local C++ server serves the plain web folder and its JSON API.
    if (!server.set_mount_point("/", "./web")) {
        std::cerr << "Error: could not serve ./web. Run the server from the project root.\n";
        return 1;
    }

    const char* configuredHost = std::getenv("HOST");
    const std::string host = configuredHost != nullptr && configuredHost[0] != '\0'
        ? configuredHost
        : "127.0.0.1";
    int port = 8080;
    const char* configuredPort = std::getenv("PORT");
    if (configuredPort != nullptr && configuredPort[0] != '\0') {
        char* end = nullptr;
        errno = 0;
        const long parsedPort = std::strtol(configuredPort, &end, 10);
        if (errno == ERANGE || end == configuredPort || *end != '\0'
            || parsedPort < 1 || parsedPort > 65535) {
            std::cerr << "Error: PORT must be an integer from 1 to 65535.\n";
            return 1;
        }
        port = static_cast<int>(parsedPort);
    }

    std::cout << "City Navigation Simulator listening on " << host << ':' << port << '\n';
    if (!server.listen(host.c_str(), port)) {
        std::cerr << "Error: could not start the server on " << host << ':' << port << ".\n";
        return 1;
    }
    return 0;
}
