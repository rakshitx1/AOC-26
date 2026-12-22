#include <viz/smt.hpp>

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <queue>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

struct Rule {
    enum class Kind { At, Offset, Between };

    Kind kind{};
    std::string target;
    std::string a;
    std::string b;
    std::int64_t x = 0;
    std::int64_t y = 0;
};

struct Solution {
    bool found = false;
    bool unique = false;
    bool used_reals = false;
    std::size_t component_nodes = 0;
    std::size_t component_rules = 0;
    double x = 0.0;
    double y = 0.0;
    viz::smt::Status status = viz::smt::Status::Unknown;
    std::string message;
};

const char* status_name(viz::smt::Status st) {
    switch (st) {
    case viz::smt::Status::Sat:
        return "Sat";
    case viz::smt::Status::Unsat:
        return "Unsat";
    case viz::smt::Status::Unknown:
        return "Unknown";
    case viz::smt::Status::Error:
        return "Error";
    }
    return "Unknown";
}

std::pair<std::int64_t, std::int64_t> parse_pair(const std::string& token) {
    const std::size_t comma = token.find(',');
    if (comma == std::string::npos) {
        throw std::runtime_error("Invalid coordinate pair: " + token);
    }
    const std::int64_t x = std::stoll(token.substr(0, comma));
    const std::int64_t y = std::stoll(token.substr(comma + 1));
    return {x, y};
}

std::vector<Rule> parse_rules(const std::string& input) {
    std::vector<Rule> rules;
    std::istringstream lines(input);
    std::string line;

    while (std::getline(lines, line)) {
        std::istringstream ls(line);
        std::vector<std::string> tok;
        std::string w;
        while (ls >> w) {
            tok.push_back(w);
        }
        if (tok.empty()) {
            continue;
        }

        if (tok.size() == 4 && tok[1] == "is" && tok[2] == "at") {
            auto [x, y] = parse_pair(tok[3]);
            Rule r;
            r.kind = Rule::Kind::At;
            r.target = tok[0];
            r.x = x;
            r.y = y;
            rules.push_back(std::move(r));
        } else if (tok.size() == 5 && tok[1] == "is" && tok[3] == "from") {
            auto [dx, dy] = parse_pair(tok[2]);
            Rule r;
            r.kind = Rule::Kind::Offset;
            r.target = tok[0];
            r.x = dx;
            r.y = dy;
            r.a = tok[4];
            rules.push_back(std::move(r));
        } else if (tok.size() == 6 && tok[1] == "is" && tok[2] == "between" && tok[4] == "and") {
            Rule r;
            r.kind = Rule::Kind::Between;
            r.target = tok[0];
            r.a = tok[3];
            r.b = tok[5];
            rules.push_back(std::move(r));
        } else {
            throw std::runtime_error("Unrecognized instruction: " + line);
        }
    }

    return rules;
}

std::unordered_set<std::string> collect_component(const std::vector<Rule>& rules, const std::string& goal) {
    std::unordered_map<std::string, std::vector<std::string>> adj;
    for (const Rule& r : rules) {
        if (!r.a.empty()) {
            adj[r.target].push_back(r.a);
            adj[r.a].push_back(r.target);
        }
        if (!r.b.empty()) {
            adj[r.target].push_back(r.b);
            adj[r.b].push_back(r.target);
        }
    }

    std::unordered_set<std::string> visited;
    std::queue<std::string> q;
    visited.insert(goal);
    q.push(goal);

    while (!q.empty()) {
        const std::string cur = std::move(q.front());
        q.pop();
        auto it = adj.find(cur);
        if (it == adj.end()) {
            continue;
        }
        for (const std::string& nb : it->second) {
            if (visited.insert(nb).second) {
                q.push(nb);
            }
        }
    }
    return visited;
}

Solution solve_with_sort(const std::vector<Rule>& rules, const std::unordered_set<std::string>& comp, const std::string& goal, bool use_reals) {
    Solution sol;
    sol.used_reals = use_reals;
    sol.component_nodes = comp.size();

    viz::smt::Solver solver;
    std::unordered_map<std::string, std::pair<viz::smt::Expr, viz::smt::Expr>> vars;

    auto get_var = [&](const std::string& name) -> std::pair<viz::smt::Expr, viz::smt::Expr>& {
        auto it = vars.find(name);
        if (it != vars.end()) {
            return it->second;
        }
        auto vx = use_reals ? solver.real_var(name + "_x") : solver.int_var(name + "_x");
        auto vy = use_reals ? solver.real_var(name + "_y") : solver.int_var(name + "_y");
        auto [inserted, _] = vars.emplace(name, std::make_pair(std::move(vx), std::move(vy)));
        return inserted->second;
    };

    for (const Rule& r : rules) {
        if (comp.find(r.target) == comp.end()) {
            continue;
        }
        ++sol.component_rules;
        auto [tx, ty] = get_var(r.target);

        switch (r.kind) {
        case Rule::Kind::At:
            solver.add(tx == solver.int_val(r.x));
            solver.add(ty == solver.int_val(r.y));
            break;

        case Rule::Kind::Offset: {
            auto [ox, oy] = get_var(r.a);
            solver.add(tx == ox + solver.int_val(r.x));
            solver.add(ty == oy + solver.int_val(r.y));
            break;
        }

        case Rule::Kind::Between: {
            auto [ax, ay] = get_var(r.a);
            auto [bx, by] = get_var(r.b);
            solver.add(2 * tx == ax + bx);
            solver.add(2 * ty == ay + by);
            break;
        }
        }
    }

    sol.status = solver.solve();
    if (sol.status == viz::smt::Status::Error) {
        sol.message = "SMT error: " + solver.last_error();
        return sol;
    }
    if (sol.status != viz::smt::Status::Sat) {
        sol.message = std::string("Status=") + status_name(sol.status);
        return sol;
    }

    auto [gx, gy] = get_var(goal);
    if (use_reals) {
        sol.x = solver.get_real(gx);
        sol.y = solver.get_real(gy);
    } else {
        sol.x = static_cast<double>(solver.get_int(gx));
        sol.y = static_cast<double>(solver.get_int(gy));
    }
    sol.found = true;

    solver.push();
    if (use_reals) {
        solver.add(gx != solver.real_val(sol.x) || gy != solver.real_val(sol.y));
    } else {
        solver.add(gx != solver.int_val(static_cast<std::int64_t>(std::llround(sol.x))) ||
                   gy != solver.int_val(static_cast<std::int64_t>(std::llround(sol.y))));
    }
    sol.unique = (solver.solve() == viz::smt::Status::Unsat);
    solver.pop();

    return sol;
}

Solution solve_location(const std::vector<Rule>& rules, const std::string& goal) {
    bool mentioned = false;
    for (const Rule& r : rules) {
        if (r.target == goal || r.a == goal || r.b == goal) {
            mentioned = true;
            break;
        }
    }
    if (!mentioned) {
        Solution sol;
        sol.message = "Location '" + goal + "' not present in input.";
        return sol;
    }

    const std::unordered_set<std::string> comp = collect_component(rules, goal);

    // 1. Try exact Integer arithmetic
    Solution int_sol = solve_with_sort(rules, comp, goal, false);
    if (int_sol.found) {
        return int_sol;
    }

    // 2. Retry with Real arithmetic (handles .5 / fractional intermediate midpoints)
    Solution real_sol = solve_with_sort(rules, comp, goal, true);
    if (real_sol.found) {
        return real_sol;
    }

    // Diagnostics if still not Sat
    std::cerr << "[Debug '" << goal << "'] component_nodes=" << comp.size()
              << " component_rules=" << real_sol.component_rules
              << " int_status=" << status_name(int_sol.status)
              << " real_status=" << status_name(real_sol.status) << "\n";
    if (real_sol.component_rules <= 40) {
        for (const Rule& r : rules) {
            if (comp.find(r.target) == comp.end()) {
                continue;
            }
            if (r.kind == Rule::Kind::At) {
                std::cerr << "  " << r.target << " is at " << r.x << "," << r.y << "\n";
            } else if (r.kind == Rule::Kind::Offset) {
                std::cerr << "  " << r.target << " is " << r.x << "," << r.y << " from " << r.a << "\n";
            } else {
                std::cerr << "  " << r.target << " is between " << r.a << " and " << r.b << "\n";
            }
        }
    }

    return real_sol;
}

void print_solution(const char* label, const Solution& s) {
    if (!s.found) {
        std::cout << label << ": " << s.message << "\n";
        return;
    }
    auto print_num = [](double v) {
        const double rounded = std::round(v);
        if (std::abs(v - rounded) < 1e-9) {
            std::cout << static_cast<std::int64_t>(rounded);
        } else {
            std::cout << std::setprecision(15) << v;
        }
    };
    std::cout << label << ": ";
    print_num(s.x);
    std::cout << ",";
    print_num(s.y);
    std::cout << (s.unique ? " [unique]" : " [non-unique]")
              << (s.used_reals ? " (real)" : " (int)")
              << " [nodes=" << s.component_nodes << ", rules=" << s.component_rules << "]\n";
}

std::optional<std::string> read_file(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) {
        return std::nullopt;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

} // namespace

int main(int argc, char** argv) {
    const std::string example_input =
        "A is at 10606,13707\n"
        "B is +17,-161 from A\n"
        "C is -91,+60 from D\n"
        "E is at 10379,13888\n"
        "G is +0,-0 from H\n"
        "SHOVEL is between F and C\n"
        "F is at 9960,13817\n"
        "D is between E and B\n";

    std::string input;
    if (argc > 1) {
        auto file_data = read_file(argv[1]);
        if (!file_data) {
            std::cerr << "Failed to open file: " << argv[1] << "\n";
            return 1;
        }
        input = std::move(*file_data);
    } else if (auto default_file = read_file("input.txt")) {
        input = std::move(*default_file);
    } else {
        std::cout << "No input file provided; running built-in example.\n";
        input = example_input;
    }

    const std::vector<Rule> rules = parse_rules(input);
    print_solution("Part 1 (SHOVEL)", solve_location(rules, "SHOVEL"));
    print_solution("Part 2 (X)     ", solve_location(rules, "X"));
    return 0;
}