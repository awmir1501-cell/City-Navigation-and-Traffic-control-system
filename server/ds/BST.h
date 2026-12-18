#ifndef CITY_SIM_BST_H
#define CITY_SIM_BST_H

#include <string>
#include <vector>

struct JunctionRecord {
    int id;
    std::string name;
};

// VIVA NOTE: This BST orders junctions by name so name searches follow one tree branch.
class BST {
private:
    struct Node {
        Node(const std::string& newName, int newId)
            : junction{newId, newName}, left(nullptr), right(nullptr) {}

        JunctionRecord junction;
        Node* left;
        Node* right;
    };

public:
    BST() : root_(nullptr) {}

    // VIVA NOTE: The destructor recursively frees all nodes in the search tree.
    ~BST() {
        clear();
    }

    BST(const BST&) = delete;
    BST& operator=(const BST&) = delete;

    // VIVA NOTE: clear frees the whole tree recursively in O(n) time.
    void clear() {
        destroy(root_);
        root_ = nullptr;
    }

    // VIVA NOTE: insert follows name comparisons to place a junction in O(h) time.
    bool insert(const std::string& name, int id) {
        return insertNode(root_, name, id);
    }

    // VIVA NOTE: searchByName follows one branch, taking O(h) time for tree height h.
    bool searchByName(const std::string& name, int& id) const {
        return searchNameNode(root_, name, id);
    }

    // VIVA NOTE: searchById checks nodes recursively; this is O(n) because the tree is keyed by name.
    bool searchById(int searchId, std::string& name) const {
        return searchIdNode(root_, searchId, name);
    }

    // VIVA NOTE: inOrderTraversal visits names in sorted order and takes O(n) time.
    std::vector<JunctionRecord> inOrderTraversal() const {
        std::vector<JunctionRecord> result;
        collectInOrder(root_, result);
        return result;
    }

private:
    // VIVA NOTE: Recursive insertion compares names and creates one node at the empty position.
    bool insertNode(Node*& node, const std::string& name, int id) {
        if (node == nullptr) {
            node = new Node(name, id);
            return true;
        }

        if (name == node->junction.name) {
            return false;
        }

        if (name < node->junction.name) {
            return insertNode(node->left, name, id);
        }
        return insertNode(node->right, name, id);
    }

    // VIVA NOTE: Recursive name search discards half of the remaining tree at each level.
    bool searchNameNode(Node* node, const std::string& name, int& id) const {
        if (node == nullptr) {
            return false;
        }

        if (name == node->junction.name) {
            id = node->junction.id;
            return true;
        }

        if (name < node->junction.name) {
            return searchNameNode(node->left, name, id);
        }
        return searchNameNode(node->right, name, id);
    }

    // VIVA NOTE: Recursive ID search can visit every node because the tree is ordered by name.
    bool searchIdNode(Node* node, int searchId, std::string& name) const {
        if (node == nullptr) {
            return false;
        }

        if (node->junction.id == searchId) {
            name = node->junction.name;
            return true;
        }

        return searchIdNode(node->left, searchId, name)
            || searchIdNode(node->right, searchId, name);
    }

    // VIVA NOTE: In-order recursion visits left, current, then right for sorted names.
    void collectInOrder(
        Node* node,
        std::vector<JunctionRecord>& result
    ) const {
        if (node == nullptr) {
            return;
        }

        collectInOrder(node->left, result);
        result.push_back(node->junction);
        collectInOrder(node->right, result);
    }

    // VIVA NOTE: Post-order recursion deletes every tree node exactly once in O(n) time.
    void destroy(Node* node) {
        if (node == nullptr) {
            return;
        }

        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* root_;
};

#endif
