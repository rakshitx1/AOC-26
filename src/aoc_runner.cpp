#include "solution.hpp"

long long part1(const string& input);
long long part2(const string& input);

int main(int argc, char** argv) {
    string input((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
    const string part = argc > 1 ? argv[1] : "both";
    if (part == "1" || part == "both") cout << "PART1=" << part1(input) << '\n';
    if (part == "2" || part == "both") cout << "PART2=" << part2(input) << '\n';
    return 0;
}
