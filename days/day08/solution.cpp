#include "solution.hpp"

// Implement the puzzle solutions here.
long long part1(const string &input) {
    stringstream ss(input);
    string line;

    string seed;
    int start = 0;
    int length = 0;

    while (getline(ss, line)) {
        size_t pos = line.find(':');
        if (pos == string::npos)
            continue;

        string key = line.substr(0, pos);
        string value = line.substr(pos + 1);

        // Remove leading whitespace
        value.erase(0, value.find_first_not_of(" \t"));

        if (key == "Seed") {
            seed = value;
        } else if (key == "Password start") {
            start = stoi(value);
        } else if (key == "Password length") {
            length = stoi(value);
        }
    }

    stack<char> subset;

    for (int i = 0; seed.length() < start + length; ++i) {
        for (int j = i; j <= 2 * i; ++j) {
            subset.push(seed[j]);
        }
        for (int j = 0; j <= i; ++j) {
            seed += subset.top();
            subset.pop();
        }
    }

    for (int i = start - 1; i < start - 1 + length; ++i) {
        cout << seed[i];
    }

    cout << endl;
    cout << seed << '\n';

    return 0;
}

char getChar(const string& seed, long long idx) {
    long long L = seed.length();

    while (idx >= L) {
        // Find the step containing idx
        long long lo = 1, hi = 2000000000LL;

        while (lo < hi) {
            long long mid = lo + (hi - lo) / 2;

            long long total = L + mid * (mid + 1) / 2;

            if (total > idx)
                hi = mid;
            else
                lo = mid + 1;
        }

        long long n = lo;

        // Length before this step
        long long prev = L + (n - 1) * n / 2;

        // Position within the appended block
        long long k = idx - prev;

        // Map back to the previous string
        idx = 2 * n - 2 - k;
    }

    return seed[idx];
}

long long part2(const string &input) {
    stringstream ss(input);
    string line, seed;
    long long start = 0, length = 0;

    while (getline(ss, line)) {
        size_t pos = line.find(':');
        if (pos == string::npos)
            continue;

        string key = line.substr(0, pos);
        string value = line.substr(pos + 1);

        value.erase(0, value.find_first_not_of(" \t"));

        if (key == "Seed")
            seed = value;
        else if (key == "Password start")
            start = stoll(value);
        else if (key == "Password length")
            length = stoll(value);
    }

    start += 100000000000000LL;

    for (long long i = 0; i < length; ++i)
        cout << getChar(seed, start - 1 + i);

    cout << '\n';

    return 0;
}
