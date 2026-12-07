#include "solution.hpp"

// peg is common neighbour of direction and ref (that is not pos)
int updatePeg(int pos, int direction, int ref,
              const map<int, vector<int>> &graph) {
    for (int neighbour : graph.at(direction)) {
        if (neighbour == pos)
            continue;

        if (find(graph.at(ref).begin(), graph.at(ref).end(), neighbour) !=
            graph.at(ref).end()) {
            return neighbour;
        }
    }

    cerr << "Error: No common unvisited neighbour found for " << pos << ", "
         << direction << ", " << ref << endl;
    return -1;
}

// Implement the puzzle solutions here.
long long part1(const string &input) {
    stringstream ss(input);
    string line;

    map<int, vector<int>> graph;

    while (getline(ss, line)) {
        stringstream ls(line);

        string first, connected;
        getline(ls, first, '-');

        int num1 = stoi(first);

        while (getline(ls, connected, ',')) {
            int num2 = stoi(connected);

            // Connections are undirected
            graph[num1].push_back(num2);
            graph[num2].push_back(num1);
        }
    }

    // total number of nodes in the graph
    int totalNodes = graph.size();

    // sqrt of total nodes to determine the size of the grid
    int gridSize = static_cast<int>(sqrt(totalNodes));

    int move = (gridSize - 1) / 2;
    int corner1 = -1;

    // for each node in graph, check if it has 2 neighbors
    for (const auto &node : graph) {
        if (node.second.size() == 2) {
            corner1 = node.first;
            break;
        }
    }

    int pos = corner1;
    int direction = graph[pos][0];
    int ref = graph[pos][1];
    int peg, prev;
    // common neighbour of direction and ref
    // (that is not pos) is the peg
    peg = updatePeg(pos, direction, ref, graph);

    for (int i = 0; i < move; ++i) {
        prev = pos;
        pos = direction;
        ref = peg;
        for (int neighbour : graph[pos]) {
            if (neighbour != prev && neighbour != ref) {
                direction = neighbour;
                break;
            }
        }
        peg = updatePeg(pos, direction, ref, graph);
    }

    int ref1 = direction;
    int ref2 = prev;
    direction = ref;
    prev = -1;

    for (int i = 0; i < move; ++i) {
        prev = pos;
        pos = direction;

        // pos has 4 neighbours, one is prev, two will be ref1 and ref2, and the
        // last one is direction ref1 and ref2 will be neighbours of current
        // ref1 and ref2 respectively
        for (int neighbour : graph[pos]) {
            if (neighbour != prev) {
                if (find(graph.at(ref1).begin(), graph.at(ref1).end(),
                         neighbour) != graph.at(ref1).end()) {
                    ref1 = neighbour;
                } else if (find(graph.at(ref2).begin(), graph.at(ref2).end(),
                                neighbour) != graph.at(ref2).end()) {
                    ref2 = neighbour;
                } else {
                    direction = neighbour;
                }
            }
        }
    }

    return pos;
}

long long part2(const string &input) {
    stringstream ss(input);
    string line;

    map<int, vector<int>> graph;

    while (getline(ss, line)) {
        stringstream ls(line);

        string first, connected;
        getline(ls, first, '-');

        int num1 = stoi(first);

        while (getline(ls, connected, ',')) {
            int num2 = stoi(connected);

            // Connections are undirected
            graph[num1].push_back(num2);
            graph[num2].push_back(num1);
        }
    }

    const int size = graph.size();
    int side = static_cast<int>(sqrt(size));
    int len = side - 1;
    set<int> visited;
    vector<int> snake;

    // find corners of the grid, which are nodes with 2 neighbors
    vector<int> corners;
    for (const auto &node : graph) {
        if (node.second.size() == 2) {
            corners.push_back(node.first);
        }
    }

    int pos = corners[0];
    int direction = graph[pos][0];
    int ref = graph[pos][1];
    int peg, prev;
    // common neighbour of direction and ref
    // (that is not pos) is the peg
    peg = updatePeg(pos, direction, ref, graph);
    prev = -1;
    snake.push_back(pos);
    visited.insert(pos);

    for (int i = 0; i < len + 1; ++i) {
        if (i == len) {
            for (int j = 0; j < len; ++j) {
                // last row
                pos = direction;
                snake.push_back(pos);
                visited.insert(pos);
                // direction is the neighbor of pos that is not yet visited
                direction = -1;
                for (int neighbour : graph[pos]) {
                    if (visited.find(neighbour) == visited.end()) {
                        direction = neighbour;
                        break;
                    }
                }
            }
            break;
        }
        for (int j = 0; j < len - 1; ++j) {
            prev = pos;
            pos = direction;
            ref = peg;
            for (int neighbour : graph[pos]) {
                if (neighbour != prev && neighbour != ref) {
                    // check if neighbour is already visited
                    if (visited.find(neighbour) == visited.end()) {
                        direction = neighbour;
                        break;
                    }
                }
            }
            peg = updatePeg(pos, direction, ref, graph);

            if (peg == -1) {
                cerr << "Peg calculation failed at pos=" << pos
                     << ", direction=" << direction << ", ref=" << ref << endl;
                return -1;
            }
            snake.push_back(pos);
            visited.insert(pos);

            if (find(corners.begin(), corners.end(), pos) != corners.end()) {
                cerr << "Error: Snake reached a corner at position " << pos
                     << endl;
                return -1;
            }
        }
        // corner case: snake is 1 node away from a corner,
        // so need to set values for corner case
        snake.push_back(direction);
        visited.insert(direction);

        int temp_direction = direction;
        int temp_ref = ref;
        int temp_peg = peg;

        // now will turn
        pos = temp_peg;
        prev = temp_direction;
        direction = temp_ref;
        for (int neighbour : graph[pos]) {
            if (neighbour != prev && neighbour != direction) {
                ref = neighbour;
                break;
            }
        }
        for (int neighbour1 : graph[direction]) {
            for (int neighbour2 : graph[ref]) {
                if (neighbour1 == neighbour2 && neighbour1 != pos) {
                    peg = neighbour1;
                    break;
                }
            }
        }

        // now we are one above corner with all values set,
        // so we can continue the snake
        snake.push_back(pos);
        visited.insert(pos);
    }

    pair<int, int> one = {47, 30};
    pair<int, int> two = {29, 59};
    pair<int, int> three = {56, 35};
    int target = 2026;

    map<int, pair<int, int>> coordinates;

    // Assign relative coordinates based on the snake traversal.
    for (int i = 0; i < static_cast<int>(snake.size()); ++i) {
        int row = i / side;
        int col = i % side;

        if (row % 2 == 1) {
            col = side - 1 - col;
        }

        coordinates[snake[i]] = {col, row};
    }

    // Try all 8 possible orientations.
    bool found = false;

    for (int swap = 0; swap < 2 && !found; ++swap) {
        for (int flipX = 0; flipX < 2 && !found; ++flipX) {
            for (int flipY = 0; flipY < 2 && !found; ++flipY) {

                auto transform = [&](pair<int, int> p) {
                    int x = p.first;
                    int y = p.second;

                    if (swap) {
                        std::swap(x, y);
                    }

                    if (flipX) {
                        x = side - 1 - x;
                    }

                    if (flipY) {
                        y = side - 1 - y;
                    }

                    return make_pair(x, y);
                };

                pair<int, int> p1 = transform(coordinates[1]);
                pair<int, int> p2 = transform(coordinates[2]);
                pair<int, int> p3 = transform(coordinates[3]);

                // Translation required to match node 1.
                int dx = one.first - p1.first;
                int dy = one.second - p1.second;

                // Check whether nodes 2 and 3 match the same translation.
                if (p2.first + dx != two.first ||
                    p2.second + dy != two.second ||
                    p3.first + dx != three.first ||
                    p3.second + dy != three.second) {
                    continue;
                }

                // The orientation and translation are consistent.
                pair<int, int> result = transform(coordinates[target]);

                result.first += dx;
                result.second += dy;

                cout << "Orientation found!" << endl;
                cout << "PART2=" << result.first << "," << result.second
                     << endl;

                found = true;
            }
        }
    }

    if (!found) {
        cerr << "Error: No consistent coordinate transformation found." << endl;
        return -1;
    }
    return 0;
}
