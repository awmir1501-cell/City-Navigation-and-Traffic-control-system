#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "../FileManager.h"
#include "../ds/BST.h"
#include "../ds/MinHeap.h"
#include "../ds/Queue.h"
#include "../ds/Stack.h"
#include "../ds/UnionFind.h"
#include "../Graph.h"
#include "../MST.h"
#include "../PathFinder.h"
#include "../Search.h"
#include "../Traffic.h"

// VIVA NOTE: This test checks last-in, first-out behavior using the custom Stack.
void testStack() {
    Stack<int> stack;
    int value = 0;

    assert(stack.empty());
    assert(!stack.pop(value));

    stack.push(10);
    stack.push(20);
    assert(stack.size() == 2);
    assert(stack.top(value) && value == 20);
    assert(stack.pop(value) && value == 20);
    assert(stack.pop(value) && value == 10);
    assert(stack.empty());
}

// VIVA NOTE: This test checks first-in, first-out behavior using the linked Queue.
void testQueue() {
    Queue<int> queue;
    int value = 0;

    assert(queue.empty());
    assert(!queue.dequeue(value));

    queue.enqueue(10);
    queue.enqueue(20);
    assert(queue.size() == 2);
    assert(queue.front(value) && value == 10);
    assert(queue.dequeue(value) && value == 10);
    assert(queue.dequeue(value) && value == 20);
    assert(queue.empty());
    queue.enqueue(30);
    assert(queue.dequeue(value) && value == 30);
}

// VIVA NOTE: This test checks that MinHeap always removes the smallest priority first.
void testMinHeap() {
    MinHeap heap;
    HeapItem item = {0, 0};

    assert(!heap.pop(item));

    heap.push(5, 50);
    heap.push(2, 20);
    heap.push(2, 21);
    assert(heap.size() == 3);
    assert(heap.top(item) && item.priority == 2 && item.value == 20);
    assert(heap.pop(item) && item.priority == 2 && item.value == 20);
    assert(heap.pop(item) && item.priority == 2 && item.value == 21);
    assert(heap.pop(item) && item.priority == 5 && item.value == 50);
    assert(heap.empty());
}

// VIVA NOTE: This test checks BST insertion, both searches, duplicate names, and sorted traversal.
void testBST() {
    BST tree;
    int foundId = -1;
    std::string foundName;

    assert(tree.insert("Market", 1));
    assert(tree.insert("Airport", 2));
    assert(tree.insert("University", 3));
    assert(!tree.insert("Market", 4));
    assert(tree.searchByName("University", foundId) && foundId == 3);
    assert(tree.searchById(2, foundName) && foundName == "Airport");
    assert(!tree.searchByName("Unknown", foundId));

    const std::vector<JunctionRecord> sorted = tree.inOrderTraversal();
    assert(sorted.size() == 3);
    assert(sorted[0].name == "Airport");
    assert(sorted[1].name == "Market");
    assert(sorted[2].name == "University");
}

// VIVA NOTE: This test checks that UnionFind joins sets and detects already-connected items.
void testUnionFind() {
    UnionFind groups(5);

    assert(groups.size() == 5);
    assert(groups.unite(0, 1));
    assert(groups.unite(1, 2));
    assert(groups.connected(0, 2));
    assert(!groups.connected(0, 4));
    assert(!groups.unite(0, 2));
    assert(groups.find(5) == -1);
}

// VIVA NOTE: This test checks that each road appears in the list and matrix with its distance.
void testGraph() {
    Graph graph;
    const int first = graph.addJunction("A", 0.0, 0.0);
    const int second = graph.addJunction("B", 3.0, 4.0);
    const int third = graph.addJunction("C", 10.0, 10.0);

    assert(first == 0 && second == 1 && third == 2);
    assert(graph.addJunction("A", 20.0, 20.0) == -1);
    assert(graph.addRoad(first, second));
    assert(!graph.addRoad(first, second));
    assert(!graph.addRoad(first, first));
    assert(!graph.addRoad(first, 9));
    assert(!graph.hasRoad(first, first));

    assert(graph.getJunctions().size() == 3);
    assert(graph.getRoads().size() == 1);
    assert(graph.getAdjacencyList()[first].size() == 1);
    assert(graph.getAdjacencyList()[first][0].id == second);
    assert(std::fabs(graph.getDistance(first, second) - 5.0) < 0.001);
    assert(graph.getAdjacencyMatrix()[first][second] == graph.getAdjacencyMatrix()[second][first]);
    assert(graph.getDistance(first, third) == -1.0);

    assert(graph.setRoadBlocked(first, second, true));
    assert(graph.isRoadBlocked(second, first));
    assert(graph.removeRoad(first, second));
    assert(!graph.hasRoad(first, second));
    assert(graph.removeJunction(third));
    assert(!graph.isValidJunctionId(third));

    const int replacement = graph.addJunction("C", 10.0, 10.0);
    assert(replacement == 3);
}

// VIVA NOTE: This test compares the shortest weighted route with the fewest-stop route.
void testPathFinder() {
    Graph graph;
    const int a = graph.addJunction("A", 0.0, 0.0);
    const int b = graph.addJunction("B", 1.0, 0.0);
    const int c = graph.addJunction("C", 2.0, 0.0);
    const int d = graph.addJunction("D", 3.0, 0.0);
    graph.addRoad(a, b);
    graph.addRoad(b, c);
    graph.addRoad(a, c);
    graph.addRoad(c, d);
    graph.setRoadBlocked(a, c, true);

    PathFinder pathFinder(graph);
    const RouteResult shortest = pathFinder.dijkstra(a, d);
    const RouteResult fewest = pathFinder.bfsFewestStops(a, d);
    assert(shortest.found() && shortest.steps == 3);
    assert(std::fabs(shortest.distance - 3.0) < 0.001);
    assert(fewest.found() && fewest.steps == 3);
    assert(pathFinder.dfsIsConnected(a, d));
    assert(pathFinder.dfsIsConnectedRecursive(a, d));

    graph.setRoadBlocked(b, c, true);
    assert(!pathFinder.dijkstra(a, d).found());
    assert(!pathFinder.bfsFewestStops(a, d).found());
    assert(!pathFinder.dfsIsConnected(a, d));
    assert(!pathFinder.dfsIsConnectedRecursive(a, d));
}

// VIVA NOTE: This test verifies name search, partial matches, and both hand-written sorts.
void testSearchAndSorting() {
    Graph graph;
    graph.addJunction("University", 0.0, 0.0);
    graph.addJunction("Airport", 10.0, 0.0);
    graph.addJunction("Market", 20.0, 0.0);

    JunctionSearch search;
    search.rebuild(graph);
    const std::vector<JunctionRecord> matching = search.search("a", "name");
    assert(matching.size() == 2);
    assert(matching[0].name == "Airport");
    assert(matching[1].name == "Market");

    const std::vector<JunctionRecord> byId = search.search("2", "id");
    assert(byId.size() == 1 && byId[0].name == "Market");

    const std::vector<JunctionRecord> allByName = search.listSorted("name");
    assert(allByName[0].name == "Airport");
    assert(allByName[1].name == "Market");
    assert(allByName[2].name == "University");

    const std::vector<JunctionRecord> allById = search.listSorted("id");
    assert(allById[0].id == 0);
    assert(allById[1].id == 1);
    assert(allById[2].id == 2);
}

// VIVA NOTE: This test checks Kruskal's minimum-cost tree and confirms blocked roads are skipped.
void testMST() {
    Graph graph;
    const int a = graph.addJunction("A", 0.0, 0.0);
    const int b = graph.addJunction("B", 1.0, 0.0);
    const int c = graph.addJunction("C", 2.0, 0.0);
    const int d = graph.addJunction("D", 3.0, 0.0);
    graph.addRoad(a, b);
    graph.addRoad(b, c);
    graph.addRoad(a, c);
    graph.addRoad(c, d);

    KruskalMST algorithm;
    const MSTResult result = algorithm.build(graph);
    assert(result.connected);
    assert(result.edges.size() == 3);
    assert(std::fabs(result.totalCost - 3.0) < 0.001);

    graph.setRoadBlocked(b, c, true);
    const MSTResult afterBlock = algorithm.build(graph);
    assert(afterBlock.connected);
    assert(std::fabs(afterBlock.totalCost - 4.0) < 0.001);
}

// VIVA NOTE: This test saves then reloads a graph and verifies names, roads, and blocked state.
void testFileManager() {
    const std::string testPath = "server/tests/test-map.tmp";
    Graph original;
    const int first = original.addJunction("First Place", 10.0, 20.0);
    const int removed = original.addJunction("Removed Place", 30.0, 40.0);
    const int last = original.addJunction("Last Place", 50.0, 60.0);
    original.addRoad(first, last);
    original.setRoadBlocked(first, last, true);
    original.removeJunction(removed);

    FileManager files;
    std::string error;
    assert(files.saveMap(original, testPath, error));

    Graph loaded;
    assert(files.loadMap(loaded, testPath, error));
    assert(loaded.junctionCount() == 2);
    assert(loaded.roadCount() == 1);
    assert(loaded.getJunctions()[0].name == "First Place");
    assert(loaded.getJunctions()[1].name == "Last Place");
    assert(loaded.isRoadBlocked(0, 1));
    std::remove(testPath.c_str());

    Graph demo;
    assert(files.loadMap(demo, "data/map.txt", error));
    assert(demo.junctionCount() == 9);
    assert(demo.roadCount() == 15);
}

// VIVA NOTE: This test confirms emergency cars leave a red-signal queue before regular cars.
void testTraffic() {
    Graph graph;
    const int start = graph.addJunction("Start", 0.0, 0.0);
    const int signalJunction = graph.addJunction("Signal", 500.0, 0.0);
    const int destination = graph.addJunction("Destination", 1000.0, 0.0);
    graph.addRoad(start, signalJunction);
    graph.addRoad(signalJunction, destination);

    TrafficManager traffic;
    traffic.resetForGraph(graph);
    std::string error;
    int regularId = -1;
    int emergencyId = -1;
    assert(traffic.spawnCar(graph, start, destination, false, regularId, error));
    assert(traffic.spawnCar(graph, start, destination, true, emergencyId, error));
    traffic.start();

    for (int tick = 0; tick < 50; ++tick) {
        traffic.update(graph, 0.1);
    }
    assert(traffic.getSignals()[signalJunction].regularQueue.size() == 1);
    assert(traffic.getSignals()[signalJunction].emergencyQueue.size() == 1);

    for (int tick = 0; tick < 20; ++tick) {
        traffic.update(graph, 0.1);
    }
    assert(traffic.getCars()[regularId].waiting);
    assert(!traffic.getCars()[emergencyId].waiting);
}

int main() {
    testStack();
    testQueue();
    testMinHeap();
    testBST();
    testUnionFind();
    testGraph();
    testPathFinder();
    testSearchAndSorting();
    testMST();
    testFileManager();
    testTraffic();

    std::cout << "All project algorithm and data structure tests passed.\n";
    return 0;
}
