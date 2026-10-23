// Fibonacci min-heap implementation with indexed nodes and a root list.
// Supports push, pop_min and decrease_key using linking, cutting and cascading cuts.
// Push/decrease_key are O(1) amortised, pop_min is O(log n) amortised; space O(n).

#include "ch/fibonacci_heap.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace ch {

FibonacciHeap::FibonacciHeap(int max_items) {
    if (max_items < 0) {
        throw std::invalid_argument("FibonacciHeap: capacity must be >= 0");
    }
    nodes_.assign(static_cast<size_t>(max_items), FibNode());
}

bool FibonacciHeap::empty() const {
    return size_ == 0;
}

int FibonacciHeap::size() const {
    return size_;
}

int FibonacciHeap::capacity() const {
    return static_cast<int>(nodes_.size());
}

bool FibonacciHeap::contains(int id) const {
    return id >= 0 && id < capacity() && nodes_[id].in_heap;
}

Weight FibonacciHeap::key_of(int id) const {
    check_id(id, "key_of");
    if (!nodes_[id].in_heap) {
        throw std::logic_error("FibonacciHeap::key_of: id " + std::to_string(id) + " is not in the heap");
    }
    return nodes_[id].key;
}

// ---------------------------------------------------------------------------
// Circular doubly linked list helpers
// ---------------------------------------------------------------------------

void FibonacciHeap::make_single_node_list(int x) {
    nodes_[x].left = x;
    nodes_[x].right = x;
}

void FibonacciHeap::insert_after(int list_member, int x) {
    int next = nodes_[list_member].right;
    nodes_[x].left = list_member;
    nodes_[x].right = next;
    nodes_[next].left = x;
    nodes_[list_member].right = x;
}

void FibonacciHeap::remove_from_list(int x) {
    int before = nodes_[x].left;
    int after = nodes_[x].right;
    nodes_[before].right = after;
    nodes_[after].left = before;
    make_single_node_list(x);
}

void FibonacciHeap::collect_list(int start, std::vector<int>& out) const {
    int x = start;
    do {
        out.push_back(x);
        x = nodes_[x].right;
    } while (x != start);
}

// ---------------------------------------------------------------------------
// Main operations
// ---------------------------------------------------------------------------

void FibonacciHeap::push(int id, Weight key) {
    check_id(id, "push");
    if (nodes_[id].in_heap) {
        throw std::logic_error("FibonacciHeap::push: id " + std::to_string(id) + " is already in the heap");
    }

    nodes_[id] = FibNode();  // reset, in case this id was in the heap before
    nodes_[id].key = key;
    nodes_[id].in_heap = true;
    make_single_node_list(id);

    if (min_ == -1) {
        min_ = id;  // first item: the root list is just this node
    } else {
        insert_after(min_, id);  // lazy: just add a new one-node tree
        if (key < nodes_[min_].key) {
            min_ = id;
        }
    }
    size_++;
}

int FibonacciHeap::min_id() const {
    if (empty()) {
        throw std::logic_error("FibonacciHeap::min_id: heap is empty");
    }
    return min_;
}

Weight FibonacciHeap::min_key() const {
    return nodes_[min_id()].key;
}

int FibonacciHeap::pop_min() {
    if (empty()) {
        throw std::logic_error("FibonacciHeap::pop_min: heap is empty");
    }
    int removed = min_;

    // Step 1: gather every root except `removed`, plus every child of `removed`.
    // These are the trees that will exist after the removal.
    roots_buffer_.clear();
    for (int root = nodes_[removed].right; root != removed; root = nodes_[root].right) {
        roots_buffer_.push_back(root);
    }
    int first_child = nodes_[removed].child;
    if (first_child != -1) {
        int child = first_child;
        do {
            nodes_[child].parent = -1;
            nodes_[child].marked = false;  // roots are never marked
            roots_buffer_.push_back(child);
            child = nodes_[child].right;
        } while (child != first_child);
    }

    // Step 2: forget the removed node.
    nodes_[removed] = FibNode();
    size_--;

    // Step 3: rebuild the root list so that all root degrees are different.
    if (size_ == 0) {
        min_ = -1;
    } else {
        consolidate();
    }
    return removed;
}

void FibonacciHeap::decrease_key(int id, Weight new_key) {
    check_id(id, "decrease_key");
    if (!nodes_[id].in_heap) {
        throw std::logic_error("FibonacciHeap::decrease_key: id " + std::to_string(id) +
                               " is not in the heap");
    }
    if (new_key > nodes_[id].key) {
        throw std::invalid_argument("FibonacciHeap::decrease_key: new key " + std::to_string(new_key) +
                                    " is larger than current key " + std::to_string(nodes_[id].key));
    }

    nodes_[id].key = new_key;
    int parent = nodes_[id].parent;
    if (parent != -1 && nodes_[id].key < nodes_[parent].key) {
        cut(id, parent);       // heap order broken: move id to the root list
        cascading_cut(parent);
    }
    if (nodes_[id].key < nodes_[min_].key) {
        min_ = id;
    }
}

void FibonacciHeap::clear() {
    if (min_ == -1) {
        return;  // already empty
    }
    // Visit every node still in the forest with an explicit stack: start with all
    // roots; when a node is visited, first push its children, THEN reset its record
    // (the children are found through the node's `child` link and their sibling
    // links, which are still intact at that moment).
    std::vector<int>& stack = roots_buffer_;  // reuse the scratch vector
    stack.clear();
    collect_list(min_, stack);
    while (!stack.empty()) {
        int x = stack.back();
        stack.pop_back();
        int first_child = nodes_[x].child;
        if (first_child != -1) {
            int child = first_child;
            do {
                stack.push_back(child);
                child = nodes_[child].right;
            } while (child != first_child);
        }
        nodes_[x] = FibNode();  // in_heap = false, links cleared
    }
    min_ = -1;
    size_ = 0;
}

// ---------------------------------------------------------------------------
// Helpers for pop_min and decrease_key
// ---------------------------------------------------------------------------

// Upper bound on any node's degree: log base φ of n, plus a safety margin.
int FibonacciHeap::max_degree_bound() const {
    const double golden_ratio = (1.0 + std::sqrt(5.0)) / 2.0;
    int n = size_ > 1 ? size_ : 1;
    return static_cast<int>(std::log(static_cast<double>(n)) / std::log(golden_ratio)) + 2;
}

void FibonacciHeap::link(int child_root, int parent_root) {
    nodes_[child_root].parent = parent_root;
    nodes_[child_root].marked = false;
    if (nodes_[parent_root].child == -1) {
        make_single_node_list(child_root);
        nodes_[parent_root].child = child_root;
    } else {
        insert_after(nodes_[parent_root].child, child_root);
    }
    nodes_[parent_root].degree++;
}

void FibonacciHeap::consolidate() {
    // degree_table_[d] = the root of degree d found so far (or -1).
    degree_table_.assign(max_degree_bound() + 1, -1);

    for (int root : roots_buffer_) {
        int x = root;
        int d = nodes_[x].degree;
        while (degree_table_[d] != -1) {
            int y = degree_table_[d];  // another tree with the same degree
            if (nodes_[y].key < nodes_[x].key) {
                int temp = x;  // keep x as the one with the smaller key
                x = y;
                y = temp;
            }
            link(y, x);  // y becomes a child of x; x's degree is now d + 1
            degree_table_[d] = -1;
            d++;
        }
        degree_table_[d] = x;
    }

    // Rebuild the root list from the table and find the new minimum.
    min_ = -1;
    for (int x : degree_table_) {
        if (x == -1) {
            continue;
        }
        make_single_node_list(x);
        if (min_ == -1) {
            min_ = x;
        } else {
            insert_after(min_, x);
            if (nodes_[x].key < nodes_[min_].key) {
                min_ = x;
            }
        }
    }
}

void FibonacciHeap::cut(int x, int parent) {
    // If the parent enters its child list through x, move that entry point.
    if (nodes_[parent].child == x) {
        nodes_[parent].child = (nodes_[x].right == x) ? -1 : nodes_[x].right;
    }
    remove_from_list(x);
    nodes_[parent].degree--;

    nodes_[x].parent = -1;
    nodes_[x].marked = false;
    insert_after(min_, x);  // x is now a root
}

// Written as a loop rather than recursion: the chain of marked ancestors can in
// principle be as long as the tree is tall, and a deep recursion could overflow a
// small stack (1 MB by default on Windows). The cuts and marks are exactly the
// same as in the recursive description: walk up until an unmarked node or a root.
void FibonacciHeap::cascading_cut(int y) {
    while (true) {
        int parent = nodes_[y].parent;
        if (parent == -1) {
            return;  // y is a root: roots are never marked or cut
        }
        if (!nodes_[y].marked) {
            nodes_[y].marked = true;  // first child lost: just remember it
            return;
        }
        cut(y, parent);  // second child lost: cut y as well ...
        y = parent;      // ... and continue upwards
    }
}

// ---------------------------------------------------------------------------
// Inspection (tests)
// ---------------------------------------------------------------------------

int FibonacciHeap::num_roots() const {
    if (min_ == -1) {
        return 0;
    }
    std::vector<int> roots;
    collect_list(min_, roots);
    return static_cast<int>(roots.size());
}

int FibonacciHeap::parent_of(int id) const {
    check_id(id, "parent_of");
    return nodes_[id].parent;
}

int FibonacciHeap::degree_of(int id) const {
    check_id(id, "degree_of");
    return nodes_[id].degree;
}

bool FibonacciHeap::is_marked(int id) const {
    check_id(id, "is_marked");
    return nodes_[id].marked;
}

// Checks the sibling list that starts at x (all with parent `expected_parent`)
// and, recursively, all their subtrees.
bool FibonacciHeap::check_subtree(int x, int expected_parent, int& nodes_seen) const {
    int current = x;
    int steps = 0;
    do {
        const FibNode& node = nodes_[current];
        if (!node.in_heap || node.parent != expected_parent) return false;
        if (nodes_[node.right].left != current || nodes_[node.left].right != current) return false;
        if (expected_parent != -1 && node.key < nodes_[expected_parent].key) return false;  // heap order
        if (expected_parent == -1 && node.marked) return false;  // roots are unmarked

        int children = 0;
        if (node.child != -1) {
            int child = node.child;
            do {
                children++;
                child = nodes_[child].right;
            } while (child != node.child && children <= capacity());
            if (!check_subtree(node.child, current, nodes_seen)) return false;
        }
        if (children != node.degree) return false;

        nodes_seen++;
        steps++;
        if (steps > capacity()) return false;  // broken list that never comes back
        current = node.right;
    } while (current != x);
    return true;
}

bool FibonacciHeap::is_valid() const {
    int ids_in_heap = 0;
    for (const FibNode& node : nodes_) {
        if (node.in_heap) ids_in_heap++;
    }
    if (ids_in_heap != size_) return false;
    if (size_ == 0) return min_ == -1;
    if (min_ == -1 || nodes_[min_].parent != -1) return false;

    // min_ must be the smallest root (and hence, by heap order, the smallest item).
    std::vector<int> roots;
    collect_list(min_, roots);
    for (int root : roots) {
        if (nodes_[root].key < nodes_[min_].key) return false;
    }

    int nodes_seen = 0;
    if (!check_subtree(min_, -1, nodes_seen)) return false;
    return nodes_seen == size_;
}

void FibonacciHeap::check_id(int id, const char* caller) const {
    if (id < 0 || id >= capacity()) {
        throw std::out_of_range(std::string("FibonacciHeap::") + caller + ": id " + std::to_string(id) +
                                " is outside 0.." + std::to_string(capacity() - 1));
    }
}

}  // namespace ch
