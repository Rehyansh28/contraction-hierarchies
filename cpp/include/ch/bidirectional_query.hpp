// bidirectional_query.hpp - CH query
// two dijkstras that only go up: forward from s, backward from t. answer = min of df[v] + db[v]
// over nodes both reached. a side stops when its smallest key >= best
#ifndef CH_BIDIRECTIONAL_QUERY_HPP
#define CH_BIDIRECTIONAL_QUERY_HPP

#include <vector>

#include "ch/binary_heap.hpp"
#include "ch/ch_graph.hpp"
#include "ch/graph.hpp"

namespace ch {

struct CHQueryResult {
    Weight distance = kInfinity;  // kInfinity if unreachable
    int meeting_node = -1;  // top node, -1 if none
    std::vector<int> route;  // original road nodes
    int nodes_settled = 0;  // pops of both sides
};

class CHQuery {
public:
    explicit CHQuery(const CHGraph& graph);

    // with want_route = false the route isn't unpacked (benchmark only times the distance)
    CHQueryResult run(int source, int target, bool want_route = true);

private:
    // settles one node of one side
    void settle_one(bool forward, Weight& best, int& meeting_node, int& settled);
    void reset();
    std::vector<int> build_route(int source, int target, int meeting_node) const;

    const CHGraph& graph_;
    BinaryHeap forward_heap_;
    BinaryHeap backward_heap_;
    std::vector<Weight> forward_distance_;
    std::vector<Weight> backward_distance_;
    std::vector<int> forward_parent_;  // previous node from source
    std::vector<int> backward_parent_;  // next node towards target
    std::vector<int> touched_;
};

}  // namespace ch

#endif  // CH_BIDIRECTIONAL_QUERY_HPP