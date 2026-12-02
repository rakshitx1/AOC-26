#include "solution.hpp"

// Implement the puzzle solutions here.
long long part1(const string& input) {
    stringstream ss(input);
    char c;

    enum wayPoint {
        r, o, y, g, b, v
    };

    wayPoint currentWayPoint = wayPoint::r;

    long long dist = 0;

    while (ss >> c) {
        wayPoint cP;

        switch (c) {
            case 'r': cP = r; break;
            case 'o': cP = o; break;
            case 'y': cP = y; break;
            case 'g': cP = g; break;
            case 'b': cP = b; break;
            case 'v': cP = v; break;
            default: continue;
        }

        if (cP == currentWayPoint) {
            dist += 6;
            // cout << "c: " << c << ", dist: " << dist << endl;
            continue;
        }
        if (cP > currentWayPoint) {
            dist += cP - currentWayPoint;
            // cout << "c: " << c << ", dist: " << dist << endl;
        } else {
            dist += 6 + (cP - currentWayPoint);
            // cout << "c: " << c << ", dist: " << dist << endl;
        }

        currentWayPoint = cP;
    }
    return dist;
}

long long part2(const string& input) {
    // stringstream ss(input);

    // unordered_map<char, long> freq;

    // char c;

    // while (ss >> c) {
    //     freq[c]++;
    // }

    // long long sum = 0;

    // sum += freq['r'] * 6;
    // sum += freq['v'] * 6 - 1;
    // sum += freq['b'] * 6 - 1;
    // sum += freq['g'] * 6 - 1;
    // sum += freq['y'] * 6 - 1;
    // sum += freq['o'] * 6 - 1;

    // return sum;

    // input length - 1 cuz my vscode adds a new line at the end of the input file
    return (input.length() - 1) * 6 - 1;
}
