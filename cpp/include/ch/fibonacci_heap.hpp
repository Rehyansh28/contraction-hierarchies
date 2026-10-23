// Fibonacci min-heap with the same interface as BinaryHeap.
// Uses linked heap-ordered trees and indexed nodes for O(1) access.
// push/decrease_key are O(1) amortised, pop_min is O(log n) amortised; space O(N).

#ifndef CH_FIBONACCI_HEAP_HPP
#define CH_FIBONACCI_HEAP_HPP

#include <vector>

#include "ch/graph.hpp"

namespace ch {

class FibonacciHeap {
public:
    // Creates an empty heap that can hold ids 0..max_items-1.
    explicit FibonacciHeap(int max_items);

    bool empty() const;
    int size() const;
    int capacity() const;
    bool contains(int id) const;
    Weight key_of(int id) const;  // throws if id is not in the heap

    void push(int id, Weight key);
    int min_id() const;
    Weight min_key() const;
    int pop_min();  // removes the item with the smallest key and returns its id
    void decrease_key(int id, Weight new_key);
    void clear();  // remove all items in O(size) (used by the CH witness search)

    // ---- Read-only inspection, used by tests and to explain the structure ----
    int num_roots() const;          // length of the root list
    int parent_of(int id) const;    // -1 if id is a root
    int degree_of(int id) const;    // number of children
    bool is_marked(int id) const;   // lost a child since it last became a child?
    // Checks heap order, parent/child/sibling links, degrees, marks of roots,
    // min_ and the item count. For tests.
    bool is_valid() const;

private:
    struct FibNode {
        Weight key = 0;
        int parent = -1;  // -1 = this node is a root
        int child = -1;   // any one child (entry point into the child list), -1 = no children
        int left = -1;    // previous node in the circular sibling list
        int right = -1;   // next node in the circular sibling list
        int degree = 0;   // number of children
        bool marked = false;
        bool in_heap = false;
    };

    // Circular doubly linked list helpers (lists are identified by any member).
    void make_single_node_list(int x);
    void insert_after(int list_member, int x);  // splice x into the list right after list_member
    void remove_from_list(int x);               // unlink x; x becomes a 1-node list
    void collect_list(int start, std::vector<int>& out) const;

    void link(int child_root, int parent_root);  // make one root a child of another
    void consolidate();                          // merge roots until all degrees differ
    void cut(int x, int parent);                 // move x from parent's child list to root list
    void cascading_cut(int y);
    int max_degree_bound() const;
    void check_id(int id, const char* caller) const;
    bool check_subtree(int x, int expected_parent, int& nodes_seen) const;

    std::vector<FibNode> nodes_;   // nodes_[id] = record of id
    int min_ = -1;                 // root with the smallest key, -1 if empty
    int size_ = 0;
    std::vector<int> roots_buffer_;  // reused scratch space for pop_min / consolidate
    std::vector<int> degree_table_;  // reused scratch space for consolidate
};

}  // namespace ch

#endif  // CH_FIBONACCI_HEAP_HPP
