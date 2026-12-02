#include <kaHIP_interface.h>

#include <cstdio>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

// Number of connected components of the graph without the nodes in `removed`.
static int components_without(int n, const kahip_idx* xadj, const kahip_idx* adjncy,
                              const std::vector<bool>& removed) {
  std::vector<bool> seen(removed);
  int count = 0;
  for (int start = 0; start < n; ++start) {
    if (seen[start]) continue;
    ++count;
    std::vector<int> stack(1, start);
    seen[start] = true;
    while (!stack.empty()) {
      int v = stack.back();
      stack.pop_back();
      for (kahip_idx e = xadj[v]; e < xadj[v + 1]; ++e) {
        int w = adjncy[e];
        if (!seen[w]) {
          seen[w] = true;
          stack.push_back(w);
        }
      }
    }
  }
  return count;
}

int main() {
  check(kahip_sizeof_idx() == 4, "kahip_idx is 32-bit by default");

  // Two triangles {0,1,2} and {3,4,5} joined by the edge 2-3: the only
  // bisection into blocks of three cuts that one edge.
  {
    int n = 6;
    kahip_idx xadj[] = {0, 2, 4, 7, 10, 12, 14};
    kahip_idx adjncy[] = {1, 2, 0, 2, 0, 1, 3, 2, 4, 5, 3, 5, 3, 4};
    int nparts = 2;
    double imbalance = 0.03;
    kahip_idx edgecut = -1;
    int part[6] = {-1, -1, -1, -1, -1, -1};
    kaffpa(&n, nullptr, xadj, nullptr, adjncy, &nparts, &imbalance, true, 1, STRONG,
           &edgecut, part);
    check(edgecut == 1, "kaffpa cuts one edge between the triangles");
    check(part[0] == part[1] && part[1] == part[2], "first triangle in one block");
    check(part[3] == part[4] && part[4] == part[5], "second triangle in one block");
    check(part[0] != part[3] && (part[0] == 0 || part[0] == 1) && (part[3] == 0 || part[3] == 1),
          "triangles in blocks 0 and 1");
  }

  // The weighted cycle 0-1-...-7-0, edge (i, i+1) weighing w[i].  A bisection
  // into blocks of four cuts at least two edges, and only the two arcs cut
  // two edges; of the four such cuts, (2,3) + (6,7) weighs 2 + 3 = 5 and every
  // other 10, and a cut of four or more edges weighs at least 2 + 3 + 5 + 5.
  {
    int n = 8;
    const kahip_idx w[8] = {5, 5, 2, 5, 5, 5, 3, 5};
    kahip_idx xadj[9];
    kahip_idx adjncy[16];
    kahip_idx adjcwgt[16];
    for (int v = 0; v < n; ++v) {
      xadj[v] = 2 * v;
      adjncy[2 * v] = (v + n - 1) % n;
      adjcwgt[2 * v] = w[(v + n - 1) % n];
      adjncy[2 * v + 1] = (v + 1) % n;
      adjcwgt[2 * v + 1] = w[v];
    }
    xadj[n] = 2 * n;
    int nparts = 2;
    double imbalance = 0.03;
    kahip_idx edgecut = -1;
    int part[8];
    kaffpa(&n, nullptr, xadj, adjcwgt, adjncy, &nparts, &imbalance, true, 1, STRONG,
           &edgecut, part);
    check(edgecut == 5, "kaffpa finds the weighted cycle's minimum cut");
    check(part[3] == part[4] && part[4] == part[5] && part[5] == part[6],
          "nodes 3-6 in one block");
    check(part[7] == part[0] && part[0] == part[1] && part[1] == part[2],
          "nodes 7, 0, 1, 2 in one block");
    check(part[3] != part[7], "the two arcs in different blocks");
  }

  // Triangles {0,1,2} and {4,5,6} joined through node 3 (edges 2-3, 3-4): the
  // graph is connected, so a separator needs a node, and one node suffices.
  {
    int n = 7;
    kahip_idx xadj[] = {0, 2, 4, 7, 9, 12, 14, 16};
    kahip_idx adjncy[] = {1, 2, 0, 2, 0, 1, 3, 2, 4, 3, 5, 6, 4, 6, 4, 5};
    int nparts = 2;
    double imbalance = 0.03;
    int size = -1;
    int* separator = nullptr;
    node_separator(&n, nullptr, xadj, nullptr, adjncy, &nparts, &imbalance, true, 1, STRONG,
                   &size, &separator);
    check(size == 1 && separator != nullptr, "node_separator returns one node");
    if (size == 1 && separator != nullptr && separator[0] >= 0 && separator[0] < n) {
      std::vector<bool> removed(n, false);
      removed[separator[0]] = true;
      check(components_without(n, xadj, adjncy, removed) >= 2,
            "removing the separator disconnects the graph");
    } else {
      check(false, "separator node in range");
    }
    delete[] separator;
  }

  if (failures == 0) std::printf("kahip: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
