#ifndef CITY_SIM_SEARCH_H
#define CITY_SIM_SEARCH_H

#include <string>
#include <vector>

#include "Graph.h"
#include "ds/BST.h"

// VIVA NOTE: JunctionSearch indexes names in a BST and returns results in a selected hand-written sort order.
class JunctionSearch {
public:
    void rebuild(const Graph& graph);

    // VIVA NOTE: search uses the BST for exact name/ID lookup and traversal for partial-name matches.
    std::vector<JunctionRecord> search(
        const std::string& query,
        const std::string& sortBy
    ) const;

    // VIVA NOTE: listSorted returns all junctions using Merge Sort by name or Quick Sort by ID.
    std::vector<JunctionRecord> listSorted(const std::string& sortBy) const;

private:
    static void sortResults(
        std::vector<JunctionRecord>& results,
        const std::string& sortBy
    );
    static void mergeSortByName(
        std::vector<JunctionRecord>& records,
        std::vector<JunctionRecord>& temporary,
        int first,
        int last
    );
    static void quickSortById(
        std::vector<JunctionRecord>& records,
        int first,
        int last
    );

    BST tree_;
};

#endif
