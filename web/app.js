const canvas = document.querySelector("#city-map");
const context = canvas.getContext("2d");
const connectionStatus = document.querySelector("#connection-status");
const nextAction = document.querySelector("#next-action");
const toastElement = document.querySelector("#toast");
const nameInput = document.querySelector("#junction-name");
const routeFrom = document.querySelector("#route-from");
const routeTo = document.querySelector("#route-to");
const searchQuery = document.querySelector("#search-query");
const searchSort = document.querySelector("#search-sort");

let cityMap = {
    junctions: [],
    roads: [],
    distanceMatrix: [],
    counts: { junctions: 0, roads: 0 }
};
let activeTool = "";
let firstRoadJunctionId = null;
let routeResults = { shortest: null, fewest: null };
let lastRouteEndpoints = null;
let mstResult = null;
let mstVisible = false;
let simulation = { running: false, cars: [], signals: [] };
let simulationUpdatedAt = performance.now();
let zoom = 1;
let panX = 0;
let panY = 0;
let panStart = null;
let suppressClick = false;
let toastTimer = 0;
let searchTimer = 0;
let simulationRequestPending = false;

const routeColors = {
    shortest: "#69e0bb",
    fewest: "#c394ff",
    mst: "#f4c96e"
};

// VIVA NOTE: requestJson sends user actions to the C++ server and surfaces its JSON errors.
async function requestJson(url, options = {}) {
    const response = await fetch(url, options);
    const text = await response.text();
    let result;

    try {
        result = text ? JSON.parse(text) : {};
    } catch {
        throw new Error(`Server returned an invalid response (HTTP ${response.status}).`);
    }

    if (!response.ok) {
        throw new Error(result.error || `Server returned HTTP ${response.status}.`);
    }
    return result;
}

function postJson(url, body = {}) {
    return requestJson(url, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body)
    });
}

// VIVA NOTE: showToast displays API success and validation errors without blocking the map.
function showToast(message, isError = false) {
    toastElement.textContent = message;
    toastElement.className = isError ? "toast visible error" : "toast visible";
    window.clearTimeout(toastTimer);
    toastTimer = window.setTimeout(() => {
        toastElement.className = "toast";
    }, 3200);
}

function setStatus(message, isError = false) {
    connectionStatus.textContent = message;
    connectionStatus.className = isError
        ? "connection-status error"
        : "connection-status success";
    nextAction.textContent = message;
}

function setAlgorithm(name, complexity) {
    document.querySelector("#algorithm-name").textContent = name;
    document.querySelector("#algorithm-complexity").textContent = complexity;
}

// VIVA NOTE: refreshMap fetches the authoritative graph and refreshes the map controls.
async function refreshMap() {
    try {
        cityMap = await requestJson("/api/map");
        document.querySelector("#junction-count").textContent = cityMap.counts.junctions;
        document.querySelector("#road-count").textContent = cityMap.counts.roads;
        document.querySelector("#matrix-data").textContent =
            JSON.stringify(cityMap.distanceMatrix, null, 2);
        mstVisible = false;
        mstResult = null;
        document.querySelector("#toggle-mst").textContent = "Show cheapest network";
        document.querySelector("#mst-summary").textContent = "Kruskal + UnionFind";
        updateJunctionSelects();
        await pollSimulation();
        drawMap();
        connectionStatus.textContent = "Server connected";
        connectionStatus.className = "connection-status success";
        return true;
    } catch (error) {
        connectionStatus.textContent = "Server unavailable";
        connectionStatus.className = "connection-status error";
        nextAction.textContent = error.message;
        showToast(error.message, true);
        return false;
    }
}

function updateJunctionSelects() {
    const oldFrom = routeFrom.value;
    const oldTo = routeTo.value;
    const junctions = cityMap.junctions;

    function fill(select, preferred, fallback) {
        select.replaceChildren();
        for (const junction of junctions) {
            const option = document.createElement("option");
            option.value = junction.id;
            option.textContent = `${junction.name} (#${junction.id})`;
            select.appendChild(option);
        }

        if (junctions.length === 0) {
            const option = document.createElement("option");
            option.value = "";
            option.textContent = "No junctions yet";
            select.appendChild(option);
            select.disabled = true;
            return;
        }

        select.disabled = false;
        const preferredExists = junctions.some(
            (junction) => String(junction.id) === preferred
        );
        select.value = preferredExists
            ? preferred
            : String(junctions[Math.min(fallback, junctions.length - 1)].id);
    }

    fill(routeFrom, oldFrom, 0);
    fill(routeTo, oldTo, Math.max(0, junctions.length - 1));
}

function setTool(tool) {
    activeTool = tool;
    firstRoadJunctionId = null;
    for (const buttonId of ["add-junction", "add-road", "delete-junction", "delete-road", "block-road"]) {
        const button = document.getElementById(buttonId);
        button.classList.toggle("active", button.dataset.tool === tool);
    }

    const instructions = {
        junction: "Click an empty spot on the map to place the named junction.",
        road: "Click two junctions to connect them with a road.",
        deleteJunction: "Click a junction to remove it and its connected roads.",
        deleteRoad: "Click a road to remove it.",
        blockRoad: "Click a road to block or unblock it."
    };
    const hint = instructions[tool] || "Drag to pan · Scroll to zoom";
    document.querySelector("#tool-hint").textContent = hint;
    setStatus(tool ? hint : "Ready. Add junctions, connect roads, or load the demo city.");
    drawMap();
}

function activeJunction(id) {
    return cityMap.junctions.find((junction) => junction.id === id);
}

function drawGrid() {
    context.save();
    context.strokeStyle = document.documentElement.dataset.theme === "light"
        ? "rgb(80 110 137 / 10%)"
        : "rgb(120 151 182 / 9%)";
    context.lineWidth = 1 / zoom;

    for (let x = 20; x < canvas.width; x += 40) {
        context.beginPath();
        context.moveTo(x, 0);
        context.lineTo(x, canvas.height);
        context.stroke();
    }
    for (let y = 20; y < canvas.height; y += 40) {
        context.beginPath();
        context.moveTo(0, y);
        context.lineTo(canvas.width, y);
        context.stroke();
    }
    context.restore();
}

function drawRoad(road, from, to) {
    context.save();
    context.lineCap = "round";
    context.beginPath();
    context.moveTo(from.x, from.y);
    context.lineTo(to.x, to.y);
    context.strokeStyle = road.blocked ? "#9a454d" : "#26384d";
    context.lineWidth = 15;
    context.stroke();

    context.beginPath();
    context.moveTo(from.x, from.y);
    context.lineTo(to.x, to.y);
    context.strokeStyle = road.blocked ? "#ff7076" : "#8798ac";
    context.lineWidth = 1.8;
    context.setLineDash(road.blocked ? [5, 6] : [10, 10]);
    context.stroke();
    context.setLineDash([]);

    const middleX = (from.x + to.x) / 2;
    const middleY = (from.y + to.y) / 2;
    context.font = "12px Segoe UI, Arial, sans-serif";
    context.textAlign = "center";
    context.fillStyle = road.blocked ? "#ff9b9f" : "#b9c9d9";
    context.fillText(
        road.blocked ? "⊘" : road.length.toFixed(0),
        middleX,
        middleY - 9
    );
    context.restore();
}

function drawRoute(route, color, width, dash) {
    if (!route || !route.found || route.path.length < 2) {
        return;
    }

    context.save();
    context.beginPath();
    const first = activeJunction(route.path[0]);
    if (!first) {
        context.restore();
        return;
    }
    context.moveTo(first.x, first.y);
    for (let index = 1; index < route.path.length; index += 1) {
        const junction = activeJunction(route.path[index]);
        if (!junction) {
            context.restore();
            return;
        }
        context.lineTo(junction.x, junction.y);
    }
    context.strokeStyle = color;
    context.lineWidth = width;
    context.lineCap = "round";
    context.lineJoin = "round";
    context.setLineDash(dash);
    context.lineDashOffset = -((performance.now() / 35) % 20);
    context.shadowColor = color;
    context.shadowBlur = 9;
    context.stroke();
    context.restore();
}

function drawMST() {
    if (!mstVisible || !mstResult) {
        return;
    }
    context.save();
    context.strokeStyle = routeColors.mst;
    context.lineWidth = 5;
    context.setLineDash([3, 5]);
    context.shadowColor = routeColors.mst;
    context.shadowBlur = 10;

    for (const edge of mstResult.edges) {
        const from = activeJunction(edge.from);
        const to = activeJunction(edge.to);
        if (!from || !to) {
            continue;
        }
        context.beginPath();
        context.moveTo(from.x, from.y);
        context.lineTo(to.x, to.y);
        context.stroke();
    }
    context.restore();
}

function drawJunction(junction) {
    const isStart = Number(routeFrom.value) === junction.id;
    const isEnd = Number(routeTo.value) === junction.id;

    context.save();
    if (isStart || isEnd) {
        context.beginPath();
        context.arc(junction.x, junction.y, 15, 0, Math.PI * 2);
        context.strokeStyle = isStart ? routeColors.shortest : routeColors.fewest;
        context.lineWidth = 2;
        context.stroke();
    }

    context.beginPath();
    context.arc(junction.x, junction.y, 8, 0, Math.PI * 2);
    context.fillStyle = "#72d6bb";
    context.shadowColor = "#55d9bd";
    context.shadowBlur = 16;
    context.fill();
    context.shadowBlur = 0;
    context.lineWidth = 2;
    context.strokeStyle = "#eafff8";
    context.stroke();

    context.font = "600 13px Segoe UI, Arial, sans-serif";
    context.textAlign = "left";
    const labelWidth = context.measureText(junction.name).width;
    const labelX = junction.x + 14;
    const labelY = junction.y - 17;
    context.fillStyle = "rgb(8 15 24 / 88%)";
    context.fillRect(labelX - 5, labelY - 14, labelWidth + 10, 21);
    context.fillStyle = "#edf5ff";
    context.fillText(junction.name, labelX, labelY + 1);
    context.restore();
}

function drawSignals() {
    const signalsById = new Map(
        simulation.signals.map((signal) => [signal.junctionId, signal])
    );

    for (const junction of cityMap.junctions) {
        const signal = signalsById.get(junction.id);
        if (!signal) {
            continue;
        }
        const x = junction.x - 18;
        const y = junction.y + 13;
        context.save();
        context.fillStyle = "#101721";
        context.beginPath();
        context.roundRect(x - 5, y - 5, 36, 20, 5);
        context.fill();
        context.beginPath();
        context.arc(x + 4, y + 5, 4, 0, Math.PI * 2);
        context.fillStyle = signal.state === "green" ? "#4cda95" : "#ff646b";
        context.shadowColor = context.fillStyle;
        context.shadowBlur = 8;
        context.fill();
        context.shadowBlur = 0;
        context.font = "10px Segoe UI, Arial, sans-serif";
        context.textAlign = "left";
        context.fillStyle = "#dce7f3";
        context.fillText(String(signal.queueLength), x + 13, y + 9);
        context.restore();
    }
}

function drawCars() {
    const now = performance.now();
    const elapsed = Math.min((now - simulationUpdatedAt) / 1000, 0.15);

    for (const car of simulation.cars) {
        const from = activeJunction(car.from);
        const to = activeJunction(car.to);
        if (!from || !to) {
            continue;
        }

        const length = Math.hypot(to.x - from.x, to.y - from.y);
        const extraProgress = simulation.running && !car.waiting && length > 0
            ? (100 * elapsed) / length
            : 0;
        const progress = Math.min(1, car.progress + extraProgress);
        const x = from.x + (to.x - from.x) * progress;
        const y = from.y + (to.y - from.y) * progress;
        const angle = Math.atan2(to.y - from.y, to.x - from.x);

        context.save();
        context.translate(x, y);
        context.rotate(angle);
        context.fillStyle = car.type === "emergency" ? "#f5f7ff" : "#7eb2ff";
        context.shadowColor = car.type === "emergency" ? "#f55a63" : "#73a9f5";
        context.shadowBlur = 10;
        context.beginPath();
        context.roundRect(-10, -5, 20, 10, 3);
        context.fill();
        context.shadowBlur = 0;
        context.fillStyle = "#142033";
        context.fillRect(-3, -4, 7, 8);

        if (car.type === "emergency") {
            context.fillStyle = Math.floor(now / 170) % 2 === 0 ? "#ff555f" : "#62a8ff";
            context.fillRect(-2, -7, 5, 2.5);
        }
        context.restore();
    }
}

// VIVA NOTE: drawMap paints roads and algorithm overlays from the C++ map snapshot.
function drawMap() {
    context.setTransform(1, 0, 0, 1, 0, 0);
    context.clearRect(0, 0, canvas.width, canvas.height);
    context.fillStyle = document.documentElement.dataset.theme === "light"
        ? "#e9f0f5"
        : "#0e1926";
    context.fillRect(0, 0, canvas.width, canvas.height);
    context.save();
    context.translate(panX, panY);
    context.scale(zoom, zoom);

    drawGrid();
    const junctionsById = new Map(
        cityMap.junctions.map((junction) => [junction.id, junction])
    );
    for (const road of cityMap.roads) {
        const from = junctionsById.get(road.from);
        const to = junctionsById.get(road.to);
        if (from && to) {
            drawRoad(road, from, to);
        }
    }

    drawMST();
    drawRoute(routeResults.shortest, routeColors.shortest, 5, [14, 8]);
    drawRoute(routeResults.fewest, routeColors.fewest, 3, [8, 6]);
    drawCars();
    drawSignals();
    for (const junction of cityMap.junctions) {
        drawJunction(junction);
    }
    context.restore();
}

function canvasPoint(event) {
    const bounds = canvas.getBoundingClientRect();
    return {
        x: ((event.clientX - bounds.left) * canvas.width / bounds.width - panX) / zoom,
        y: ((event.clientY - bounds.top) * canvas.height / bounds.height - panY) / zoom
    };
}

function junctionAt(point) {
    let nearest = null;
    let nearestDistance = 22;
    for (const junction of cityMap.junctions) {
        const distance = Math.hypot(junction.x - point.x, junction.y - point.y);
        if (distance <= nearestDistance) {
            nearest = junction;
            nearestDistance = distance;
        }
    }
    return nearest;
}

function pointToSegmentDistance(point, start, end) {
    const deltaX = end.x - start.x;
    const deltaY = end.y - start.y;
    const lengthSquared = deltaX * deltaX + deltaY * deltaY;
    if (lengthSquared === 0) {
        return Math.hypot(point.x - start.x, point.y - start.y);
    }

    const projection = Math.max(0, Math.min(
        1,
        ((point.x - start.x) * deltaX + (point.y - start.y) * deltaY) / lengthSquared
    ));
    const nearestX = start.x + projection * deltaX;
    const nearestY = start.y + projection * deltaY;
    return Math.hypot(point.x - nearestX, point.y - nearestY);
}

function roadAt(point) {
    let nearestRoad = null;
    let nearestDistance = 18;
    for (const road of cityMap.roads) {
        const from = activeJunction(road.from);
        const to = activeJunction(road.to);
        if (!from || !to) {
            continue;
        }
        const distance = pointToSegmentDistance(point, from, to);
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearestRoad = road;
        }
    }
    return nearestRoad;
}

// VIVA NOTE: handleCanvasClick sends map edits to C++ instead of altering graph data in JavaScript.
async function handleCanvasClick(event) {
    if (suppressClick) {
        suppressClick = false;
        return;
    }

    const point = canvasPoint(event);
    try {
        if (activeTool === "junction") {
            const name = nameInput.value.trim();
            if (!name) {
                showToast("Enter a junction name first.", true);
                return;
            }
            await postJson("/api/junction", { name, x: point.x, y: point.y });
            nameInput.value = "";
            setTool("");
            await refreshMap();
            await refreshRoutesAfterMapChange();
            showToast(`Placed ${name}.`);
            setAlgorithm("Graph · adjacency list + matrix", "Added a vertex in O(V); IDs remain stable after removals.");
            return;
        }

        if (activeTool === "road") {
            await connectRoadAt(point);
            return;
        }

        const junction = junctionAt(point);
        if (activeTool === "deleteJunction") {
            if (!junction) {
                throw new Error("Click near a junction to remove it.");
            }
            await requestJson(`/api/junction/${junction.id}`, { method: "DELETE" });
            setTool("");
            await refreshMap();
            await refreshRoutesAfterMapChange();
            showToast(`Removed ${junction.name} and its roads.`);
            return;
        }

        const road = roadAt(point);
        if (activeTool === "deleteRoad") {
            if (!road) {
                throw new Error("Click near a road to remove it.");
            }
            await requestJson("/api/road", {
                method: "DELETE",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ from: road.from, to: road.to })
            });
            setTool("");
            await refreshMap();
            await refreshRoutesAfterMapChange();
            showToast("Road removed.");
            return;
        }

        if (activeTool === "blockRoad") {
            if (!road) {
                throw new Error("Click near a road to block or unblock it.");
            }
            const result = await postJson("/api/road/block", {
                from: road.from,
                to: road.to
            });
            setTool("");
            await refreshMap();
            await refreshRoutesAfterMapChange();
            showToast(result.blocked ? "Road blocked; routes recalculated." : "Road unblocked.");
            setAlgorithm("Dijkstra / BFS · blocked edges skipped", "Routes are recalculated after a road changes state.");
        }
    } catch (error) {
        showToast(error.message, true);
        setStatus(error.message, true);
    }
}

async function connectRoadAt(point) {
    const junction = junctionAt(point);
    if (!junction) {
        throw new Error("Click near a junction.");
    }
    if (firstRoadJunctionId === null) {
        firstRoadJunctionId = junction.id;
        setStatus(`Selected ${junction.name}; choose the other endpoint.`);
        drawMap();
        return;
    }
    if (junction.id === firstRoadJunctionId) {
        throw new Error("A road must connect two different junctions.");
    }

    const result = await postJson("/api/road", {
        from: firstRoadJunctionId,
        to: junction.id
    });
    setTool("");
    await refreshMap();
    await refreshRoutesAfterMapChange();
    showToast(`Road added · ${result.length.toFixed(1)} map units.`);
    setAlgorithm("Graph · weighted adjacency list", "An undirected road is stored in the list and matrix in O(1) amortized.");
}

function selectedEndpoints() {
    const from = Number(routeFrom.value);
    const to = Number(routeTo.value);
    if (!Number.isInteger(from) || !Number.isInteger(to)) {
        throw new Error("Add at least two junctions before using routes or traffic.");
    }
    return { from, to };
}

// VIVA NOTE: findRoutes calls Dijkstra and BFS so students can compare distance with number of stops.
async function findRoutes(showMessage = true) {
    const endpoints = selectedEndpoints();
    const shortest = await postJson("/api/route", {
        ...endpoints,
        mode: "shortest"
    });
    const fewest = await postJson("/api/route", {
        ...endpoints,
        mode: "fewest"
    });
    routeResults = { shortest, fewest };
    lastRouteEndpoints = endpoints;
    renderRouteDetails();
    drawMap();
    setAlgorithm(
        "Dijkstra + MinHeap · BFS + Queue",
        "Shortest: O((V + E) log V). Fewest stops: O(V + E). Blocked roads are skipped."
    );
    if (showMessage) {
        showToast("Shortest-distance and fewest-stops routes found.");
    }
}

async function refreshRoutesAfterMapChange() {
    if (!lastRouteEndpoints) {
        return;
    }
    if (!activeJunction(lastRouteEndpoints.from) || !activeJunction(lastRouteEndpoints.to)) {
        routeResults = { shortest: null, fewest: null };
        lastRouteEndpoints = null;
        renderRouteDetails();
        drawMap();
        return;
    }
    routeFrom.value = String(lastRouteEndpoints.from);
    routeTo.value = String(lastRouteEndpoints.to);
    try {
        await findRoutes(false);
    } catch (error) {
        routeResults = { shortest: null, fewest: null };
        renderRouteDetails();
        drawMap();
        showToast(`Could not recalculate route: ${error.message}`, true);
    }
}

function formatRoute(route) {
    if (!route) {
        return "Choose two junctions and find routes.";
    }
    const names = route.path.map((id) => activeJunction(id)?.name || `#${id}`);
    return `${route.distance.toFixed(1)} units · ${route.steps} roads · ${names.join(" → ")}`;
}

function renderRouteDetails() {
    document.querySelector("#shortest-details").textContent =
        formatRoute(routeResults.shortest);
    document.querySelector("#fewest-details").textContent =
        routeResults.fewest
            ? `${routeResults.fewest.steps} roads · ${routeResults.fewest.distance.toFixed(1)} units · ${
                routeResults.fewest.path.map((id) => activeJunction(id)?.name || `#${id}`).join(" → ")
            }`
            : "BFS minimizes the number of roads.";
    document.querySelector("#history-summary").textContent = lastRouteEndpoints
        ? `Route history stack · ${activeJunction(lastRouteEndpoints.from)?.name || "?"} → ${
            activeJunction(lastRouteEndpoints.to)?.name || "?"
        }`
        : "No previous route";
}

async function checkConnectivity() {
    const endpoints = selectedEndpoints();
    const result = await postJson("/api/connected", endpoints);
    const answer = result.connected ? "reachable" : "not reachable";
    showToast(`${activeJunction(endpoints.to)?.name} is ${answer} from ${activeJunction(endpoints.from)?.name}.`);
    setAlgorithm("Iterative DFS + Stack · Recursive DFS", "Both connectivity checks run in O(V + E).");
}

async function goBack() {
    const route = await postJson("/api/back");
    if (route.mode === "shortest") {
        routeResults.shortest = route;
    } else {
        routeResults.fewest = route;
    }
    lastRouteEndpoints = { from: route.from, to: route.to };
    routeFrom.value = String(route.from);
    routeTo.value = String(route.to);
    renderRouteDetails();
    drawMap();
    showToast("Restored the previous route from the Stack.");
    setAlgorithm("Route history · custom Stack", "Push and pop operations are O(1) amortized.");
}

function renderSearchResults(results) {
    const container = document.querySelector("#search-results");
    container.replaceChildren();
    if (results.length === 0) {
        const empty = document.createElement("p");
        empty.className = "muted-copy";
        empty.textContent = "No matching junctions.";
        container.appendChild(empty);
        return;
    }

    for (const junction of results) {
        const button = document.createElement("button");
        button.type = "button";
        button.className = "search-result";
        button.innerHTML = `<span></span><small></small>`;
        button.querySelector("span").textContent = junction.name;
        button.querySelector("small").textContent = `ID ${junction.id}`;
        button.addEventListener("click", () => focusJunction(junction.id));
        container.appendChild(button);
    }
}

async function searchJunctions() {
    const query = encodeURIComponent(searchQuery.value.trim());
    const sort = searchSort.value;
    const result = await requestJson(`/api/search?q=${query}&sort=${sort}`);
    renderSearchResults(result.results);
    setAlgorithm(
        sort === "name" ? "BST + Merge Sort" : "BST + Quick Sort",
        sort === "name"
            ? "Name lookup uses the BST; merge sorting is O(n log n)."
            : "ID search uses the BST; Quick Sort is average O(n log n)."
    );
}

function focusJunction(id) {
    const junction = activeJunction(id);
    if (!junction) {
        return;
    }
    panX = canvas.width / 2 - junction.x * zoom;
    panY = canvas.height / 2 - junction.y * zoom;
    drawMap();
    showToast(`Focused map on ${junction.name}.`);
}

async function toggleMST() {
    if (!mstVisible) {
        mstResult = await requestJson("/api/mst");
        mstVisible = true;
        document.querySelector("#toggle-mst").textContent = "Hide cheapest network";
        document.querySelector("#mst-summary").textContent =
            `${mstResult.edges.length} roads · ${mstResult.totalCost.toFixed(1)} total cost · ${
                mstResult.connected ? "connected" : `${mstResult.components} components`
            }`;
        setAlgorithm("Kruskal + MinHeap + UnionFind", "O(E log E); UnionFind rejects edges that create cycles.");
    } else {
        mstVisible = false;
        document.querySelector("#toggle-mst").textContent = "Show cheapest network";
        document.querySelector("#mst-summary").textContent = "Kruskal + UnionFind";
    }
    drawMap();
}

async function simulationControl(action) {
    if (action === "spawn" || action === "spawnEmergency") {
        const endpoints = selectedEndpoints();
        await postJson("/api/sim/control", { action, ...endpoints });
        showToast(action === "spawnEmergency"
            ? "Emergency vehicle spawned with signal priority."
            : "Car spawned on its shortest route.");
        setAlgorithm(
            "Dijkstra + MinHeap · Signal queues",
            "Regular cars wait FIFO; the emergency MinHeap is served before the regular Queue."
        );
    } else {
        await postJson("/api/sim/control", { action });
        showToast(action === "start" ? "Traffic simulation started." : "Traffic simulation paused.");
    }
    await pollSimulation();
}

async function pollSimulation() {
    if (simulationRequestPending) {
        return;
    }
    simulationRequestPending = true;
    try {
        simulation = await requestJson("/api/sim/state");
        simulationUpdatedAt = performance.now();
        document.querySelector("#sim-summary").textContent =
            `${simulation.running ? "Simulation running" : "Simulation stopped"} · ${
                simulation.cars.length
            } active cars`;
        renderSignals();
    } catch (error) {
        connectionStatus.textContent = "Server unavailable";
        connectionStatus.className = "connection-status error";
        nextAction.textContent = error.message;
    } finally {
        simulationRequestPending = false;
    }
}

function renderSignals() {
    const container = document.querySelector("#signal-list");
    const count = document.querySelector("#signal-count");
    const signals = simulation.signals || [];
    count.textContent = signals.length;
    container.replaceChildren();

    if (signals.length === 0) {
        const empty = document.createElement("p");
        empty.className = "muted-copy";
        empty.textContent = "Load a map to view signals.";
        container.appendChild(empty);
        return;
    }

    for (const signal of signals) {
        const junction = activeJunction(signal.junctionId);
        const row = document.createElement("div");
        row.className = "signal-row";
        const name = document.createElement("span");
        name.textContent = junction ? junction.name : `Junction ${signal.junctionId}`;
        const state = document.createElement("small");
        state.textContent = `${signal.state} · queue ${signal.queueLength}`;
        const light = document.createElement("i");
        light.className = `signal-light ${signal.state}`;
        row.append(name, state, light);
        container.appendChild(row);
    }
}

function applyTheme(theme) {
    document.documentElement.dataset.theme = theme;
    const lightMode = theme === "light";
    document.querySelector("#theme-toggle .button-label").textContent =
        lightMode ? "Dark mode" : "Light mode";
    document.querySelector("#theme-toggle span[aria-hidden='true']").textContent =
        lightMode ? "☾" : "☼";
    drawMap();
}

function canvasCoordinates(event) {
    const bounds = canvas.getBoundingClientRect();
    return {
        x: (event.clientX - bounds.left) * canvas.width / bounds.width,
        y: (event.clientY - bounds.top) * canvas.height / bounds.height
    };
}

function startPan(event) {
    if (activeTool) {
        return;
    }
    panStart = {
        x: event.clientX,
        y: event.clientY,
        panX,
        panY,
        moved: false
    };
    canvas.setPointerCapture(event.pointerId);
    canvas.classList.add("panning");
}

function movePan(event) {
    if (!panStart) {
        return;
    }
    const bounds = canvas.getBoundingClientRect();
    const scaleX = canvas.width / bounds.width;
    const scaleY = canvas.height / bounds.height;
    const dx = (event.clientX - panStart.x) * scaleX;
    const dy = (event.clientY - panStart.y) * scaleY;
    if (Math.abs(dx) + Math.abs(dy) > 3) {
        panStart.moved = true;
    }
    panX = panStart.panX + dx;
    panY = panStart.panY + dy;
    drawMap();
}

function endPan() {
    if (panStart && panStart.moved) {
        suppressClick = true;
    }
    panStart = null;
    canvas.classList.remove("panning");
}

function zoomAt(factor, clientX, clientY) {
    const point = clientX === undefined
        ? { x: canvas.width / 2, y: canvas.height / 2 }
        : canvasCoordinates({ clientX, clientY });
    const worldX = (point.x - panX) / zoom;
    const worldY = (point.y - panY) / zoom;
    zoom = Math.max(0.55, Math.min(2.2, zoom * factor));
    panX = point.x - worldX * zoom;
    panY = point.y - worldY * zoom;
    drawMap();
}

function bindTool(buttonId, tool) {
    const button = document.getElementById(buttonId);
    button.dataset.tool = tool;
    button.addEventListener("click", () => {
        if (tool === "junction" && !nameInput.value.trim()) {
            showToast("Enter a junction name before placing it.", true);
            nameInput.focus();
            return;
        }
        setTool(activeTool === tool ? "" : tool);
    });
}

bindTool("add-junction", "junction");
bindTool("add-road", "road");
bindTool("delete-junction", "deleteJunction");
bindTool("delete-road", "deleteRoad");
bindTool("block-road", "blockRoad");
document.querySelector("#cancel-tool").addEventListener("click", () => setTool(""));
canvas.addEventListener("click", handleCanvasClick);
canvas.addEventListener("pointerdown", startPan);
canvas.addEventListener("pointermove", movePan);
canvas.addEventListener("pointerup", endPan);
canvas.addEventListener("pointercancel", endPan);
canvas.addEventListener("wheel", (event) => {
    event.preventDefault();
    zoomAt(event.deltaY < 0 ? 1.12 : 1 / 1.12, event.clientX, event.clientY);
}, { passive: false });

document.querySelector("#zoom-in").addEventListener("click", () => zoomAt(1.15));
document.querySelector("#zoom-out").addEventListener("click", () => zoomAt(1 / 1.15));
document.querySelector("#zoom-reset").addEventListener("click", () => {
    zoom = 1;
    panX = 0;
    panY = 0;
    drawMap();
});

document.querySelector("#find-routes").addEventListener("click", async () => {
    try {
        await findRoutes();
    } catch (error) {
        showToast(error.message, true);
    }
});
document.querySelector("#check-connected").addEventListener("click", async () => {
    try {
        await checkConnectivity();
    } catch (error) {
        showToast(error.message, true);
    }
});
document.querySelector("#route-back").addEventListener("click", async () => {
    try {
        await goBack();
    } catch (error) {
        showToast(error.message, true);
    }
});

document.querySelector("#save-map").addEventListener("click", async () => {
    try {
        await postJson("/api/save");
        showToast("Map saved to data/map.txt.");
        setAlgorithm("FileManager · text file", "Save writes active junctions and roads in O(V + E).");
    } catch (error) {
        showToast(error.message, true);
    }
});
document.querySelector("#load-map").addEventListener("click", async () => {
    try {
        await postJson("/api/load");
        routeResults = { shortest: null, fewest: null };
        lastRouteEndpoints = null;
        await refreshMap();
        await pollSimulation();
        renderRouteDetails();
        showToast("Saved map loaded.");
        setAlgorithm("FileManager · text file", "Load validates into a temporary Graph before replacing the current map.");
    } catch (error) {
        showToast(error.message, true);
    }
});
document.querySelector("#load-demo").addEventListener("click", async () => {
    try {
        await postJson("/api/demo");
        routeResults = { shortest: null, fewest: null };
        lastRouteEndpoints = null;
        await refreshMap();
        await pollSimulation();
        renderRouteDetails();
        showToast("Demo city loaded. Try routes, road blocking, and traffic.");
        setAlgorithm("Graph · demo city", "Nine junctions and fifteen roads demonstrate all graph algorithms.");
    } catch (error) {
        showToast(error.message, true);
    }
});

document.querySelector("#sim-start").addEventListener("click", () => simulationControl("start").catch(
    (error) => showToast(error.message, true)
));
document.querySelector("#sim-stop").addEventListener("click", () => simulationControl("stop").catch(
    (error) => showToast(error.message, true)
));
document.querySelector("#spawn-car").addEventListener("click", () => simulationControl("spawn").catch(
    (error) => showToast(error.message, true)
));
document.querySelector("#spawn-emergency").addEventListener("click", () => simulationControl("spawnEmergency").catch(
    (error) => showToast(error.message, true)
));
document.querySelector("#toggle-mst").addEventListener("click", () => toggleMST().catch(
    (error) => showToast(error.message, true)
));
document.querySelector("#theme-toggle").addEventListener("click", () => {
    const nextTheme = document.documentElement.dataset.theme === "light" ? "dark" : "light";
    localStorage.setItem("city-sim-theme", nextTheme);
    applyTheme(nextTheme);
});

searchQuery.addEventListener("input", () => {
    window.clearTimeout(searchTimer);
    searchTimer = window.setTimeout(() => {
        searchJunctions().catch((error) => showToast(error.message, true));
    }, 220);
});
searchSort.addEventListener("change", () => {
    searchJunctions().catch((error) => showToast(error.message, true));
});

function animate() {
    drawMap();
    window.requestAnimationFrame(animate);
}

const savedTheme = localStorage.getItem("city-sim-theme") || "dark";
applyTheme(savedTheme);
refreshMap();
pollSimulation();
window.setInterval(pollSimulation, 50);
window.requestAnimationFrame(animate);
