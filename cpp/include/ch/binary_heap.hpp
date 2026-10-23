// Indexed binary min-heap used as the priority queue for Dijkstra and A*.
// Stores node positions for O(1) lookup, allowing efficient decrease_key.
// push, pop_min and decrease_key take O(log k); min/lookup operations are O(1).

#ifndef CH_BINARY_HEAP_HPP
#define CH_BINARY_HEAP_HPP

#include <vector>

#include "ch/graph.hpp"

namespace ch {

class BinaryHeap {
public:
    // Creates an empty heap that can hold ids 0..max_items-1.
    explicit BinaryHeap(int max_items);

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
    void update_key(int id, Weight new_key);  // new key may be larger or smaller (Phase 3)
    void clear();                             // remove all items in O(size) (Phase 3)

    // Checks the heap property and that position_ agrees with heap_. For tests.
    bool is_valid() const;

private:
    static int parent_slot(int slot) { return (slot - 1) / 2; }
    static int left_slot(int slot) { return 2 * slot + 1; }
    static int right_slot(int slot) { return 2 * slot + 2; }

    Weight key_at(int slot) const { return key_[heap_[slot]]; }
    void swap_slots(int a, int b);
    void sift_up(int slot);
    void sift_down(int slot);
    void check_id(int id, const char* caller) const;

    std::vector<int> heap_;      // heap_[slot] = id stored in that slot of the tree
    std::vector<int> position_;  // position_[id] = slot of id in heap_, or -1
    std::vector<Weight> key_;    // key_[id] = current key of id (valid while id is in the heap)
};

}  // namespace ch

#endif  // CH_BINARY_HEAP_HPP
