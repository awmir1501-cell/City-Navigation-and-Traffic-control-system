#include "Search.h"

#include <cctype>
#include <limits>
#include <string>
#include <vector>

namespace {

std::string lowerCase(const std::string& text) {
    std::string result = text;
    for (char& character : result) {
        character = static_cast<char>(
            std::tolower(static_cast<unsigned char>(character))
        );
    }
    return result;
}

bool parseId(const std::string& text, int& id) {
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
    id = static_cast<int>(value);
    return true;
}

} // namespace

void JunctionSearch::rebuild(const Graph& graph) {
    tree_.clear();
    for (const Junction& junction : graph.getJunctions()) {
        if (junction.active) {
            tree_.insert(junction.name, junction.id);
        }
    }
}

std::vector<JunctionRecord> JunctionSearch::search(
    const std::string& query,
    const std::string& sortBy
) const {
    std::vector<JunctionRecord> results;

    if (query.empty()) {
        return listSorted(sortBy);
    }

    int exactId = -1;
    if (tree_.searchByName(query, exactId)) {
        results.push_back(JunctionRecord{exactId, query});
    } else {
        int requestedId = -1;
        std::string exactName;
        if (parseId(query, requestedId)
            && tree_.searchById(requestedId, exactName)) {
            results.push_back(JunctionRecord{requestedId, exactName});
        } else {
            const std::string normalizedQuery = lowerCase(query);
            const std::vector<JunctionRecord> all = tree_.inOrderTraversal();
            for (const JunctionRecord& junction : all) {
                if (lowerCase(junction.name).find(normalizedQuery) != std::string::npos) {
                    results.push_back(junction);
                }
            }
        }
    }

    sortResults(results, sortBy);
    return results;
}

std::vector<JunctionRecord> JunctionSearch::listSorted(
    const std::string& sortBy
) const {
    std::vector<JunctionRecord> results = tree_.inOrderTraversal();
    sortResults(results, sortBy);
    return results;
}

void JunctionSearch::sortResults(
    std::vector<JunctionRecord>& results,
    const std::string& sortBy
) {
    if (sortBy == "id") {
        if (results.size() > 1) {
            quickSortById(results, 0, static_cast<int>(results.size()) - 1);
        }
        return;
    }

    if (results.size() > 1) {
        std::vector<JunctionRecord> temporary(results.size());
        mergeSortByName(results, temporary, 0, static_cast<int>(results.size()) - 1);
    }
}

void JunctionSearch::mergeSortByName(
    std::vector<JunctionRecord>& records,
    std::vector<JunctionRecord>& temporary,
    int first,
    int last
) {
    if (first >= last) {
        return;
    }

    const int middle = first + (last - first) / 2;
    mergeSortByName(records, temporary, first, middle);
    mergeSortByName(records, temporary, middle + 1, last);

    int left = first;
    int right = middle + 1;
    int output = first;
    while (left <= middle && right <= last) {
        const bool leftFirst = records[left].name < records[right].name
            || (records[left].name == records[right].name
                && records[left].id <= records[right].id);
        temporary[output++] = leftFirst ? records[left++] : records[right++];
    }
    while (left <= middle) {
        temporary[output++] = records[left++];
    }
    while (right <= last) {
        temporary[output++] = records[right++];
    }
    for (int index = first; index <= last; ++index) {
        records[index] = temporary[index];
    }
}

// VIVA NOTE: Quick Sort partitions IDs around a pivot with average O(n log n) time.
void JunctionSearch::quickSortById(
    std::vector<JunctionRecord>& records,
    int first,
    int last
) {
    if (first >= last) {
        return;
    }

    const int pivot = records[first + (last - first) / 2].id;
    int left = first;
    int right = last;
    while (left <= right) {
        while (records[left].id < pivot) {
            ++left;
        }
        while (records[right].id > pivot) {
            --right;
        }
        if (left <= right) {
            JunctionRecord temporary = records[left];
            records[left] = records[right];
            records[right] = temporary;
            ++left;
            --right;
        }
    }

    if (first < right) {
        quickSortById(records, first, right);
    }
    if (left < last) {
        quickSortById(records, left, last);
    }
}
