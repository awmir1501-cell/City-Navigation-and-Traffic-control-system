#include "Traffic.h"

#include <algorithm>

namespace {

const double greenSeconds = 4.0;
const double redSeconds = 3.0;
const double carSpeed = 100.0;

} // namespace

TrafficSignal::TrafficSignal()
    : junctionId(-1), active(false), green(true), elapsed(0.0) {}

TrafficSignal::TrafficSignal(int id, bool isActive)
    : junctionId(id), active(isActive), green(true), elapsed(0.0) {}

TrafficManager::TrafficManager()
    : running_(false), nextCarId_(0), nextEmergencyOrder_(0) {}

void TrafficManager::resetForGraph(const Graph& graph) {
    running_ = false;
    cars_.clear();
    signals_.clear();
    nextCarId_ = 0;
    nextEmergencyOrder_ = 0;

    signals_.reserve(graph.junctionSlots());
    for (std::size_t id = 0; id < graph.junctionSlots(); ++id) {
        signals_.emplace_back(
            static_cast<int>(id),
            graph.isValidJunctionId(static_cast<int>(id))
        );
    }
}

void TrafficManager::start() {
    running_ = true;
}

void TrafficManager::stop() {
    running_ = false;
}

bool TrafficManager::isRunning() const {
    return running_;
}

bool TrafficManager::spawnCar(
    const Graph& graph,
    int from,
    int to,
    bool emergency,
    int& carId,
    std::string& error
) {
    PathFinder pathFinder(graph);
    const RouteResult route = pathFinder.dijkstra(from, to);
    if (!route.found()) {
        error = "No unblocked route connects those junctions.";
        return false;
    }
    if (route.path.size() < 2) {
        error = "Choose two different junctions for a vehicle route.";
        return false;
    }

    carId = nextCarId_++;
    cars_.push_back(Car{
        carId,
        route.path,
        0,
        0.0,
        emergency,
        false,
        true
    });
    return true;
}

void TrafficManager::update(const Graph& graph, double elapsedSeconds) {
    if (!running_ || elapsedSeconds <= 0.0) {
        return;
    }

    for (TrafficSignal& signal : signals_) {
        if (!signal.active) {
            continue;
        }

        signal.elapsed += elapsedSeconds;
        while (signal.green && signal.elapsed >= greenSeconds) {
            signal.elapsed -= greenSeconds;
            signal.green = false;
        }
        while (!signal.green && signal.elapsed >= redSeconds) {
            signal.elapsed -= redSeconds;
            signal.green = true;
        }

        if (signal.green
            && (!signal.emergencyQueue.empty() || !signal.regularQueue.empty())) {
            serveOneCar(signal);
        }
    }

    for (Car& car : cars_) {
        if (car.active && !car.waiting) {
            moveCar(car, graph, elapsedSeconds);
        }
    }
}

void TrafficManager::serveOneCar(TrafficSignal& signal) {
    int carId = -1;
    if (!signal.emergencyQueue.empty()) {
        HeapItem emergency = {0.0, -1};
        signal.emergencyQueue.pop(emergency);
        carId = emergency.value;
    } else {
        signal.regularQueue.dequeue(carId);
    }
    releaseCar(carId);
}

void TrafficManager::releaseCar(int carId) {
    if (carId < 0 || static_cast<std::size_t>(carId) >= cars_.size()) {
        return;
    }

    Car& car = cars_[carId];
    if (!car.active || !car.waiting) {
        return;
    }

    car.waiting = false;
    ++car.segmentIndex;
    car.progress = 0.0;
    if (car.segmentIndex + 1 >= car.route.size()) {
        car.active = false;
    }
}

void TrafficManager::moveCar(
    Car& car,
    const Graph& graph,
    double elapsedSeconds
) {
    double remainingDistance = carSpeed * elapsedSeconds;
    while (car.active && !car.waiting && remainingDistance >= 0.0) {
        if (car.segmentIndex + 1 >= car.route.size()) {
            car.active = false;
            return;
        }

        const int from = car.route[car.segmentIndex];
        const int to = car.route[car.segmentIndex + 1];
        const double roadLength = graph.getDistance(from, to);
        if (roadLength < 0.0) {
            car.active = false;
            return;
        }

        const double distanceToJunction = roadLength * (1.0 - car.progress);
        if (roadLength > 0.0 && remainingDistance < distanceToJunction) {
            car.progress += remainingDistance / roadLength;
            return;
        }

        if (roadLength > 0.0) {
            remainingDistance -= distanceToJunction;
        }
        car.progress = 1.0;

        if (to == car.route.back()) {
            car.active = false;
            return;
        }

        if (static_cast<std::size_t>(to) >= signals_.size()
            || !signals_[to].active) {
            car.active = false;
            return;
        }

        TrafficSignal& signal = signals_[to];
        if (!signal.green) {
            car.waiting = true;
            queueCar(car, signal);
            return;
        }

        ++car.segmentIndex;
        car.progress = 0.0;
        if (remainingDistance <= 0.0) {
            return;
        }
    }
}

void TrafficManager::queueCar(Car& car, TrafficSignal& signal) {
    if (car.emergency) {
        signal.emergencyQueue.push(
            static_cast<double>(nextEmergencyOrder_),
            car.id
        );
        ++nextEmergencyOrder_;
    } else {
        signal.regularQueue.enqueue(car.id);
    }
}

const std::vector<Car>& TrafficManager::getCars() const {
    return cars_;
}

const std::vector<TrafficSignal>& TrafficManager::getSignals() const {
    return signals_;
}

std::size_t TrafficManager::activeCarCount() const {
    std::size_t count = 0;
    for (const Car& car : cars_) {
        if (car.active) {
            ++count;
        }
    }
    return count;
}
