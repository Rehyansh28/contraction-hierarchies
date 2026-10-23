// Unit tests for BinaryHeap and FibonacciHeap using the same test suite.
// Covers ordering, decrease_key, invalid operations, random stress tests,
// and Fibonacci-specific operations such as consolidation and cascading cuts.

#include <random>
#include <string>
#include <vector>

#include "ch/binary_heap.hpp"
#include "ch/fibonacci_heap.hpp"
#include "test_helpers.hpp"

namespace {

// Pushes ids 0..7 with keys 50, 20, 80, 10, 30, 70, 60, 40.
template <typename Heap>
void push_sample_items(Heap& heap) {
    const ch::Weight keys[8] = {50, 20, 80, 10, 30, 70, 60, 40};
    for (int id = 0; id < 8; id++) {
        heap.push(id, keys[id]);
    }
}

template <typename Heap>
void test_empty_heap(const std::string& name) {
    test::section(name + ": empty heap");
    Heap heap(5);
    test::check(heap.empty() && heap.size() == 0, "new heap is empty");
    test::check(!heap.contains(0), "contains(0) is false");
    test::check_throws([&]() { heap.pop_min(); }, "pop_min on empty heap throws");
    test::check_throws([&]() { heap.min_key(); }, "min_key on empty heap throws");

    Heap zero_capacity(0);
    test::check(zero_capacity.empty(), "capacity-0 heap is empty");
    test::check_throws([&]() { zero_capacity.push(0, 1); }, "push into capacity-0 heap throws");
}

template <typename Heap>
void test_pop_order(const std::string& name) {
    test::section(name + ": pop_min returns items in increasing key order");
    Heap heap(8);
    push_sample_items(heap);
    test::check_equal(heap.size(), 8, "size after 8 pushes");
    test::check(heap.is_valid(), "structure valid after pushes");

    const int expected_ids[8] = {3, 1, 4, 7, 0, 6, 5, 2};
    const ch::Weight expected_keys[8] = {10, 20, 30, 40, 50, 60, 70, 80};
    bool order_ok = true;
    bool valid_throughout = true;
    for (int k = 0; k < 8; k++) {
        ch::Weight key = heap.min_key();
        int id = heap.pop_min();
        if (id != expected_ids[k] || key != expected_keys[k]) order_ok = false;
        if (!heap.is_valid()) valid_throughout = false;
    }
    test::check(order_ok, "ids popped as 3,1,4,7,0,6,5,2 with keys 10..80");
    test::check(valid_throughout, "structure valid after every pop");
    test::check(heap.empty(), "heap empty after popping everything");
}

template <typename Heap>
void test_decrease_key(const std::string& name) {
    test::section(name + ": decrease_key");
    Heap heap(10);
    push_sample_items(heap);

    heap.decrease_key(2, 5);  // id 2 had the LARGEST key (80)
    test::check_equal(heap.min_id(), 2, "after decrease 80 -> 5, id 2 is the minimum");
    test::check_equal(heap.key_of(2), 5, "key_of(2) is now 5");

    heap.decrease_key(6, 60);  // same key: allowed, no change
    test::check_equal(heap.key_of(6), 60, "decrease to the same key is allowed");
    heap.decrease_key(6, 15);
    test::check(heap.is_valid(), "structure valid after decreases");

    test::check_throws([&]() { heap.decrease_key(0, 999); }, "decrease_key to a larger key throws");
    test::check_throws([&]() { heap.decrease_key(9, 1); }, "decrease_key of an id not in the heap throws");

    const int expected_ids[8] = {2, 3, 6, 1, 4, 7, 0, 5};
    bool order_ok = true;
    for (int k = 0; k < 8; k++) {
        if (heap.pop_min() != expected_ids[k]) order_ok = false;
    }
    test::check(order_ok, "new pop order is 2,3,6,1,4,7,0,5");
}

template <typename Heap>
void test_ids_and_ties(const std::string& name) {
    test::section(name + ": id checks, equal keys, re-pushing");
    Heap heap(6);
    heap.push(4, 7);
    test::check(heap.contains(4), "contains(4) after push");
    test::check_throws([&]() { heap.push(4, 3); }, "pushing an id twice throws");
    test::check_throws([&]() { heap.push(-1, 3); }, "id -1 throws");
    test::check_throws([&]() { heap.push(6, 3); }, "id == capacity throws");

    heap.push(0, 7);
    heap.push(1, 7);
    heap.push(2, 7);
    bool all_seven = true;
    while (!heap.empty()) {
        if (heap.min_key() != 7) all_seven = false;
        heap.pop_min();
    }
    test::check(all_seven, "four equal keys all popped with key 7");
    test::check(!heap.contains(4), "contains(4) is false after it was popped");

    heap.push(4, 1);
    test::check(heap.contains(4) && heap.key_of(4) == 1, "a popped id can be pushed again");
}

// Mixed random operations checked against an obviously-correct brute force.
template <typename Heap>
void test_random_against_brute_force(const std::string& name) {
    test::section(name + ": 4000 random operations vs brute-force reference (3 seeds)");
    int mismatches = 0;
    int invalid_states = 0;
    int operations = 0;

    const unsigned seeds[3] = {1u, 42u, 2026u};
    for (unsigned seed : seeds) {
        const int capacity = 200;
        std::mt19937 generator(seed);
        std::uniform_int_distribution<int> pick_id(0, capacity - 1);
        std::uniform_int_distribution<int> pick_key(0, 1000);
        std::uniform_int_distribution<int> pick_operation(0, 9);

        Heap heap(capacity);
        std::vector<bool> present(capacity, false);
        std::vector<ch::Weight> key(capacity, 0);
        int count = 0;

        for (int step = 0; step < 4000; step++) {
            int operation = pick_operation(generator);
            int id = pick_id(generator);
            operations++;

            if (operation <= 3) {  // 40%: push (if id absent)
                if (!present[id]) {
                    ch::Weight k = pick_key(generator);
                    heap.push(id, k);
                    present[id] = true;
                    key[id] = k;
                    count++;
                }
            } else if (operation <= 6) {  // 30%: decrease_key (if id present)
                if (present[id]) {
                    ch::Weight k = key[id] - pick_key(generator) / 10;
                    heap.decrease_key(id, k);
                    key[id] = k;
                }
            } else {  // 30%: pop_min (if not empty)
                if (count > 0) {
                    ch::Weight reference_min = 0;
                    bool first = true;
                    for (int i = 0; i < capacity; i++) {  // brute-force minimum
                        if (present[i] && (first || key[i] < reference_min)) {
                            reference_min = key[i];
                            first = false;
                        }
                    }
                    ch::Weight heap_min = heap.min_key();
                    int popped = heap.pop_min();
                    // Ties may pop any of the equal ids, so compare KEYS.
                    if (heap_min != reference_min || !present[popped] || key[popped] != reference_min) {
                        mismatches++;
                    }
                    present[popped] = false;
                    count--;
                }
            }
            if (heap.size() != count || !heap.is_valid()) {
                invalid_states++;
            }
        }
    }
    test::check_equal(mismatches, 0, "pops that disagreed with the brute-force minimum (" +
                                         std::to_string(operations) + " operations)");
    test::check_equal(invalid_states, 0, "operations after which is_valid() failed or size was wrong");
}

template <typename Heap>
void test_clear(const std::string& name) {
    test::section(name + " (Phase 4): clear() and reuse");
    Heap heap(16);
    heap.clear();
    test::check(heap.empty() && heap.is_valid(), "clear on an empty heap does nothing");

    for (int id = 0; id < 16; id++) heap.push(id, 100 + 10 * id);
    heap.pop_min();           // Fibonacci heap: consolidation builds trees
    heap.decrease_key(15, 1); // Fibonacci heap: a cut
    heap.decrease_key(14, 2);
    heap.clear();
    test::check(heap.empty() && heap.size() == 0 && heap.is_valid(), "clear empties a heap that has trees/cuts");
    bool none_present = true;
    for (int id = 0; id < 16; id++) {
        if (heap.contains(id)) none_present = false;
    }
    test::check(none_present, "no id is still marked present after clear");

    heap.push(3, 30);
    heap.push(15, 5);  // 15 was inside a tree before the clear
    heap.push(0, 20);
    bool order_ok = heap.pop_min() == 15 && heap.pop_min() == 0 && heap.pop_min() == 3 && heap.empty();
    test::check(order_ok, "heap works normally after clear (re-pushed ids pop in key order)");

    // Random rounds: fill with random operations, check, clear, repeat.
    std::mt19937 generator(99u);
    std::uniform_int_distribution<int> pick_id(0, 63);
    std::uniform_int_distribution<int> pick_key(0, 500);
    Heap big(64);
    int problems = 0;
    for (int round = 0; round < 300; round++) {
        std::vector<bool> present(64, false);
        std::vector<ch::Weight> key(64, 0);
        for (int step = 0; step < 40; step++) {
            int id = pick_id(generator);
            if (!present[id]) {
                key[id] = pick_key(generator);
                big.push(id, key[id]);
                present[id] = true;
            } else if (step % 3 == 0) {
                key[id] -= pick_key(generator) / 5;
                big.decrease_key(id, key[id]);
            } else {
                ch::Weight reference_min = 0;
                bool first = true;
                for (int i = 0; i < 64; i++) {
                    if (present[i] && (first || key[i] < reference_min)) {
                        reference_min = key[i];
                        first = false;
                    }
                }
                ch::Weight popped_key = big.min_key();
                present[big.pop_min()] = false;
                if (popped_key != reference_min) problems++;
            }
        }
        big.clear();
        if (!big.empty() || !big.is_valid()) problems++;
        for (int i = 0; i < 64; i++) {
            if (big.contains(i)) problems++;
        }
    }
    test::check_equal(problems, 0, "300 random fill-then-clear rounds: wrong minimum or bad state after clear");
}

template <typename Heap>
void run_common_tests(const std::string& name) {
    test_empty_heap<Heap>(name);
    test_pop_order<Heap>(name);
    test_decrease_key<Heap>(name);
    test_ids_and_ties<Heap>(name);
    test_random_against_brute_force<Heap>(name);
    test_clear<Heap>(name);
}

// ---------------------------------------------------------------------------
// BinaryHeap-only tests (Phase 3 additions: used by node ordering and witness search)
// ---------------------------------------------------------------------------

void test_binary_update_key_and_clear() {
    test::section("BinaryHeap (Phase 3): update_key and clear");
    ch::BinaryHeap heap(8);
    push_sample_items(heap);  // keys 50, 20, 80, 10, 30, 70, 60, 40

    heap.update_key(3, 100);  // the minimum (10) becomes the LARGEST
    test::check_equal(heap.min_id(), 1, "after increasing id 3 to 100, id 1 (key 20) is the minimum");
    test::check(heap.is_valid(), "structure valid after an increase");
    heap.update_key(2, 1);    // the largest (80) becomes the smallest
    test::check_equal(heap.min_id(), 2, "after decreasing id 2 to 1, it is the minimum");
    heap.update_key(5, 70);   // same key: no change
    test::check(heap.is_valid() && heap.key_of(5) == 70, "update to the same key changes nothing");
    heap.update_key(7, 5);  // 40 -> 5
    test::check_equal(heap.pop_min(), 2, "pop returns id 2 (key 1)");
    test::check_equal(heap.pop_min(), 7, "pop returns id 7 (key 5)");
    test::check_throws([&]() { heap.update_key(2, 3); }, "update_key of an id no longer in the heap throws");

    const int expected_ids[5] = {1, 4, 0, 6, 5};  // remaining: 20, 30, 50, 60, 70 (+ id 3 = 100)
    bool order_ok = true;
    for (int k = 0; k < 5; k++) {
        if (heap.pop_min() != expected_ids[k]) order_ok = false;
    }
    test::check(order_ok && heap.pop_min() == 3, "pop order after the updates is correct, id 3 last");

    push_sample_items(heap);
    heap.clear();
    test::check(heap.empty() && heap.is_valid(), "clear empties the heap and keeps it valid");
    test::check(!heap.contains(0) && !heap.contains(7), "no id is still marked as present after clear");
    heap.push(7, 5);
    test::check(heap.min_id() == 7 && heap.size() == 1, "heap is reusable after clear");

    // Random increases and decreases, checked with is_valid() and a brute-force minimum.
    std::mt19937 generator(77u);
    std::uniform_int_distribution<int> pick_key(0, 1000);
    ch::BinaryHeap big(100);
    std::vector<ch::Weight> key(100);
    for (int id = 0; id < 100; id++) {
        key[id] = pick_key(generator);
        big.push(id, key[id]);
    }
    int problems = 0;
    for (int step = 0; step < 2000; step++) {
        int id = step % 100;
        key[id] = pick_key(generator);
        big.update_key(id, key[id]);
        ch::Weight reference_min = key[0];
        for (int i = 1; i < 100; i++) {
            if (key[i] < reference_min) reference_min = key[i];
        }
        if (!big.is_valid() || big.min_key() != reference_min) problems++;
    }
    test::check_equal(problems, 0, "2000 random update_keys: invalid heap or wrong minimum");
}

// ---------------------------------------------------------------------------
// Fibonacci-heap-only structure tests
// ---------------------------------------------------------------------------

// Pushes ids 0..15 with keys 100, 110, ..., 250 and pops the minimum (id 0).
void build_consolidated_heap(ch::FibonacciHeap& heap) {
    for (int id = 0; id < 16; id++) {
        heap.push(id, 100 + 10 * id);
    }
    heap.pop_min();
}

void test_fibonacci_lazy_push_and_consolidate() {
    test::section("FibonacciHeap: lazy push, then consolidation");
    ch::FibonacciHeap heap(16);
    for (int id = 0; id < 16; id++) {
        heap.push(id, 100 + 10 * id);
    }
    test::check_equal(heap.num_roots(), 16, "16 pushes give 16 one-node trees (push does no work)");

    heap.pop_min();
    // 15 nodes remain. Consolidation leaves all roots with DIFFERENT degrees.
    // With no cuts yet, a root of degree d has exactly 2^d nodes, and
    // 15 = 8 + 4 + 2 + 1, so there must be 4 roots of degrees 3, 2, 1, 0.
    test::check_equal(heap.num_roots(), 4, "after pop_min: 4 roots (15 = 8 + 4 + 2 + 1)");

    int roots_with_degree[4] = {0, 0, 0, 0};
    int other_roots = 0;
    for (int id = 0; id < 16; id++) {
        if (heap.contains(id) && heap.parent_of(id) == -1) {
            int d = heap.degree_of(id);
            if (d >= 0 && d <= 3) {
                roots_with_degree[d]++;
            } else {
                other_roots++;
            }
        }
    }
    test::check(roots_with_degree[0] == 1 && roots_with_degree[1] == 1 && roots_with_degree[2] == 1 &&
                    roots_with_degree[3] == 1 && other_roots == 0,
                "root degrees are exactly {0, 1, 2, 3}");
    test::check(heap.is_valid(), "structure valid after consolidation");
    test::check_equal(heap.min_id(), 1, "new minimum is id 1 (key 110)");
}

void test_fibonacci_cascading_cut() {
    test::section("FibonacciHeap: cut and cascading cut");
    ch::FibonacciHeap heap(16);
    build_consolidated_heap(heap);

    // Find a non-root node p with at least 2 children (the degree-2 child of the
    // degree-3 root always qualifies), and two of its children x and y.
    int p = -1;
    for (int id = 0; id < 16 && p == -1; id++) {
        if (heap.contains(id) && heap.parent_of(id) != -1 && heap.degree_of(id) >= 2) {
            p = id;
        }
    }
    test::check(p != -1, "found a non-root node with 2 children");
    if (p == -1) return;

    int x = -1;
    int y = -1;
    for (int id = 0; id < 16; id++) {
        if (heap.contains(id) && heap.parent_of(id) == p) {
            if (x == -1) x = id;
            else if (y == -1) y = id;
        }
    }
    int grandparent = heap.parent_of(p);
    int roots_before = heap.num_roots();

    // First cut: x loses its place; p loses its first child and becomes MARKED.
    heap.decrease_key(x, 1);
    test::check(heap.parent_of(x) == -1, "decreased child x is cut and becomes a root");
    test::check(heap.is_marked(p), "its parent p is now marked (lost one child)");
    test::check_equal(heap.num_roots(), roots_before + 1, "root count +1");
    test::check_equal(heap.min_id(), x, "x (key 1) is the new minimum");

    // Second cut on the same parent: p is already marked, so p is cut too (cascading).
    heap.decrease_key(y, 2);
    test::check(heap.parent_of(y) == -1, "second child y is cut");
    test::check(heap.parent_of(p) == -1, "cascading cut: marked p is cut and becomes a root");
    test::check(!heap.is_marked(p), "p is unmarked once it is a root");
    test::check(heap.parent_of(grandparent) == -1 && !heap.is_marked(grandparent),
                "p's old parent is a root, so the cascade stopped there (roots are never marked)");
    test::check_equal(heap.num_roots(), roots_before + 3, "root count +3 in total (x, y, p)");
    test::check(heap.is_valid(), "structure valid after cascading cut");

    // Decreasing a root never cuts anything.
    int roots_now = heap.num_roots();
    heap.decrease_key(p, 0);
    test::check_equal(heap.num_roots(), roots_now, "decreasing a root does not change the root count");

    // Everything still comes out in order.
    ch::Weight previous = -1;
    bool sorted = true;
    while (!heap.empty()) {
        ch::Weight key = heap.min_key();
        if (key < previous) sorted = false;
        previous = key;
        heap.pop_min();
        if (!heap.is_valid()) sorted = false;
    }
    test::check(sorted, "remaining items pop in non-decreasing key order");
}

}  // namespace

int main() {
    try {
        run_common_tests<ch::BinaryHeap>("BinaryHeap");
        run_common_tests<ch::FibonacciHeap>("FibonacciHeap");
        test_fibonacci_lazy_push_and_consolidate();
        test_fibonacci_cascading_cut();
        test_binary_update_key_and_clear();
    } catch (const std::exception& error) {
        test::check(false, std::string("unexpected exception: ") + error.what());
    }
    return test::finish("test_heaps");
}
