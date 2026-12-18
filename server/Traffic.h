#ifndef CITY_SIM_TRAFFIC_H
#define CITY_SIM_TRAFFIC_H

#include <cstddef>
#include <string>
#include <vector>

#include "Graph.h"
#include "PathFinder.h"
#include "ds/MinHeap.h"
#include "ds/Queue.h"

struct Car {
    int id;
    std::vector<int> route;
    std::size_t segmentIndex;
    double progress;
    bool emergency;
    bool waiting;
    bool active;
};

struct TrafficSignal {
    int junctionId;
    bool active;
    bool green;
    double elapsed;
    Queue<int> regularQueue;
    MinHeap emergencyQueue;

    TrafficSignal();
    TrafficSignal(int id, bool isActive);
};

class TrafficManager {
public:
    TrafficManager();

    // VIVA NOTE: resetForGraph creates one signal per junction and clears cars invalidated by map edits.
    void resetForGraph(const Graph& graph);

    void start();
    void stop();
    bool isRunning() const;

    // VIVA NOTE: spawnCar gets a Dijkstra route before adding a car to the simulation array.
    bool spawnCar(
        const Graph& graph,
        int from,
        int to,
        bool emergency,
        int& carId,
        std::string& error
    );

    // VIVA NOTE: update advances signal timers, serves one queued car per green signal, and moves cars.
    void update(const Graph& graph, double elapsedSeconds);

    const std::vector<Car>& getCars() const;
    const std::vector<TrafficSignal>& getSignals() const;
    std::size_t activeCarCount() const;

private:
    void serveOneCar(TrafficSignal& signal);
    void releaseCar(int carId);
    void moveCar(Car& car, const Graph& graph, double elapsedSeconds);
    void queueCar(Car& car, TrafficSignal& signal);

    bool running_;
    int nextCarId_;
    int nextEmergencyOrder_;
    std::vector<Car> cars_;
    std::vector<TrafficSignal> signals_;
};

#endif
