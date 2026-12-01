#include "solution.hpp"

using namespace std;

long long part1(const string& input) {
    stringstream ss(input);

    unordered_map<int, int> freq;
    int num;

    // Count frequencies
    while (ss >> num) {
        freq[num]++;
    }

    // Convert map to vector
    vector<pair<int, int>> frequencies(freq.begin(), freq.end());

    // Sort by frequency (descending)
    sort(frequencies.begin(), frequencies.end(),
        [](const auto& a, const auto& b) {
            return a.second > b.second;
        });

    long long sum = 1;

    // Multiply top 3 numbers by their frequencies
    for (int i = 0; i < min(3, (int)frequencies.size()); i++) {
        sum *= frequencies[i].first;
    }

    return sum;
}

long long part2(const string& input) {
    stringstream ss(input);

    unordered_map<int, int> freq;
    int num;

    // Count frequencies
    while (ss >> num) {
        freq[num]++;
    }

    // Convert map to vector
    vector<pair<int, int>> frequencies(freq.begin(), freq.end());

    // Sort by frequency (descending)
    sort(frequencies.begin(), frequencies.end(),
        [](const auto& a, const auto& b) {
            return a.second > b.second;
        });

    long long sum = 1;

    // Multiply bottom 3 numbers by their frequencies
    for (int i = 0; i < min(3, (int)frequencies.size()); i++) {
        sum *= frequencies[frequencies.size() - 1 - i].first;
    }

    return sum;
}
