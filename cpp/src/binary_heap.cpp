// Binary min-heap implementation using an array and a position index.
// Supports push, pop_min and decrease_key using sift_up/sift_down.
// Heap operations take O(log k) time and O(1) extra space.

#include "ch/binary_heap.hpp"

#include <stdexcept>
#include <string>

namespace ch {

BinaryHeap::BinaryHeap(int max_items) {
    if (max_items < 0) {
        throw std::invalid_argument("BinaryHeap: capacity must be >= 0");
    }
    position_.assign(static_cast<size_t>(max_items), -1);
    key_.assign(static_cast<size_t>(max_items), 0);
}

bool BinaryHeap::empty() const {
    return heap_.empty();
}

int BinaryHeap::size() const {
    return static_cast<int>(heap_.size());
}

int BinaryHeap::capacity() const {
    return static_cast<int>(position_.size());
}

bool BinaryHeap::contains(int id) const {
    return id >= 0 && id < capacity() && position_[id] != -1;
}

Weight BinaryHeap::key_of(int id) const {
    check_id(id, "key_of");
    if (position_[id] == -1) {
        throw std::logic_error("BinaryHeap::key_of: id " + std::to_string(id) + " is not in the heap");
    }
    return key_[id];
}

void BinaryHeap::push(int id, Weight key) {
    check_id(id, "push");
    if (position_[id] != -1) {
        throw std::logic_error("BinaryHeap::push: id " + std::to_string(id) + " is already in the heap");
    }
    key_[id] = key;
    heap_.push_back(id);          // new item goes into the first free slot (bottom level)
    position_[id] = size() - 1;
    sift_up(size() - 1);          // then climbs to its correct place
}

int BinaryHeap::min_id() const {
    if (empty()) {
        throw std::logic_error("BinaryHeap::min_id: heap is empty");
    }
    return heap_[0];
}

Weight BinaryHeap::min_key() const {
    return key_[min_id()];
}

int BinaryHeap::pop_min() {
    if (empty()) {
        throw std::logic_error("BinaryHeap::pop_min: heap is empty");
    }
    int min = heap_[0];
    int last_slot = size() - 1;

    swap_slots(0, last_slot);  // move the minimum to the end ...
    heap_.pop_back();          // ... and remove it
    position_[min] = -1;

    if (!empty()) {
        sift_down(0);  // the item now at the root may be too large; push it down
    }
    return min;
}

void BinaryHeap::decrease_key(int id, Weight new_key) {
    check_id(id, "decrease_key");
    if (position_[id] == -1) {
        throw std::logic_error("BinaryHeap::decrease_key: id " + std::to_string(id) + " is not in the heap");
    }
    if (new_key > key_[id]) {
        throw std::invalid_argument("BinaryHeap::decrease_key: new key " + std::to_string(new_key) +
                                    " is larger than current key " + std::to_string(key_[id]));
    }
    key_[id] = new_key;
    sift_up(position_[id]);  // a smaller key can only need to move UP
}

void BinaryHeap::update_key(int id, Weight new_key) {
    check_id(id, "update_key");
    if (position_[id] == -1) {
        throw std::logic_error("BinaryHeap::update_key: id " + std::to_string(id) + " is not in the heap");
    }
    Weight old_key = key_[id];
    key_[id] = new_key;
    if (new_key < old_key) {
        sift_up(position_[id]);    // got smaller: may need to move up
    } else if (new_key > old_key) {
        sift_down(position_[id]);  // got larger: may need to move down
    }
}

void BinaryHeap::clear() {
    for (int id : heap_) {
        position_[id] = -1;  // only the ids actually in the heap need resetting
    }
    heap_.clear();
}

void BinaryHeap::swap_slots(int a, int b) {
    int id_a = heap_[a];
    int id_b = heap_[b];
    heap_[a] = id_b;
    heap_[b] = id_a;
    position_[id_b] = a;
    position_[id_a] = b;
}

void BinaryHeap::sift_up(int slot) {
    while (slot > 0) {
        int parent = parent_slot(slot);
        if (key_at(parent) <= key_at(slot)) {
            break;  // heap property holds: stop
        }
        swap_slots(parent, slot);
        slot = parent;
    }
}

void BinaryHeap::sift_down(int slot) {
    while (true) {
        int left = left_slot(slot);
        int right = right_slot(slot);
        int smallest = slot;

        if (left < size() && key_at(left) < key_at(smallest)) {
            smallest = left;
        }
        if (right < size() && key_at(right) < key_at(smallest)) {
            smallest = right;
        }
        if (smallest == slot) {
            break;  // smaller than (or equal to) both children: stop
        }
        swap_slots(slot, smallest);
        slot = smallest;
    }
}

bool BinaryHeap::is_valid() const {
    for (int slot = 0; slot < size(); slot++) {
        int id = heap_[slot];
        if (id < 0 || id >= capacity() || position_[id] != slot) {
            return false;  // position index disagrees with the array
        }
        if (slot > 0 && key_at(parent_slot(slot)) > key_at(slot)) {
            return false;  // heap property violated
        }
    }
    int ids_marked_present = 0;
    for (int id = 0; id < capacity(); id++) {
        if (position_[id] != -1) {
            ids_marked_present++;
        }
    }
    return ids_marked_present == size();
}

void BinaryHeap::check_id(int id, const char* caller) const {
    if (id < 0 || id >= capacity()) {
        throw std::out_of_range(std::string("BinaryHeap::") + caller + ": id " + std::to_string(id) +
                                " is outside 0.." + std::to_string(capacity() - 1));
    }
}

}  // namespace ch
