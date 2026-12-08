#include "solution.hpp"

enum class Type { ABSOLUTE, RELATIVE, BETWEEN };

struct Definition {
    Type type;

    long long x = 0, y = 0;
    long long dx = 0, dy = 0;

    string a, b;
};

struct Location {
    vector<Definition> definitions;
    optional<pair<long long, long long>> coordinates;
};

long long part1(const string &input) {
    regex absolute(R"((\w+) is at (-?\d+),(-?\d+))");
    regex relative(R"((\w+) is ([+-]?\d+),([+-]?\d+) from (\w+))");
    regex between(R"((\w+) is between (\w+) and (\w+))");

    unordered_map<string, Location> locations;

    // Parse input
    istringstream ss(input);
    string line;
    smatch match;

    while (getline(ss, line)) {
        Definition d{};

        if (regex_match(line, match, absolute)) {
            string name = match[1];

            d.type = Type::ABSOLUTE;
            d.x = stoll(match[2]);
            d.y = stoll(match[3]);

            locations[name].definitions.push_back(d);
        } else if (regex_match(line, match, relative)) {
            string name = match[1];

            d.type = Type::RELATIVE;
            d.dx = stoll(match[2]);
            d.dy = stoll(match[3]);
            d.a = match[4];

            locations[name].definitions.push_back(d);
        } else if (regex_match(line, match, between)) {
            string name = match[1];

            d.type = Type::BETWEEN;
            d.a = match[2];
            d.b = match[3];

            locations[name].definitions.push_back(d);
        }
    }

    // Resolve absolute locations
    queue<string> q;

    for (auto &[name, loc] : locations) {
        for (const auto &d : loc.definitions) {
            if (d.type == Type::ABSOLUTE) {
                pair<long long, long long> p = {d.x, d.y};

                if (loc.coordinates && *loc.coordinates != p) {
                    throw runtime_error("Conflicting definitions: " + name);
                }

                loc.coordinates = p;
            }
        }

        if (loc.coordinates) {
            q.push(name);
        }
    }

    // Build reverse dependency graph
    unordered_map<string, vector<string>> dependents;

    for (const auto &[name, loc] : locations) {
        for (const auto &d : loc.definitions) {
            if (d.type == Type::RELATIVE) {
                dependents[d.a].push_back(name);
            } else if (d.type == Type::BETWEEN) {
                dependents[d.a].push_back(name);
                dependents[d.b].push_back(name);
            }
        }
    }

    // Resolve locations using queue
    while (!q.empty()) {
        string resolvedName = q.front();
        q.pop();

        for (const string &name : dependents[resolvedName]) {
            Location &loc = locations[name];

            if (loc.coordinates)
                continue;

            bool ready = true;
            optional<pair<long long, long long>> result;

            for (const auto &d : loc.definitions) {
                pair<long long, long long> p;

                if (d.type == Type::ABSOLUTE) {
                    p = {d.x, d.y};
                } else if (d.type == Type::RELATIVE) {
                    if (!locations[d.a].coordinates) {
                        ready = false;
                        break;
                    }

                    auto [x, y] = *locations[d.a].coordinates;
                    p = {x + d.dx, y + d.dy};
                } else {
                    if (!locations[d.a].coordinates ||
                        !locations[d.b].coordinates) {
                        ready = false;
                        break;
                    }

                    auto [x1, y1] = *locations[d.a].coordinates;
                    auto [x2, y2] = *locations[d.b].coordinates;

                    if ((x1 + x2) % 2 != 0 || (y1 + y2) % 2 != 0)
                        throw runtime_error("Non-integral midpoint: " + name);

                    p = {(x1 + x2) / 2, (y1 + y2) / 2};
                }

                if (result && *result != p)
                    throw runtime_error("Conflicting definitions: " + name);

                result = p;
            }

            if (ready && result) {
                loc.coordinates = result;
                q.push(name);
            }
        }

        if (locations["SHOVEL"].coordinates)
            break;
    }

    if (!locations["SHOVEL"].coordinates)
        throw runtime_error("SHOVEL could not be resolved");

    auto [x, y] = *locations["SHOVEL"].coordinates;

    cout << x << "," << y << '\n';

    for (auto &[name, loc] : locations) {
        if (!loc.coordinates){
            cout << "Could not resolve " << name << '\n';
        }
    }

    return 0;
}

long long part2(const string &input) {
    (void)input;
    return 0;
}
