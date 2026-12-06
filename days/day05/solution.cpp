#include "solution.hpp"

long a(long x) { return x * 10 + 9; }

long b(long x) { return x / 10; }

long c(long x) {
    long octal = 0;
    long place = 1;

    while (x > 0) {
        octal += (x % 8) * place;
        x /= 8;
        if (x > 0) {
            place *= 10;
        }
    }

    return octal;
}

long d(long x) {
    if (x == 0) {
        return 9;
    }

    long result = 0;
    long place = 1;

    while (x > 0) {
        long digit = x % 10;
        if (digit == 1) {
            result += 9 * place;
        } else {
            result += digit * place;
        }

        x /= 10;
        place *= 10;
    }
    return result;
}

long e(long x) { return x * 10 + 4; }

long f(long x) { return x / 3; }

long g(long x) { return x * 7; }

long h(long x) { return x * 9; }

long i(long x) {
    if (x == 0) {
        return 7;
    }

    long result = 0;
    long place = 1;

    while (x > 0) {
        long digit = x % 10;
        if (digit == 0) {
            result += 7 * place;
        } else {
            result += digit * place;
        }
        x /= 10;
        place *= 10;
    }
    return result;
}

// Implement the puzzle solutions here.
long long part1(const string &input) {
    (void)input;

    using Fn = long (*)(long);
    Fn funcs[] = {a, b, c, d, e, f, g, h, i};

    set<long> all = {0};
    set<long> next;

    for (int step = 0; step < 3; ++step) {
        next.clear();

        for (long x : all) {
            for (Fn func : funcs) {
                next.insert(func(x));
            }
        }

        all.insert(next.begin(), next.end());
    }

    long long sum = 0;

    for (long x : all) {
        sum += x;
    }

    return sum;
}

long long part2(const string &input) {
    (void)input;

    using Fn = long (*)(long);
    Fn funcs[] = {a, b, c, d, e, f, g, h, i};

    set<long> all = {0};
    set<long> next;
    bool valid = true;

    while (valid) {
        next.clear();

        for (long x : all) {
            for (Fn func : funcs) {
                long result = func(x);

                if (result <= 9999) {
                    next.insert(result);
                }
            }
        }

        size_t oldSize = all.size();

        all.insert(next.begin(), next.end());

        valid = (all.size() > oldSize);
    }

    long long sum = 0;

    for (long x : all) {
        sum += x;
    }

    return sum;
}
