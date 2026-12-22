#include <viz/viz.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <queue>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

struct GridCoord {
    int x = 0;
    int y = 0;
};

struct PuzzleSpec {
    std::string label;
    std::string raw_input;
    int id1 = 1;
    int id2 = 2;
    int id3 = 3;
    GridCoord p1{47, 30};
    GridCoord p2{29, 59};
    GridCoord p3{56, 35};
    int target_id = 2026;
};

struct AirfieldGraph {
    int n = 0;
    int side = 0;
    bool valid_square = false;
    std::string error;

    std::vector<int> idx_to_id;
    std::unordered_map<int, int> id_to_idx;
    std::vector<std::vector<int>> adj;
    std::vector<std::pair<int, int>> edges;

    std::vector<int> corners;           // up to 4 nodes with degree == 2
    std::array<int, 4> ordered_corners; // [0]=(0,0), [1]=(S-1,0), [2]=(0,S-1), [3]=(S-1,S-1)

    std::vector<GridCoord> rel_coords; // unfolded (x, y) in [0, side - 1]^2
    std::vector<std::vector<int>> grid; // grid[y][x] = node idx
    int middle_idx = -1;
};

// -----------------------------------------------------------------------------
// Input Parser & Topological Grid Unfolder
// -----------------------------------------------------------------------------

std::string trim_ws(const std::string& s) {
    const std::size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) {
        return {};
    }
    const std::size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

bool read_file_text(const std::string& path, std::string& out) {
    std::ifstream ifs(path);
    if (!ifs) {
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

AirfieldGraph parse_and_unfold(const std::string& input) {
    AirfieldGraph g;

    auto ensure_node = [&](int id) -> int {
        auto it = g.id_to_idx.find(id);
        if (it != g.id_to_idx.end()) {
            return it->second;
        }
        const int idx = static_cast<int>(g.idx_to_id.size());
        g.id_to_idx[id] = idx;
        g.idx_to_id.push_back(id);
        g.adj.emplace_back();
        return idx;
    };

    std::istringstream ss(input);
    std::string line;
    while (std::getline(ss, line)) {
        line = trim_ws(line);
        if (line.empty()) {
            continue;
        }
        const std::size_t dash = line.find('-');
        if (dash == std::string::npos) {
            continue;
        }
        const std::string lhs = trim_ws(line.substr(0, dash));
        if (lhs.empty()) {
            continue;
        }
        const int u_id = std::stoi(lhs);
        const int u = ensure_node(u_id);

        std::istringstream rhs(line.substr(dash + 1));
        std::string tok;
        while (std::getline(rhs, tok, ',')) {
            tok = trim_ws(tok);
            if (tok.empty()) {
                continue;
            }
            const int v_id = std::stoi(tok);
            const int v = ensure_node(v_id);
            if (u != v) {
                g.adj[static_cast<std::size_t>(u)].push_back(v);
                g.adj[static_cast<std::size_t>(v)].push_back(u);
            }
        }
    }

    g.n = static_cast<int>(g.idx_to_id.size());
    if (g.n == 0) {
        g.error = "Empty graph.";
        return g;
    }

    for (int u = 0; u < g.n; ++u) {
        auto& nb = g.adj[static_cast<std::size_t>(u)];
        std::sort(nb.begin(), nb.end());
        nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
        for (int v : nb) {
            if (u < v) {
                g.edges.emplace_back(u, v);
            }
        }
    }

    g.side = static_cast<int>(std::lround(std::sqrt(static_cast<double>(g.n))));
    if (g.side * g.side != g.n || g.side < 2) {
        g.error = "Node count (" + std::to_string(g.n) + ") is not a square >= 4.";
        return g;
    }

    for (int u = 0; u < g.n; ++u) {
        if (g.adj[static_cast<std::size_t>(u)].size() == 2u) {
            g.corners.push_back(u);
        }
    }
    if (g.corners.size() != 4u) {
        g.error = "Expected 4 corners (degree 2), found " + std::to_string(g.corners.size()) + ".";
        return g;
    }

    // Classify the 4 corners by BFS graph distance from corners[0]
    std::vector<int> dist(static_cast<std::size_t>(g.n), -1);
    std::queue<int> q;
    const int c0 = g.corners[0];
    dist[static_cast<std::size_t>(c0)] = 0;
    q.push(c0);
    while (!q.empty()) {
        const int cur = q.front();
        q.pop();
        for (int nb : g.adj[static_cast<std::size_t>(cur)]) {
            if (dist[static_cast<std::size_t>(nb)] == -1) {
                dist[static_cast<std::size_t>(nb)] = dist[static_cast<std::size_t>(cur)] + 1;
                q.push(nb);
            }
        }
    }

    g.ordered_corners = {c0, -1, -1, -1};
    for (std::size_t i = 1; i < g.corners.size(); ++i) {
        const int c = g.corners[i];
        const int d = dist[static_cast<std::size_t>(c)];
        if (d == 2 * (g.side - 1)) {
            g.ordered_corners[3] = c;
        } else if (g.ordered_corners[1] == -1) {
            g.ordered_corners[1] = c;
        } else {
            g.ordered_corners[2] = c;
        }
    }

    // Unfold square grid topologically from c0 = (0, 0)
    const int S = g.side;
    g.grid.assign(static_cast<std::size_t>(S), std::vector<int>(static_cast<std::size_t>(S), -1));
    g.rel_coords.assign(static_cast<std::size_t>(g.n), {0, 0});
    std::vector<bool> visited(static_cast<std::size_t>(g.n), false);

    auto mark = [&](int x, int y, int idx) {
        g.grid[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = idx;
        g.rel_coords[static_cast<std::size_t>(idx)] = {x, y};
        visited[static_cast<std::size_t>(idx)] = true;
    };

    const int n_right = g.adj[static_cast<std::size_t>(c0)][0];
    const int n_down = g.adj[static_cast<std::size_t>(c0)][1];
    mark(0, 0, c0);
    mark(1, 0, n_right);
    mark(0, 1, n_down);

    // Top boundary (y = 0)
    for (int x = 2; x < S; ++x) {
        const int prev = g.grid[0][static_cast<std::size_t>(x - 1)];
        int next = -1;
        for (int nb : g.adj[static_cast<std::size_t>(prev)]) {
            if (!visited[static_cast<std::size_t>(nb)] && g.adj[static_cast<std::size_t>(nb)].size() <= 3u) {
                next = nb;
                break;
            }
        }
        if (next < 0) {
            g.error = "Failed unfolding top edge.";
            return g;
        }
        mark(x, 0, next);
    }

    // Left boundary (x = 0)
    for (int y = 2; y < S; ++y) {
        const int prev = g.grid[static_cast<std::size_t>(y - 1)][0];
        int next = -1;
        for (int nb : g.adj[static_cast<std::size_t>(prev)]) {
            if (!visited[static_cast<std::size_t>(nb)] && g.adj[static_cast<std::size_t>(nb)].size() <= 3u) {
                next = nb;
                break;
            }
        }
        if (next < 0) {
            g.error = "Failed unfolding left edge.";
            return g;
        }
        mark(0, y, next);
    }

    // Interior: unique unvisited common neighbor of (x-1, y) and (x, y-1)
    for (int y = 1; y < S; ++y) {
        for (int x = 1; x < S; ++x) {
            const int left = g.grid[static_cast<std::size_t>(y)][static_cast<std::size_t>(x - 1)];
            const int up = g.grid[static_cast<std::size_t>(y - 1)][static_cast<std::size_t>(x)];
            const auto& up_adj = g.adj[static_cast<std::size_t>(up)];
            int found = -1;
            for (int nb : g.adj[static_cast<std::size_t>(left)]) {
                if (!visited[static_cast<std::size_t>(nb)] && std::find(up_adj.begin(), up_adj.end(), nb) != up_adj.end()) {
                    found = nb;
                    break;
                }
            }
            if (found < 0) {
                g.error = "Failed unfolding interior cell (" + std::to_string(x) + "," + std::to_string(y) + ").";
                return g;
            }
            mark(x, y, found);
        }
    }

    // Re-orient ordered_corners[1], [2], [3] to match grid corners exactly
    g.ordered_corners[0] = g.grid[0][0];
    g.ordered_corners[1] = g.grid[0][static_cast<std::size_t>(S - 1)];
    g.ordered_corners[2] = g.grid[static_cast<std::size_t>(S - 1)][0];
    g.ordered_corners[3] = g.grid[static_cast<std::size_t>(S - 1)][static_cast<std::size_t>(S - 1)];

    g.middle_idx = g.grid[static_cast<std::size_t>(S / 2)][static_cast<std::size_t>(S / 2)];
    g.valid_square = true;
    return g;
}

// -----------------------------------------------------------------------------
// Built-in Example & Synthetic Demo Generators
// -----------------------------------------------------------------------------

PuzzleSpec make_prompt_example_spec() {
    PuzzleSpec spec;
    spec.label = "Prompt Example (3x3)";
    spec.raw_input =
        "7-8\n"
        "6-9,8\n"
        "1-4,6\n"
        "5-7,6,2\n"
        "9-2,4\n"
        "3-1\n"
        "8-3\n";
    spec.id1 = 1;
    spec.id2 = 2;
    spec.id3 = 3;
    spec.p1 = {11, 20};
    spec.p2 = {10, 22};
    spec.p3 = {12, 20};
    spec.target_id = 7;
    return spec;
}

// Generates a scrambled 50x50 grid whose lights 1, 2, 3 match Part 2's anchor coordinates
PuzzleSpec make_synthetic_part2_spec() {
    constexpr int S = 50;
    constexpr int N = S * S;
    constexpr int ox = 15;
    constexpr int oy = 15;

    // Anchor puzzle coords: (47,30), (29,59), (56,35) -> local grid coords after a mirror/rotation
    // Apply a hidden symmetry + translation so the orientation search has to actually work!
    auto to_true = [](int gx, int gy) -> GridCoord {
        // Flip + transpose so orientation != identity
        const int rx = gy;
        const int ry = S - 1 - gx;
        return {ox + rx, oy + ry};
    };

    std::vector<int> grid_ids(static_cast<std::size_t>(N), 0);
    auto set_at_true = [&](int tx, int ty, int id) {
        for (int gy = 0; gy < S; ++gy) {
            for (int gx = 0; gx < S; ++gx) {
                const GridCoord c = to_true(gx, gy);
                if (c.x == tx && c.y == ty) {
                    grid_ids[static_cast<std::size_t>(gy * S + gx)] = id;
                    return;
                }
            }
        }
    };

    set_at_true(47, 30, 1);
    set_at_true(29, 59, 2);
    set_at_true(56, 35, 3);
    set_at_true(38, 42, 2026);

    std::vector<int> pool;
    pool.reserve(static_cast<std::size_t>(N));
    for (int id = 4; id <= N; ++id) {
        if (id != 2026) {
            pool.push_back(id);
        }
    }
    std::mt19937 rng(2026);
    std::shuffle(pool.begin(), pool.end(), rng);

    std::size_t pi = 0;
    for (int i = 0; i < N; ++i) {
        if (grid_ids[static_cast<std::size_t>(i)] == 0) {
            grid_ids[static_cast<std::size_t>(i)] = pool[pi++];
        }
    }

    std::ostringstream oss;
    std::vector<int> order(static_cast<std::size_t>(N));
    for (int i = 0; i < N; ++i) {
        order[static_cast<std::size_t>(i)] = i;
    }
    std::shuffle(order.begin(), order.end(), rng);

    for (int idx : order) {
        const int gx = idx % S;
        const int gy = idx / S;
        std::vector<int> nbs;
        if (gx + 1 < S) {
            nbs.push_back(grid_ids[static_cast<std::size_t>(gy * S + (gx + 1))]);
        }
        if (gy + 1 < S) {
            nbs.push_back(grid_ids[static_cast<std::size_t>((gy + 1) * S + gx)]);
        }
        if (!nbs.empty()) {
            oss << grid_ids[static_cast<std::size_t>(idx)] << "-";
            for (std::size_t k = 0; k < nbs.size(); ++k) {
                if (k > 0) {
                    oss << ",";
                }
                oss << nbs[k];
            }
            oss << "\n";
        }
    }

    PuzzleSpec spec;
    spec.label = "Synthetic Demo (50x50)";
    spec.raw_input = oss.str();
    spec.id1 = 1;
    spec.id2 = 2;
    spec.id3 = 3;
    spec.p1 = {47, 30};
    spec.p2 = {29, 59};
    spec.p3 = {56, 35};
    spec.target_id = 2026;
    return spec;
}

// -----------------------------------------------------------------------------
// Dihedral Orientation Helper (4 corners x 2 mirror/water-image states)
// -----------------------------------------------------------------------------

GridCoord apply_orientation(GridCoord p, int side, int orient_idx) {
    const int rot = (orient_idx / 2) % 4;
    const bool mirror = (orient_idx % 2) == 1;
    int x = p.x;
    int y = p.y;
    if (mirror) {
        std::swap(x, y);
    }
    const int m = side - 1;
    switch (rot) {
    case 0:
        return {x, y};
    case 1:
        return {m - y, x};
    case 2:
        return {m - x, m - y};
    case 3:
    default:
        return {y, m - x};
    }
}

struct OrientationEval {
    bool valid = false;
    bool matches = false;
    int orient_idx = 0;
    int dx = 0;
    int dy = 0;
    GridCoord c1{};
    GridCoord c2{};
    GridCoord c3{};
    GridCoord c_target{};
};

OrientationEval evaluate_orientation(const AirfieldGraph& g, const PuzzleSpec& spec, int orient_idx) {
    OrientationEval ev;
    ev.orient_idx = orient_idx;
    if (!g.valid_square) {
        return ev;
    }

    auto it1 = g.id_to_idx.find(spec.id1);
    auto it2 = g.id_to_idx.find(spec.id2);
    auto it3 = g.id_to_idx.find(spec.id3);
    if (it1 == g.id_to_idx.end() || it2 == g.id_to_idx.end() || it3 == g.id_to_idx.end()) {
        return ev;
    }

    const GridCoord r1 = apply_orientation(g.rel_coords[static_cast<std::size_t>(it1->second)], g.side, orient_idx);
    const GridCoord r2 = apply_orientation(g.rel_coords[static_cast<std::size_t>(it2->second)], g.side, orient_idx);
    const GridCoord r3 = apply_orientation(g.rel_coords[static_cast<std::size_t>(it3->second)], g.side, orient_idx);

    ev.dx = spec.p1.x - r1.x;
    ev.dy = spec.p1.y - r1.y;
    ev.c1 = {r1.x + ev.dx, r1.y + ev.dy};
    ev.c2 = {r2.x + ev.dx, r2.y + ev.dy};
    ev.c3 = {r3.x + ev.dx, r3.y + ev.dy};
    ev.valid = true;
    ev.matches = (ev.c2.x == spec.p2.x && ev.c2.y == spec.p2.y && ev.c3.x == spec.p3.x && ev.c3.y == spec.p3.y);

    auto it_t = g.id_to_idx.find(spec.target_id);
    if (it_t != g.id_to_idx.end()) {
        const GridCoord rt = apply_orientation(g.rel_coords[static_cast<std::size_t>(it_t->second)], g.side, orient_idx);
        ev.c_target = {rt.x + ev.dx, rt.y + ev.dy};
    }
    return ev;
}

// -----------------------------------------------------------------------------
// Cloth Physics Simulation + Orientation Visualizer
// -----------------------------------------------------------------------------

enum class SimPhase {
    ClothRelax,
    Part1Highlight,
    OrientSearch,
    Solved,
};

class AirfieldVisualizer {
public:
    void load_spec(PuzzleSpec spec) {
        m_spec = std::move(spec);
        m_graph = parse_and_unfold(m_spec.raw_input);
        m_world_scale = (m_graph.side <= 7) ? 2.1f : (14.0f / static_cast<float>(std::max(m_graph.side - 1, 1)));
        reset_simulation();
    }

    void reset_simulation() {
        m_phase = SimPhase::ClothRelax;
        m_phase_time = 0.0f;
        m_orient_idx = 0;
        m_orient_step_timer = 0.0f;
        m_solved_eval = {};
        m_current_eval = {};

        const int n = m_graph.n;
        m_pos.resize(static_cast<std::size_t>(n));
        m_vel.assign(static_cast<std::size_t>(n), {0.0f, 0.0f, 0.0f});
        m_force.assign(static_cast<std::size_t>(n), {0.0f, 0.0f, 0.0f});
        m_from_pos.resize(static_cast<std::size_t>(n));
        m_to_pos.resize(static_cast<std::size_t>(n));

        std::mt19937 rng(1337);
        const float tangle_r = std::max(1.4f, 0.20f * static_cast<float>(m_graph.side));
        std::uniform_real_distribution<float> dist_xz(-tangle_r, tangle_r);
        std::uniform_real_distribution<float> dist_y(0.15f, 2.4f);

        for (int i = 0; i < n; ++i) {
            m_pos[static_cast<std::size_t>(i)] = {dist_xz(rng), dist_y(rng), dist_xz(rng)};
        }

        // Spatial hash table capacity (power of 2 >= 4*n)
        m_hash_cap = 256;
        while (m_hash_cap < n * 4) {
            m_hash_cap *= 2;
        }
        m_cell_head.assign(static_cast<std::size_t>(m_hash_cap), -1);
        m_cell_next.assign(static_cast<std::size_t>(n), -1);
        m_max_speed = 999.0f;
        m_min_pair_dist = 0.0f;

        if (m_graph.valid_square) {
            std::printf("[Airfield] Parsed %dx%d grid (%d nodes). Part 1 Middle ID = %d\n",
                        m_graph.side, m_graph.side, m_graph.n,
                        m_graph.idx_to_id[static_cast<std::size_t>(m_graph.middle_idx)]);
        } else {
            std::fprintf(stderr, "[Airfield] Parse error: %s\n", m_graph.error.c_str());
        }
    }

    void update(float dt) {
        if (!m_graph.valid_square || m_paused) {
            return;
        }

        const float eff_dt = std::min(dt, 0.05f) * m_sim_speed;
        m_phase_time += eff_dt;

        switch (m_phase) {
        case SimPhase::ClothRelax: {
            constexpr int kSubsteps = 5;
            const float sub_dt = eff_dt / static_cast<float>(kSubsteps);
            for (int s = 0; s < kSubsteps; ++s) {
                step_cloth_physics(sub_dt);
            }

            const bool settled = (m_phase_time > 1.5f && m_max_speed < 0.10f && m_min_pair_dist > 0.55f);
            const bool timed_out = (m_phase_time > 7.5f);
            if (settled || timed_out) {
                begin_part1_snap();
            }
            break;
        }

        case SimPhase::Part1Highlight: {
            const float u = std::clamp(m_phase_time / 0.65f, 0.0f, 1.0f);
            const float smooth = u * u * (3.0f - 2.0f * u);
            for (int i = 0; i < m_graph.n; ++i) {
                const auto idx = static_cast<std::size_t>(i);
                m_pos[idx] = {
                    m_from_pos[idx].x + (m_to_pos[idx].x - m_from_pos[idx].x) * smooth,
                    m_from_pos[idx].y + (m_to_pos[idx].y - m_from_pos[idx].y) * smooth,
                    m_from_pos[idx].z + (m_to_pos[idx].z - m_from_pos[idx].z) * smooth,
                };
            }
            if (m_phase_time >= 1.75f) {
                begin_orient_search();
            }
            break;
        }

        case SimPhase::OrientSearch: {
            m_orient_step_timer += eff_dt;
            constexpr float kMorphDur = 0.45f;
            constexpr float kHoldDur = 0.55f;

            const float u = std::clamp(m_orient_step_timer / kMorphDur, 0.0f, 1.0f);
            const float smooth = u * u * (3.0f - 2.0f * u);
            const float arc_lift = std::sin(u * 3.14159265f) * (m_orient_idx % 2 == 1 ? 1.8f : 0.7f);

            for (int i = 0; i < m_graph.n; ++i) {
                const auto idx = static_cast<std::size_t>(i);
                m_pos[idx] = {
                    m_from_pos[idx].x + (m_to_pos[idx].x - m_from_pos[idx].x) * smooth,
                    m_from_pos[idx].y + (m_to_pos[idx].y - m_from_pos[idx].y) * smooth + arc_lift,
                    m_from_pos[idx].z + (m_to_pos[idx].z - m_from_pos[idx].z) * smooth,
                };
            }

            if (m_orient_step_timer >= kMorphDur + kHoldDur) {
                if (m_current_eval.matches) {
                    m_solved_eval = m_current_eval;
                    m_phase = SimPhase::Solved;
                    m_phase_time = 0.0f;
                    std::printf("[Airfield] Part 2 orientation found (#%d: corner %d, mirror=%s) -> ID %d at (%d, %d)\n",
                                m_orient_idx, m_orient_idx / 2, (m_orient_idx % 2 == 1) ? "yes" : "no",
                                m_spec.target_id, m_solved_eval.c_target.x, m_solved_eval.c_target.y);
                } else if (m_orient_idx + 1 < 8) {
                    advance_orientation(m_orient_idx + 1);
                } else {
                    m_phase = SimPhase::Solved;
                    m_phase_time = 0.0f;
                }
            }
            break;
        }

        case SimPhase::Solved:
            break;
        }
    }

    void render(viz::App& app) const {
        const bool is_2d = app.is_2d();
        if (is_2d) {
            app.draw.grid_2d(10.0f, 1.0f, viz::Color::gray(0.18f));
        } else {
            app.draw.grid_3d(10.0f, 1.0f, viz::Color::gray(0.18f));
        }

        if (!m_graph.valid_square) {
            return;
        }

        // 1. Draw wires (edges)
        const viz::Color wire_col =
            (m_phase == SimPhase::Solved) ? viz::Color{0.25f, 0.72f, 0.90f, 0.65f} : viz::Color{0.35f, 0.55f, 0.78f, 0.65f};
        for (const auto& [u, v] : m_graph.edges) {
            const viz::Vec3 pa = to_world(m_pos[static_cast<std::size_t>(u)]);
            const viz::Vec3 pb = to_world(m_pos[static_cast<std::size_t>(v)]);
            if (is_2d) {
                app.draw.line_2d({pa.x, pa.z}, {pb.x, pb.z}, wire_col);
            } else {
                app.draw.line_3d(pa, pb, wire_col);
            }
        }

        // 2. Draw regular nodes
        const float pt_r = (m_graph.side <= 7) ? 0.14f : std::max(0.035f, m_world_scale * 0.22f);
        const float hi_r = (m_graph.side <= 7) ? 0.24f : std::max(0.09f, m_world_scale * 0.52f);

        const int idx1 = find_idx(m_spec.id1);
        const int idx2 = find_idx(m_spec.id2);
        const int idx3 = find_idx(m_spec.id3);
        const int idx_t = find_idx(m_spec.target_id);

        for (int i = 0; i < m_graph.n; ++i) {
            if (i == m_graph.middle_idx && m_phase != SimPhase::ClothRelax) {
                continue;
            }
            if ((m_phase == SimPhase::OrientSearch || m_phase == SimPhase::Solved) &&
                (i == idx1 || i == idx2 || i == idx3 || i == idx_t)) {
                continue;
            }

            const viz::Vec3 p = to_world(m_pos[static_cast<std::size_t>(i)]);
            const bool is_corner = std::find(m_graph.corners.begin(), m_graph.corners.end(), i) != m_graph.corners.end();
            const viz::Color col = is_corner ? viz::Color::yellow() : viz::Color::gray(0.82f);
            const float r = is_corner ? pt_r * 1.45f : pt_r;
            if (is_2d) {
                app.draw.point_2d({p.x, p.z}, col, r);
            } else {
                app.draw.point_3d(p, col, r);
            }

            if (m_graph.n <= 25) {
                char buf[16];
                std::snprintf(buf, sizeof(buf), "%d", m_graph.idx_to_id[static_cast<std::size_t>(i)]);
                if (is_2d) {
                    app.draw.label_2d({p.x + 0.12f, p.z + 0.12f}, buf, viz::Color::white());
                } else {
                    app.draw.label_3d({p.x, p.y + 0.28f, p.z}, buf, viz::Color::white());
                }
            }
        }

        // 3. Part 1 middle node highlight
        if (m_phase != SimPhase::ClothRelax && m_graph.middle_idx >= 0) {
            const viz::Vec3 mp = to_world(m_pos[static_cast<std::size_t>(m_graph.middle_idx)]);
            draw_highlight(app, mp, hi_r * 1.1f, viz::Color::green());
            char lbl[48];
            std::snprintf(lbl, sizeof(lbl), "MID #%d", m_graph.idx_to_id[static_cast<std::size_t>(m_graph.middle_idx)]);
            draw_lbl(app, mp, hi_r * 1.8f, lbl, viz::Color::green());
        }

        // 4. Part 2 anchors (1, 2, 3) & target coordinate markers
        if (m_phase == SimPhase::OrientSearch || m_phase == SimPhase::Solved) {
            const viz::Vec3 t1 = puzzle_to_world(m_spec.p1);
            const viz::Vec3 t2 = puzzle_to_world(m_spec.p2);
            const viz::Vec3 t3 = puzzle_to_world(m_spec.p3);

            draw_target_marker(app, t1, hi_r * 1.35f, viz::Color::cyan(), "Target 1");
            draw_target_marker(app, t2, hi_r * 1.35f, viz::Color::orange(), "Target 2");
            draw_target_marker(app, t3, hi_r * 1.35f, viz::Color{0.85f, 0.35f, 0.95f, 1.0f}, "Target 3");

            if (idx1 >= 0) {
                const viz::Vec3 p1 = to_world(m_pos[static_cast<std::size_t>(idx1)]);
                draw_highlight(app, p1, hi_r, viz::Color::cyan());
                draw_lbl(app, p1, hi_r * 1.6f, "ID 1", viz::Color::cyan());
            }
            if (idx2 >= 0) {
                const viz::Vec3 p2 = to_world(m_pos[static_cast<std::size_t>(idx2)]);
                draw_highlight(app, p2, hi_r, viz::Color::orange());
                draw_lbl(app, p2, hi_r * 1.6f, "ID 2", viz::Color::orange());
                draw_mismatch_arrow(app, p2, t2, m_current_eval.c2.x == m_spec.p2.x && m_current_eval.c2.y == m_spec.p2.y);
            }
            if (idx3 >= 0) {
                const viz::Vec3 p3 = to_world(m_pos[static_cast<std::size_t>(idx3)]);
                const viz::Color c3{0.85f, 0.35f, 0.95f, 1.0f};
                draw_highlight(app, p3, hi_r, c3);
                draw_lbl(app, p3, hi_r * 1.6f, "ID 3", c3);
                draw_mismatch_arrow(app, p3, t3, m_current_eval.c3.x == m_spec.p3.x && m_current_eval.c3.y == m_spec.p3.y);
            }

            if (m_phase == SimPhase::Solved && m_solved_eval.matches && idx_t >= 0) {
                const viz::Vec3 pt = to_world(m_pos[static_cast<std::size_t>(idx_t)]);
                draw_highlight(app, pt, hi_r * 1.35f, viz::Color::red());
                char tlbl[64];
                std::snprintf(tlbl, sizeof(tlbl), "ID %d (%d, %d)", m_spec.target_id, m_solved_eval.c_target.x, m_solved_eval.c_target.y);
                draw_lbl(app, pt, hi_r * 2.0f, tlbl, viz::Color::yellow());
            }
        }
    }

    void draw_ui(viz::App& app, const std::string& loaded_file_path, bool has_loaded_file) {
        viz::ui::set_next_window_pos({12.0f, 12.0f}, true);
        if (viz::ui::begin("Obscured Airfield Solver")) {
            viz::ui::text("Input: %s (%dx%d = %d lights)", m_spec.label.c_str(), m_graph.side, m_graph.side, m_graph.n);
            if (!m_graph.valid_square) {
                viz::ui::text_colored(viz::Color::red(), "Error: %s", m_graph.error.c_str());
            } else {
                const int mid_id = m_graph.idx_to_id[static_cast<std::size_t>(m_graph.middle_idx)];
                viz::ui::text_colored(viz::Color::green(), "Part 1 (Middle Light): %d", mid_id);

                if (m_phase == SimPhase::ClothRelax) {
                    viz::ui::text_colored(viz::Color::cyan(), "Phase: Cloth Untangling (v_max=%.2f, d_min=%.2f)",
                                          static_cast<double>(m_max_speed), static_cast<double>(m_min_pair_dist));
                } else if (m_phase == SimPhase::Part1Highlight) {
                    viz::ui::text_colored(viz::Color::yellow(), "Phase: Cloth Balanced -> Locating Middle Light");
                } else if (m_phase == SimPhase::OrientSearch) {
                    const int rot = (m_orient_idx / 2) * 90;
                    const bool mir = (m_orient_idx % 2) == 1;
                    viz::ui::text_colored(viz::Color::orange(), "Phase: Testing Orientation %d/8 (rot=%d deg, %s)",
                                          m_orient_idx + 1, rot, mir ? "MIRROR / water image" : "direct");
                    viz::ui::text("  Anchor check: %s", m_current_eval.matches ? "MATCH!" : "mismatch -> trying next...");
                } else if (m_phase == SimPhase::Solved) {
                    if (m_solved_eval.matches) {
                        viz::ui::text_colored(viz::Color::yellow(), "Part 2 (ID %d): (%d, %d)",
                                              m_spec.target_id, m_solved_eval.c_target.x, m_solved_eval.c_target.y);
                    } else {
                        viz::ui::text_colored(viz::Color::red(), "Part 2: No matching orientation for given anchors.");
                    }
                }
            }

            viz::ui::separator();
            if (viz::ui::button("Replay Cloth (R)")) {
                reset_simulation();
            }
            viz::ui::same_line();
            if (viz::ui::button(m_paused ? "Resume (Space)" : "Pause (Space)")) {
                m_paused = !m_paused;
            }
            viz::ui::same_line();
            if (viz::ui::button("Skip to Orient")) {
                if (m_graph.valid_square && m_phase == SimPhase::ClothRelax) {
                    begin_part1_snap();
                }
            }

            bool mode_2d = app.is_2d();
            if (viz::ui::checkbox("2D Top-Down View (M)", &mode_2d)) {
                app.set_2d(mode_2d);
            }
            viz::ui::checkbox("Use Corner Tethers (Unfold Aid)", &m_corner_tethers);
            viz::ui::slider_float("Sim Speed", &m_sim_speed, 0.25f, 3.0f);

            viz::ui::separator();
            viz::ui::text("Datasets:");
            if (viz::ui::button("3x3 Example")) {
                load_spec(make_prompt_example_spec());
            }
            viz::ui::same_line();
            if (viz::ui::button("50x50 Demo")) {
                load_spec(make_synthetic_part2_spec());
            }
            if (has_loaded_file) {
                viz::ui::same_line();
                if (viz::ui::button("Reload File")) {
                    std::string txt;
                    if (read_file_text(loaded_file_path, txt)) {
                        PuzzleSpec ps;
                        ps.label = loaded_file_path;
                        ps.raw_input = std::move(txt);
                        load_spec(std::move(ps));
                    }
                }
            }
        }
        viz::ui::end();

        viz::ui::legend("##airfield_legend", {12.0f, 340.0f},
                        {
                            {"Corners (deg 2)", viz::Color::yellow()},
                            {"Part 1 Middle", viz::Color::green()},
                            {"Light 1 / Target", viz::Color::cyan()},
                            {"Light 2 / Target", viz::Color::orange()},
                            {"Light 3 / Target", viz::Color{0.85f, 0.35f, 0.95f, 1.0f}},
                            {"Part 2 Target ID", viz::Color::red()},
                        });
    }

private:
    PuzzleSpec m_spec;
    AirfieldGraph m_graph;
    SimPhase m_phase = SimPhase::ClothRelax;
    float m_phase_time = 0.0f;
    float m_sim_speed = 1.0f;
    bool m_paused = false;
    bool m_corner_tethers = true;
    float m_world_scale = 1.0f;

    std::vector<viz::Vec3> m_pos;
    std::vector<viz::Vec3> m_vel;
    std::vector<viz::Vec3> m_force;
    std::vector<viz::Vec3> m_from_pos;
    std::vector<viz::Vec3> m_to_pos;

    int m_hash_cap = 256;
    std::vector<int> m_cell_head;
    std::vector<int> m_cell_next;
    float m_max_speed = 0.0f;
    float m_min_pair_dist = 0.0f;

    int m_orient_idx = 0;
    float m_orient_step_timer = 0.0f;
    OrientationEval m_current_eval;
    OrientationEval m_solved_eval;
    float m_ref_x = 0.0f;
    float m_ref_y = 0.0f;

    int find_idx(int id) const {
        auto it = m_graph.id_to_idx.find(id);
        return it == m_graph.id_to_idx.end() ? -1 : it->second;
    }

    viz::Vec3 to_world(viz::Vec3 phys) const {
        return {phys.x * m_world_scale, phys.y * m_world_scale, phys.z * m_world_scale};
    }

    viz::Vec3 puzzle_to_world(GridCoord c) const {
        return {(static_cast<float>(c.x) - m_ref_x) * m_world_scale, 0.0f, (static_cast<float>(c.y) - m_ref_y) * m_world_scale};
    }

    std::size_t hash_cell(int cx, int cy, int cz) const {
        const std::uint64_t h = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) * 73856093ull) ^
                                (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cy)) * 19349663ull) ^
                                (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cz)) * 83492791ull);
        return static_cast<std::size_t>(h & static_cast<std::uint64_t>(m_hash_cap - 1));
    }

    void step_cloth_physics(float dt) {
        const int n = m_graph.n;
        std::fill(m_force.begin(), m_force.end(), viz::Vec3{0.0f, 0.0f, 0.0f});

        // 1. Structural wire springs (rest length = 1.0)
        constexpr float kSpring = 90.0f;
        for (const auto& [u, v] : m_graph.edges) {
            const auto su = static_cast<std::size_t>(u);
            const auto sv = static_cast<std::size_t>(v);
            const float dx = m_pos[sv].x - m_pos[su].x;
            const float dy = m_pos[sv].y - m_pos[su].y;
            const float dz = m_pos[sv].z - m_pos[su].z;
            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (d > 1e-5f) {
                const float f = kSpring * (d - 1.0f) / d;
                m_force[su].x += dx * f;
                m_force[su].y += dy * f;
                m_force[su].z += dz * f;
                m_force[sv].x -= dx * f;
                m_force[sv].y -= dy * f;
                m_force[sv].z -= dz * f;
            }
        }

        // 2. Spatial-hash repulsion so overlapping nodes separate cleanly
        constexpr float kRepRadius = 1.15f;
        constexpr float kRepRadius2 = kRepRadius * kRepRadius;
        constexpr float kRepStrength = 20.0f;

        std::fill(m_cell_head.begin(), m_cell_head.end(), -1);
        for (int i = 0; i < n; ++i) {
            const auto si = static_cast<std::size_t>(i);
            const int cx = static_cast<int>(std::floor(m_pos[si].x / kRepRadius));
            const int cy = static_cast<int>(std::floor(m_pos[si].y / kRepRadius));
            const int cz = static_cast<int>(std::floor(m_pos[si].z / kRepRadius));
            const std::size_t bucket = hash_cell(cx, cy, cz);
            m_cell_next[si] = m_cell_head[bucket];
            m_cell_head[bucket] = i;
        }

        float min_d2 = 1e9f;
        for (int i = 0; i < n; ++i) {
            const auto si = static_cast<std::size_t>(i);
            const int cx = static_cast<int>(std::floor(m_pos[si].x / kRepRadius));
            const int cy = static_cast<int>(std::floor(m_pos[si].y / kRepRadius));
            const int cz = static_cast<int>(std::floor(m_pos[si].z / kRepRadius));

            for (int dz = -1; dz <= 1; ++dz) {
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        int j = m_cell_head[hash_cell(cx + dx, cy + dy, cz + dz)];
                        while (j >= 0) {
                            if (j > i) {
                                const auto sj = static_cast<std::size_t>(j);
                                float rx = m_pos[si].x - m_pos[sj].x;
                                float ry = m_pos[si].y - m_pos[sj].y;
                                float rz = m_pos[si].z - m_pos[sj].z;
                                float d2 = rx * rx + ry * ry + rz * rz;
                                if (d2 < kRepRadius2) {
                                    min_d2 = std::min(min_d2, d2);
                                    if (d2 < 1e-6f) {
                                        rx = 0.01f;
                                        ry = 0.01f;
                                        rz = -0.01f;
                                        d2 = rx * rx + ry * ry + rz * rz;
                                    }
                                    const float d = std::sqrt(d2);
                                    const float mag = kRepStrength * (1.0f - d / kRepRadius) / (d * (d + 0.15f));
                                    m_force[si].x += rx * mag;
                                    m_force[si].y += ry * mag;
                                    m_force[si].z += rz * mag;
                                    m_force[sj].x -= rx * mag;
                                    m_force[sj].y -= ry * mag;
                                    m_force[sj].z -= rz * mag;
                                }
                            }
                            j = m_cell_next[static_cast<std::size_t>(j)];
                        }
                    }
                }
            }
        }
        m_min_pair_dist = (min_d2 < 1e8f) ? std::sqrt(min_d2) : kRepRadius;

        // 3. Optional gentle corner tethers (like shaking a bedsheet flat by its 4 corners)
        if (m_corner_tethers) {
            const float half = 0.5f * static_cast<float>(m_graph.side - 1);
            const std::array<viz::Vec3, 4> targets = {{
                {-half, 0.0f, -half},
                {half, 0.0f, -half},
                {-half, 0.0f, half},
                {half, 0.0f, half},
            }};
            constexpr float kCornerPull = 16.0f;
            for (std::size_t c = 0; c < 4u; ++c) {
                const int idx = m_graph.ordered_corners[c];
                if (idx >= 0) {
                    const auto si = static_cast<std::size_t>(idx);
                    m_force[si].x += (targets[c].x - m_pos[si].x) * kCornerPull;
                    m_force[si].y += (targets[c].y - m_pos[si].y) * kCornerPull;
                    m_force[si].z += (targets[c].z - m_pos[si].z) * kCornerPull;
                }
            }
        }

        // 4. Soft Y-plane settling + semi-implicit Euler integration with damping
        const float damp = std::exp(-6.5f * dt);
        float max_v2 = 0.0f;
        for (int i = 0; i < n; ++i) {
            const auto si = static_cast<std::size_t>(i);
            m_force[si].y -= 7.5f * m_pos[si].y;

            m_vel[si].x = (m_vel[si].x + m_force[si].x * dt) * damp;
            m_vel[si].y = (m_vel[si].y + m_force[si].y * dt) * damp;
            m_vel[si].z = (m_vel[si].z + m_force[si].z * dt) * damp;

            const float v2 = m_vel[si].x * m_vel[si].x + m_vel[si].y * m_vel[si].y + m_vel[si].z * m_vel[si].z;
            max_v2 = std::max(max_v2, v2);
            if (v2 > 400.0f) {
                const float inv = 20.0f / std::sqrt(v2);
                m_vel[si].x *= inv;
                m_vel[si].y *= inv;
                m_vel[si].z *= inv;
            }

            m_pos[si].x += m_vel[si].x * dt;
            m_pos[si].y += m_vel[si].y * dt;
            m_pos[si].z += m_vel[si].z * dt;
        }
        m_max_speed = std::sqrt(max_v2);
    }

    void begin_part1_snap() {
        m_phase = SimPhase::Part1Highlight;
        m_phase_time = 0.0f;
        const float half = 0.5f * static_cast<float>(m_graph.side - 1);
        for (int i = 0; i < m_graph.n; ++i) {
            const auto si = static_cast<std::size_t>(i);
            m_from_pos[si] = m_pos[si];
            m_to_pos[si] = {static_cast<float>(m_graph.rel_coords[si].x) - half, 0.0f, static_cast<float>(m_graph.rel_coords[si].y) - half};
        }
    }

    void begin_orient_search() {
        m_phase = SimPhase::OrientSearch;
        m_phase_time = 0.0f;
        m_ref_x = static_cast<float>(m_spec.p1.x + m_spec.p2.x + m_spec.p3.x) / 3.0f;
        m_ref_y = static_cast<float>(m_spec.p1.y + m_spec.p2.y + m_spec.p3.y) / 3.0f;
        advance_orientation(0);
    }

    void advance_orientation(int next_idx) {
        m_orient_idx = next_idx;
        m_orient_step_timer = 0.0f;
        m_current_eval = evaluate_orientation(m_graph, m_spec, m_orient_idx);

        for (int i = 0; i < m_graph.n; ++i) {
            const auto si = static_cast<std::size_t>(i);
            m_from_pos[si] = m_pos[si];
            const GridCoord tc = apply_orientation(m_graph.rel_coords[si], m_graph.side, m_orient_idx);
            const float px = static_cast<float>(tc.x + m_current_eval.dx) - m_ref_x;
            const float py = static_cast<float>(tc.y + m_current_eval.dy) - m_ref_y;
            m_to_pos[si] = {px, 0.0f, py};
        }
    }

    void draw_highlight(viz::App& app, viz::Vec3 pos, float r, const viz::Color& col) const {
        if (app.is_2d()) {
            app.draw.circle_2d({pos.x, pos.z}, r, col, true, 20);
        } else {
            app.draw.sphere_3d(pos, r, col, true, 16, 10);
        }
    }

    void draw_target_marker(viz::App& app, viz::Vec3 pos, float r, const viz::Color& col, const char* lbl) const {
        if (app.is_2d()) {
            app.draw.circle_2d({pos.x, pos.z}, r, col, false, 24);
            app.draw.label_2d({pos.x + r * 1.1f, pos.z - r * 1.1f}, lbl, col);
        } else {
            app.draw.box_3d(pos, {r * 2.0f, r * 0.4f, r * 2.0f}, col, false, false);
            app.draw.label_3d({pos.x, pos.y - r * 1.5f, pos.z}, lbl, col);
        }
    }

    void draw_lbl(viz::App& app, viz::Vec3 pos, float y_off, const char* lbl, const viz::Color& col) const {
        if (app.is_2d()) {
            app.draw.label_2d({pos.x + y_off * 0.5f, pos.z + y_off * 0.5f}, lbl, col);
        } else {
            app.draw.label_3d({pos.x, pos.y + y_off, pos.z}, lbl, col);
        }
    }

    void draw_mismatch_arrow(viz::App& app, viz::Vec3 cur, viz::Vec3 tgt, bool ok) const {
        if (ok) {
            return;
        }
        const viz::Color col = viz::Color::red().with_alpha(0.85f);
        if (app.is_2d()) {
            app.draw.arrow_2d({cur.x, cur.z}, {tgt.x, tgt.z}, col, 0.04f, 0.35f);
        } else {
            app.draw.arrow_3d(cur, tgt, col, 0.35f);
        }
    }
};

} // namespace

int main(int argc, char** argv) {
    viz::App app(viz::AppDesc{}.with_title("Day 6: Obscured Airfield (Viz Cloth + Orientation)").with_size(1440, 860));
    app.camera_3d().distance = 22.0f;
    app.camera_3d().pitch = 0.72f;
    app.camera_2d().view_height = 20.0f;

    AirfieldVisualizer sim;
    std::string loaded_path;
    bool has_file = false;

    const std::string candidate_path = (argc > 1) ? std::string(argv[1]) : std::string("input.txt");
    std::string file_text;
    if (read_file_text(candidate_path, file_text)) {
        PuzzleSpec ps;
        ps.label = candidate_path;
        ps.raw_input = std::move(file_text);
        sim.load_spec(std::move(ps));
        loaded_path = candidate_path;
        has_file = true;
    } else {
        sim.load_spec(make_synthetic_part2_spec());
    }

    for (; app.step();) {
        if (!viz::ui::want_capture_keyboard()) {
            if (app.window().key_pressed(viz::Key::R)) {
                sim.reset_simulation();
            }
            if (app.window().key_pressed(viz::Key::M)) {
                app.set_2d(!app.is_2d());
            }
            if (app.window().key_pressed(viz::Key::C)) {
                app.reset_camera();
                app.camera_3d().distance = 22.0f;
                app.camera_3d().pitch = 0.72f;
                app.camera_2d().view_height = 20.0f;
            }
        }

        sim.update(app.dt());
        sim.render(app);
        sim.draw_ui(app, loaded_path, has_file);
    }

    return 0;
}