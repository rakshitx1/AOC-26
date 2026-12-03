#include "solution.hpp"

// Implement the puzzle solutions here.
long long part1(const string& input) {
    const int N = 141;
    bitset<N> rows[N];

    stringstream ss(input);
    string line;

    for (int i = 0; i < N; i++) {
        getline(ss, line);

        for (int j = 0; j < N; j++) {
            rows[i][j] = (line[j] == '#');
        }
    }

    long long ans = 0;

    for (int i = 0; i < N; i++) {
        for (int j = i + 1; j < N; j++) {
            int d = j - i;

            bitset<N> common = rows[i] & rows[j];

            ans += (common & (common >> d)).count();
        }
    }

    return ans;
}

long long part2(const string& input) {
    const int N = 141;

    vector<pair<int, int>> points;

    stringstream ss(input);
    string line;

    for (int i = 0; i < N; i++) {
        getline(ss, line);

        for (int j = 0; j < N; j++) {
            if (line[j] == '#')
                points.push_back({i, j});
        }
    }

    long long ans = 0;
    int K = points.size();

    for (int i = 0; i < K; i++) {
        auto [x1, y1] = points[i];

        for (int j = i + 1; j < K; j++) {
            auto [x2, y2] = points[j];

            int dx = x2 - x1;
            int dy = y2 - y1;

            // Other two corners must have integer coordinates
            if ((x1 + x2 - dy) % 2 != 0)
                continue;

            int bx = (x1 + x2 - dy) / 2;
            int by = (y1 + y2 + dx) / 2;

            int cx = (x1 + x2 + dy) / 2;
            int cy = (y1 + y2 - dx) / 2;

            // Check bounds
            if (bx < 0 || bx >= N || by < 0 || by >= N ||
                cx < 0 || cx >= N || cy < 0 || cy >= N)
                continue;

            // Check other two corners
            if (input[bx * (N + 1) + by] == '#' &&
                input[cx * (N + 1) + cy] == '#') {
                ans++;
            }
        }
    }

    return ans / 2;
}
