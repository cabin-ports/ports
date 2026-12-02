#include <cstdint>
#include <dagir/algorithms.hpp>
#include <dagir/build_ir.hpp>
#include <dagir/node_id.hpp>
#include <dagir/render_dot.hpp>
#include <iostream>
#include <map>
#include <numeric>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::cerr << __FILE__ << ":" << __LINE__ << ": " #cond "\n";     \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

struct H {
  std::uint64_t id;
  std::uint64_t stable_key() const { return id; }
  const void* debug_address() const { return this; }
  friend bool operator==(H a, H b) { return a.id == b.id; }
  friend bool operator!=(H a, H b) { return !(a == b); }
};

struct V {
  using handle = H;
  std::vector<H> start;
  std::multimap<std::uint64_t, std::uint64_t> adj;

  std::vector<H> roots() const { return start; }
  std::vector<dagir::basic_edge<H>> children(H h) const {
    std::vector<dagir::basic_edge<H>> out;
    auto [lo, hi] = adj.equal_range(h.id);
    for (auto it = lo; it != hi; ++it) out.push_back({H{it->second}});
    return out;
  }
};

static_assert(dagir::concepts::read_only_dag_view<V>);

}  // namespace

int main() {
  // Diamond: 1 -> 2, 1 -> 3, 2 -> 4, 3 -> 4.
  V diamond{{H{1}}, {{1, 2}, {1, 3}, {2, 4}, {3, 4}}};

  auto order = dagir::kahn_topological_order(diamond);
  CHECK(order.size() == 4);
  if (order.size() == 4) {
    CHECK(order[0].id == 1);
    CHECK(order[1].id == 2);
    CHECK(order[2].id == 3);
    CHECK(order[3].id == 4);
  }

  // Number of paths from each node down to the sink.
  auto paths = dagir::postorder_fold<V, int>(
      diamond, [](const V&, const H&, std::span<int> kids) {
        return kids.empty() ? 1 : std::accumulate(kids.begin(), kids.end(), 0);
      });
  CHECK(paths.size() == 4);
  CHECK(paths.at(4) == 1);
  CHECK(paths.at(2) == 1);
  CHECK(paths.at(3) == 1);
  CHECK(paths.at(1) == 2);

  auto g = dagir::build_ir(diamond);
  CHECK(g.nodes.size() == 4);
  CHECK(g.edges.size() == 4);
  if (g.nodes.size() == 4 && g.edges.size() == 4) {
    CHECK(g.nodes[0].attributes.at("name") == "node1");
    CHECK(g.nodes[0].attributes.at("label") == "1");
    CHECK(g.nodes[3].attributes.at("name") == "node4");
    CHECK(g.nodes[3].attributes.at("label") == "4");
    const std::pair<std::uint64_t, std::uint64_t> want[] = {{1, 2}, {1, 3}, {2, 4}, {3, 4}};
    for (std::size_t i = 0; i < 4; ++i) {
      CHECK(g.edges[i].source == want[i].first);
      CHECK(g.edges[i].target == want[i].second);
    }
  }

  std::ostringstream dot;
  dagir::render_dot(dot, g);
  CHECK(dot.str() ==
        "digraph G {\n"
        "  rankdir=TB;\n"
        "  \"node1\" [label = \"1\", name = \"node1\", style = \"filled\"];\n"
        "  \"node2\" [label = \"2\", name = \"node2\", style = \"filled\"];\n"
        "  \"node3\" [label = \"3\", name = \"node3\", style = \"filled\"];\n"
        "  \"node4\" [label = \"4\", name = \"node4\", style = \"filled\"];\n"
        "  \"node1\" -> \"node2\";\n"
        "  \"node1\" -> \"node3\";\n"
        "  \"node2\" -> \"node4\";\n"
        "  \"node3\" -> \"node4\";\n"
        "}\n");

  // Custom attributors, and DOT escaping of a quote in a label.
  auto custom = dagir::build_ir(
      diamond,
      [](const V&, const H& h) {
        return dagir::ir_attr_map{{"label", "say \"" + std::to_string(h.id) + "\""}};
      },
      [](const V&, const H&, const H& child) {
        return dagir::ir_attr_map{{"label", "to" + std::to_string(child.id)}};
      });
  std::ostringstream dot2;
  dagir::render_dot(dot2, custom, "D");
  const std::string out = dot2.str();
  CHECK(out.starts_with("digraph D {\n  rankdir=TB;\n"));
  CHECK(out.find("\"node2\" [label = \"say \\\"2\\\"\", name = \"node2\", style = \"filled\"];\n") !=
        std::string::npos);
  CHECK(out.find("\"node1\" -> \"node3\" [label = \"to3\"];\n") != std::string::npos);

  // A cycle among the reachable nodes is rejected.
  V cyclic{{H{1}}, {{1, 2}, {2, 1}}};
  bool threw = false;
  try {
    dagir::kahn_topological_order(cyclic);
  } catch (const std::runtime_error&) {
    threw = true;
  }
  CHECK(threw);

  // Ids are handed out in first-use order and are stable per key.
  CHECK(dagir::utility::make_node_id(42) == "node000");
  CHECK(dagir::utility::make_node_id(42) == "node000");
  CHECK(dagir::utility::make_node_id(7) == "node001");

  if (failures == 0) std::cout << "dagir OK\n";
  return failures == 0 ? 0 : 1;
}
