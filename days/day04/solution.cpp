
#include "solution.hpp"

long long part1(const string &input) {
    stringstream ss(input);
    string line;

    long long total = 0;

    while (getline(ss, line)) {
        if (line.empty())
            continue;

        int n = line.size();

        for (int p = 1; p <= n; ++p) {
            array<char, 256> pattern{};
            bool valid = true;

            for (int i = 0; i < n; ++i) {
                char c = line[i];

                if (c == '?')
                    continue;

                char &expected = pattern[i % p];

                if (expected == 0) {
                    expected = c;
                } else if (expected != c) {
                    valid = false;
                    break;
                }
            }

            if (valid) {
                total += p;
                break;
            }
        }
    }

    return total;
}

long long part2(const string &input) {
    size_t n = input.size() - count(input.begin(), input.end(), '\n') -
               count(input.begin(), input.end(), '\r');

    vector<char> arr;
    arr.reserve(n);

    for (char c : input) {
        if (c != '\n' && c != '\r') {
            arr.push_back(c);
        }
    }

    for (size_t i = 1; i <= n; ++i) {
        size_t x = n / i;
        bool valid = true;

        for (size_t j = 0; j < i; ++j) {
            char tracker = 'x';

            for (size_t k = 0; k < x; ++k) {
                if (j + k * i >= n) {
                    continue;
                }

                char c = arr[j + k * i];

                if (c == '?') {
                    continue;
                } else if (tracker == 'x') {
                    tracker = c;
                } else if (tracker != c) {
                    valid = false;
                    break;
                }
            }

            if (!valid) {
                break;
            }
        }

        if (valid) {
            return i;
        }
    }

    return 0;
}