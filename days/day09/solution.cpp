#include "solution.hpp"

#define size 140

enum class state { close, open, unknown };

#define caseL array<state, 4> { state::open, state::open, state::close, state::close }
#define caseF array<state, 4> { state::close, state::open, state::open, state::close }
#define case7 array<state, 4> { state::close, state::close, state::open, state::open }
#define caseJ array<state, 4> { state::open, state::close, state::close, state::open }
#define casePipe array<state, 4> { state::open, state::close, state::open, state::close }
#define caseDash array<state, 4> { state::close, state::open, state::close, state::open }
#define casePound array<state, 4> { state::close, state::close, state::close, state::close }
#define caseDot array<state, 4> { state::unknown, state::unknown, state::unknown, state::unknown }

struct box {
    array<state, 4> sides;

    // == operator for box
    bool operator==(const box &other) const { 
        return sides == other.sides;
    }
};

void setBox(box &b) {
    array<int, 3> counts{0, 0, 0};  // open, unknown, close
    for (const auto &s : b.sides) {
        if (s == state::open) {
            counts[0]++;
        } else if (s == state::close) {
            counts[2]++;
        } else {
            counts[1]++;
        }
    }

    if (counts[0] == 2) {
        for (auto &s : b.sides) {
            if (s == state::unknown) {
                s = state::close;
            }
        }
    } else if (counts[2] == 2) {
        for (auto &s : b.sides) {
            if (s == state::unknown) {
                s = state::open;
            }
        }
    } else if (counts[2] == 3) {
        for (auto &s : b.sides) {
            if (s != state::close) {
                s = state::close;
            }
        }
    }
}

// Implement the puzzle solutions here.
long long part1(const string &input) {
    stringstream ss(input);

    array<array<box, size>, size> boxes;

    string line;
    int j = 0;

    while (getline(ss, line)) {
        for (int i = 0; i < size; i++) {
            switch (line[i]) {
            case '#':
                boxes[j][i] = box{casePound};
                break;
            case '.':
                boxes[j][i] = box{caseDot};
                break;
            case '|':
                boxes[j][i] = box{casePipe};
                break;
            case '-':
                boxes[j][i] = box{caseDash};
                break;
            case 'F':
                boxes[j][i] = box{caseF};
                break;
            case '7':
                boxes[j][i] = box{case7};
                break;
            case 'L':
                boxes[j][i] = box{caseL};
                break;
            case 'J':
                boxes[j][i] = box{caseJ};
                break;
            default:
                break;
            }
        }
        j++;
    }

    if (boxes[0][0] == box{caseDot}) {
        boxes[0][0] = box{caseF};
    }

    if (boxes[size - 1][0] == box{caseDot}) {
        boxes[size - 1][0] = box{caseL};
    }

    if (boxes[0][size - 1] == box{caseDot}) {
        boxes[0][size - 1] = box{case7};
    }

    if (boxes[size - 1][size - 1] == box{caseDot}) {
        boxes[size - 1][size - 1] = box{caseJ};
    }

    for (int i = 0; i < size; i++) {
        for (int j = 0; j < size; j++) {
            // set boundary flags
            {
                if (i == 0) {
                    boxes[i][j].sides[0] = state::close;
                }
                if (i == size - 1) {
                    boxes[i][j].sides[2] = state::close;
                }
                if (j == 0) {
                    boxes[i][j].sides[3] = state::close;
                }
                if (j == size - 1) {
                    boxes[i][j].sides[1] = state::close;
                }
            }

            setBox(boxes[i][j]);
        }
    }

    for (int k = 0; k < 26; k++) {
        for (int i = 0; i < size; i++) {
            for (int j = 0; j < size; j++) {

                // Top neighbour
                if (i - 1 >= 0) {
                    if (boxes[i - 1][j].sides[2] == state::open) {
                        boxes[i][j].sides[0] = state::open;
                    }
                    if (boxes[i - 1][j].sides[2] == state::close) {
                        boxes[i][j].sides[0] = state::close;
                    }
                }

                // Right neighbour
                if (j + 1 < size) {
                    if (boxes[i][j + 1].sides[3] == state::open) {
                        boxes[i][j].sides[1] = state::open;
                    }
                    if (boxes[i][j + 1].sides[3] == state::close) {
                        boxes[i][j].sides[1] = state::close;
                    }
                }

                // Bottom neighbour
                if (i + 1 < size) {
                    if (boxes[i + 1][j].sides[0] == state::open) {
                        boxes[i][j].sides[2] = state::open;
                    }
                    if (boxes[i + 1][j].sides[0] == state::close) {
                        boxes[i][j].sides[2] = state::close;
                    }
                }

                // Left neighbour
                if (j - 1 >= 0) {
                    if (boxes[i][j - 1].sides[1] == state::open) {
                        boxes[i][j].sides[3] = state::open;
                    }
                    if (boxes[i][j - 1].sides[1] == state::close) {
                        boxes[i][j].sides[3] = state::close;
                    }
                }

                setBox(boxes[i][j]);
            }
        }
    }

    long long time = 0;

    for (int i = 0; i < size; i++) {
        for (int j = 0; j < size; j++) {
            if (boxes[i][j] == box{casePipe}) {
                time += 2 * (1 + i + j * 1000);
            }
            if (boxes[i][j] == box{caseDash}) {
                time += 3 * (1 + i + j * 1000);
            }
            if (boxes[i][j] == box{caseF}) {
                time += 5 * (1 + i + j * 1000);
            }
            if (boxes[i][j] == box{case7}) {
                time += 7 * (1 + i + j * 1000);
            }
            if (boxes[i][j] == box{caseL}) {
                time += 11 * (1 + i + j * 1000);
            }
            if (boxes[i][j] == box{caseJ}) {
                time += 13 * (1 + i + j * 1000);
            }
        }
    }

    return time;
}

long long part2(const string &input) {
    (void)input;
    return 0;
}
