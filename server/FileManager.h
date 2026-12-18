#ifndef CITY_SIM_FILE_MANAGER_H
#define CITY_SIM_FILE_MANAGER_H

#include <string>

#include "Graph.h"

class FileManager {
public:
    // VIVA NOTE: saveMap writes active junctions and roads as plain text in O(V + E) time.
    bool saveMap(const Graph& graph, const std::string& path, std::string& error) const;

    // VIVA NOTE: loadMap validates into a temporary Graph so a bad file cannot partly replace the map.
    bool loadMap(Graph& graph, const std::string& path, std::string& error) const;

    // VIVA NOTE: loadDemo builds a connected sample graph so the algorithms are easy to demonstrate.
    void loadDemo(Graph& graph) const;
};

#endif
