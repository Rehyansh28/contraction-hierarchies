// node_ordering.hpp - which node to contract next
// priority = edge difference + deleted neighbours, smaller goes first
#ifndef CH_NODE_ORDERING_HPP
#define CH_NODE_ORDERING_HPP

#include "ch/contraction.hpp"
#include "ch/graph.hpp"

namespace ch {

// shortcuts added - edges removed
int edge_difference(const ContractionGraph& graph, int v, WitnessSearch& search,
                    const ContractionOptions& options);

// smaller = contracted earlier
Weight contraction_priority(const ContractionGraph& graph, int v, WitnessSearch& search,
                            const ContractionOptions& options);

}  // namespace ch

#endif  // CH_NODE_ORDERING_HPP