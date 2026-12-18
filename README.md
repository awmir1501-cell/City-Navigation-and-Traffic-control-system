# City Navigation and Traffic Simulator

COMSATS University Islamabad, Wah Campus — DSA semester project

This project is a small, local city-map simulator. Junctions are graph vertices, roads are weighted undirected edges, and a C++17 server owns the map, algorithms, and traffic state. The browser only sends user actions, displays JSON results, draws the map, and animates the server's simulation state.

## Requirements

- Windows with VS Code
- g++ from w64devkit at `C:\w64devkit\bin\g++.exe`
- C++17 support
- The included header-only libraries:
  - cpp-httplib v0.72.0: `server/include/httplib.h`
  - nlohmann/json v3.12.0: `server/include/nlohmann/json.hpp`

No npm, frontend framework, or separate web server is required. The server links with `-lws2_32 -lwsock32`.

## Build and run

1. Open this project folder in VS Code.
2. Press **Ctrl+Shift+B** to run **Build City Sim Server**.
3. Open a terminal in the project root and run:

   ```powershell
   .\server\server.exe
   ```

4. Open [http://localhost:8080](http://localhost:8080).
5. To run the C++ checks, use **Terminal → Run Task → Run Data Structure Tests**.

The server reads `data/map.txt` at startup. The checked-in file is a nine-junction demo city. Save and load operations use this same path, relative to the project root. If the map file is invalid, the server prints the error instead of silently replacing it with a different map.

The tasks compile with `-std=c++17 -Wall -Wextra -pedantic`; the server task also links Winsock. To build manually from PowerShell:

```powershell
& 'C:\w64devkit\bin\g++.exe' -std=c++17 -Wall -Wextra -pedantic -I '.\server\include' '.\server\main.cpp' '.\server\Graph.cpp' '.\server\PathFinder.cpp' '.\server\Traffic.cpp' '.\server\Search.cpp' '.\server\MST.cpp' '.\server\FileManager.cpp' -o '.\server\server.exe' -lws2_32 -lwsock32
```

## Project layout

```text
.
├── .vscode/tasks.json
├── data/map.txt
├── server/
│   ├── Graph.h / Graph.cpp
│   ├── PathFinder.h / PathFinder.cpp
│   ├── Traffic.h / Traffic.cpp
│   ├── Search.h / Search.cpp
│   ├── MST.h / MST.cpp
│   ├── FileManager.h / FileManager.cpp
│   ├── ds/
│   │   ├── Stack.h
│   │   ├── Queue.h
│   │   ├── MinHeap.h
│   │   ├── BST.h
│   │   └── UnionFind.h
│   ├── include/                 # Header-only dependencies
│   └── tests/test_data_structures.cpp
├── web/
│   ├── index.html
│   ├── style.css
│   └── app.js
└── README.md
```

## How to use the simulator

- **Place junction:** enter a unique name, select the tool, and click the canvas.
- **Connect road:** select the tool and click two different junctions. Road length is the Euclidean distance between their map coordinates.
- **Remove junction/road:** select the matching tool and click the junction or road. Removing a junction also removes its attached roads. Surviving junction IDs stay stable.
- **Block/unblock:** click a road with the block tool. Routing, connectivity, and MST ignore blocked roads.
- **Find both routes:** choose start and destination. The teal route minimizes distance; the purple route minimizes road count.
- **Connectivity:** runs iterative Stack-based DFS and recursive DFS and reports whether the destination is reachable.
- **Traffic:** spawn a car or emergency vehicle between the selected endpoints, then start the simulation. Signals cycle green/red. Regular cars wait FIFO; the emergency min-heap is served ahead of the regular queue.
- **Search and sort:** search by name, partial name, or ID. Results can be sorted by name with Merge Sort or ID with Quick Sort. Click a result to center the map on it.
- **MST:** toggle Kruskal's cheapest unblocked network overlay and total cost.
- **Back:** restores the previous route selection from the custom Stack and recalculates it against the current graph.
- **Save/load/demo:** save to or load from `data/map.txt`; the demo button rebuilds the sample map. Map changes made after loading are not saved until **Save map** is pressed.
- **Map view:** drag to pan, use the wheel or zoom buttons to zoom, and use the theme button for light/dark mode.

The server state is in memory except for the explicit map file save/load. Cars and signal queues reset when the map topology changes.

## Deploy to Vercel

The root `Dockerfile` builds and runs the C++ server in Vercel's Container Runtime. Import this repository into Vercel and deploy it; if Vercel does not select the Container framework automatically, set the project's Framework Preset to **Container**. The container listens on `0.0.0.0:80` by default. `HOST` and `PORT` can be overridden with environment variables.

This deployment is suitable for a demo, not durable shared state: the graph and simulation live in server memory, and saved map changes are written to the container filesystem. Restarts or multiple instances can therefore lose or diverge state. The API also has no authentication, so anyone who can reach the deployment can change its map.

## Data structures and algorithms (viva reference)

| Structure / algorithm | Where it is used | Complexity |
|---|---|---|
| Adjacency list | `Graph`: enumerate roads connected to a junction | `O(V + E)` space |
| Adjacency matrix | `Graph`: direct road distance lookup; `-1` means no edge | `O(V²)` space, `O(1)` lookup |
| Custom `Stack<T>` | Route history and iterative DFS | push/pop `O(1)` amortized |
| Custom linked `Queue<T>` | BFS frontier and regular signal queues | enqueue/dequeue `O(1)` |
| Custom `MinHeap` | Dijkstra's frontier, Kruskal's edge order, emergency queues | push/pop `O(log n)` |
| Dijkstra | Shortest unblocked distance | `O((V + E) log V)` for this simple graph |
| BFS | Route with the fewest road segments | `O(V + E)` |
| Iterative/recursive DFS | Connectivity checks | `O(V + E)` |
| BST | Junction names and IDs; in-order traversal | name lookup `O(h)`, ID lookup `O(V)`; worst-case `h = V` |
| Merge Sort | Junction results sorted by name | `O(n log n)` time, `O(n)` extra space |
| Quick Sort | Junction results sorted by ID | average `O(n log n)`, worst `O(n²)` |
| Kruskal + UnionFind | Minimum spanning tree / forest | `O(E log E)` |
| UnionFind | Detect cycles while joining components | amortized `O(α(V))` per operation |
| FileManager | Text save/load | `O(V + E)` |

`V` is the number of active junctions, `E` the number of active roads, `h` the BST height, and `α` the inverse Ackermann function. The BST is intentionally unbalanced so its recursive insert/search behavior is straightforward to explain.

## API summary

All responses are JSON. Invalid requests return a non-2xx status and an `error` message.

| Method and route | Purpose |
|---|---|
| `GET /api/map` | Junctions, roads, counts, and distance matrix |
| `POST /api/junction` | Add `{ "name": "...", "x": 120, "y": 100 }` |
| `DELETE /api/junction/:id` | Remove a junction and its roads |
| `POST /api/road` | Add `{ "from": 0, "to": 1 }` |
| `DELETE /api/road` | Remove `{ "from": 0, "to": 1 }` |
| `POST /api/road/block` | Toggle `{ "from": 0, "to": 1 }`, or set `"blocked": true/false` |
| `POST /api/route` | Route for `{ "from": 0, "to": 2, "mode": "shortest" }`; mode may be `fewest` |
| `POST /api/connected` | Run both DFS checks for `{ "from": 0, "to": 2 }` |
| `POST /api/back` | Pop and restore the previous route selection |
| `GET /api/search?q=uni&sort=name` | BST search; sort is `name` or `id` |
| `GET /api/mst` | Kruskal edges, components, and total cost |
| `GET /api/sim/state` | Advance/read cars, signals, and queues |
| `POST /api/sim/control` | `start`, `stop`, `clear`, `spawn`, or `spawnEmergency` |
| `POST /api/save`, `POST /api/load` | Persist or reload `data/map.txt` |
| `POST /api/demo` | Rebuild the sample city |

## Tests

`server/tests/test_data_structures.cpp` checks the custom structures, graph edge cases, route selection and blocked roads, both DFS variants, search/sorting, Kruskal, save/load, and emergency queue priority. The VS Code **Run Data Structure Tests** task compiles the test program and all modules before running it.

The API and browser smoke checks cover:

- Loading the sample map and drawing its junctions and roads
- Creating/deleting map elements and blocking/unblocking a road
- Dijkstra, BFS, DFS, BST sorting, MST, and route history endpoints
- Normal and emergency vehicle creation and simulation state
- Saving, loading, and restoring the demo map

## Likely viva questions and answers

1. **Why store both an adjacency list and a matrix?**  
   The list visits only a junction's neighbors efficiently; the matrix answers whether a direct road exists and retrieves its distance in constant time.

2. **How do Dijkstra and BFS differ?**  
   Dijkstra uses road weights and a min-heap to minimize total distance. BFS uses a queue and minimizes the number of roads, regardless of their lengths.

3. **Why does Dijkstra skip blocked roads?**  
   A blocked edge is unavailable to traffic, so it must not be considered during route relaxation.

4. **How does the traffic queue work?**  
   Regular cars are inserted at the rear of a FIFO queue and leave from the front when the signal is green. Emergency vehicles are kept in a min-heap and are served first.

5. **How does the system check connectivity?**  
   It explores unblocked neighbors with both iterative DFS (custom Stack) and recursive DFS (the function call stack).

6. **What does the BST store and how is it traversed?**  
   Each node stores a junction name and ID. The tree is ordered by name; recursive in-order traversal returns names in sorted order.

7. **How does Kruskal avoid cycles?**  
   It considers roads from cheapest to most expensive and accepts a road only if UnionFind says its endpoints are in different components.

8. **What is the difference between Merge Sort and Quick Sort here?**  
   Merge Sort provides `O(n log n)` worst-case time with extra array space. Quick Sort sorts IDs in place on average in `O(n log n)`, but can take `O(n²)` in the worst case.

9. **Why does the browser poll the server?**  
   The C++ server owns cars, lights, and queues. The browser periodically reads that state and interpolates car positions between updates.

10. **How does save/load avoid a partially loaded graph?**  
    FileManager validates the entire file into a temporary Graph and replaces the current graph only after every junction and road is valid.

11. **What is stored in the route history Stack?**  
    It stores the previous start, destination, and route mode. Back pops a selection and recalculates its route using the current road-block state.

12. **What happens when the graph changes while cars are moving?**  
    Cars and signals reset because their old routes may no longer match the edited map. The visible route selection is recalculated when its endpoints remain valid.

