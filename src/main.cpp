#include <curl/curl.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static size_t write_cb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    auto *out = static_cast<std::string *>(userdata);
    const size_t bytes = size * nmemb;
    out->append(ptr, bytes);
    return bytes;
}

static std::string trim(const std::string &s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return "";
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

static std::string html_unescape(std::string s) {
    const std::vector<std::pair<std::string, std::string>> entities = {
        {"&lt;", "<"},  {"&gt;", ">"},   {"&amp;", "&"}, {"&quot;", "\""},
        {"&#39;", "'"}, {"&apos;", "'"}, {"&nbsp;", " "}};
    for (const auto &e : entities) {
        std::size_t p = 0;
        while ((p = s.find(e.first, p)) != std::string::npos) {
            s.replace(p, e.first.size(), e.second);
            p += e.second.size();
        }
    }
    return s;
}

static std::string strip_tags(const std::string &html) {
    std::string out;
    bool in_tag = false;
    for (char c : html) {
        if (c == '<') {
            in_tag = true;
            continue;
        }
        if (c == '>') {
            in_tag = false;
            out += ' ';
            continue;
        }
        if (!in_tag)
            out += c;
    }
    out = html_unescape(out);
    std::regex spaces("[ \\t]+");
    out = std::regex_replace(out, spaces, " ");
    std::regex blank_lines("\\n[ \\t]*\\n[ \\t]*\\n+");
    out = std::regex_replace(out, blank_lines, "\n\n");
    return trim(out);
}

static std::string html_to_markdown(const std::string &html) {
    std::string s = html;
    s = std::regex_replace(s, std::regex("<h2[^>]*>"), "\n## ");
    s = std::regex_replace(s, std::regex("</h2>"), "\n\n");
    s = std::regex_replace(s, std::regex("<p[^>]*>"), "\n\n");
    s = std::regex_replace(s, std::regex("</p>"), "\n");
    s = std::regex_replace(s, std::regex("<li[^>]*>"), "\n- ");
    s = std::regex_replace(s, std::regex("</li>"), "");
    s = std::regex_replace(s, std::regex("<em>"), "*");
    s = std::regex_replace(s, std::regex("</em>"), "*");
    s = std::regex_replace(s, std::regex("<code>"), "`");
    s = std::regex_replace(s, std::regex("</code>"), "`");
    s = std::regex_replace(s, std::regex("<pre[^>]*>"), "\n\n```text\n");
    s = std::regex_replace(s, std::regex("</pre>"), "\n```\n");
    return strip_tags(s);
}

static std::string shell_quote(const std::string &s) {
#ifdef _WIN32
    std::string q = "\"";
    for (char c : s) {
        if (c == '"')
            q += '\\';
        q += c;
    }
    return q + "\"";
#else
    std::string q = "'";
    for (char c : s) {
        if (c == '\'')
            q += "'\\''";
        else
            q += c;
    }
    return q + "'";
#endif
}

static std::string day_name(int day) {
    std::ostringstream os;
    os << "day";
    if (day < 10)
        os << '0';
    os << day;
    return os.str();
}

static fs::path day_dir(int day) { return fs::path("days") / day_name(day); }

static bool valid_day(int day) {
    if (day < 1 || day > 25) {
        std::cerr << "Day must be between 1 and 25.\n";
        return false;
    }
    return true;
}

static std::string read_file(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    if (!f)
        return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static bool write_file(const fs::path &p, const std::string &data) {
    if (!p.parent_path().empty())
        fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    if (!f)
        return false;
    f << data;
    return static_cast<bool>(f);
}

static std::string request(const std::string &url, const std::string &cookie) {
    CURL *curl = curl_easy_init();
    if (!curl)
        throw std::runtime_error("Could not initialize libcurl.");

    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(
        curl, CURLOPT_USERAGENT,
        "aoc-cpp17-personal-cli/1.1 (respectful Advent of Code client)");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

    struct curl_slist *headers = nullptr;
    if (!cookie.empty()) {
        const std::string header = "Cookie: session=" + cookie;
        headers = curl_slist_append(headers, header.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    }

    const CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    if (headers)
        curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK)
        throw std::runtime_error("HTTP request failed: " +
                                 std::string(curl_easy_strerror(rc)));
    if (status < 200 || status >= 400)
        throw std::runtime_error("HTTP status " + std::to_string(status));
    return response;
}

static std::string session_cookie() {
    std::istringstream lines(read_file("aoc.conf"));
    std::string line;
    while (std::getline(lines, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#')
            continue;

        const auto separator = line.find('=');
        if (separator == std::string::npos ||
            trim(line.substr(0, separator)) != "AOC_SESSION")
            continue;

        std::string value = trim(line.substr(separator + 1));
        if (!value.empty() && (value.front() == '"' || value.front() == '\'')) {
            const char quote = value.front();
            if (value.size() < 2 || value.back() != quote)
                throw std::runtime_error(
                    "AOC_SESSION in aoc.conf has unmatched quotes.");
            value = value.substr(1, value.size() - 2);
        } else {
            const auto comment = value.find('#');
            if (comment != std::string::npos)
                value = trim(value.substr(0, comment));
        }

        if (value.empty())
            throw std::runtime_error("Set AOC_SESSION in aoc.conf to your "
                                     "Advent of Code session cookie.");
        return value;
    }

    throw std::runtime_error(
        "Set AOC_SESSION in aoc.conf to your Advent of Code session cookie.");
}

static int configured_year() {
    const std::string cfg = read_file("aoc.conf");
    std::smatch m;
    if (std::regex_search(cfg, m, std::regex("year\\s*=\\s*([0-9]{4})")))
        return std::stoi(m[1]);
    return 2026;
}

static const std::string shared_header = R"HEADER(#pragma once

// Common standard-library headers for all Advent of Code solutions.
#include <algorithm>
#include <array>
#include <bitset>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <queue>
#include <regex>
#include <set>
#include <sstream>
#include <stack>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace std;
)HEADER";

static const std::string shared_runner = R"RUNNER(#include "solution.hpp"

long long part1(const string& input);
long long part2(const string& input);

int main(int argc, char** argv) {
    string input((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
    const string part = argc > 1 ? argv[1] : "both";
    if (part == "1" || part == "both") cout << "PART1=" << part1(input) << '\n';
    if (part == "2" || part == "both") cout << "PART2=" << part2(input) << '\n';
    return 0;
}
)RUNNER";

static void ensure_shared_files() {
    fs::create_directories("src");
    const fs::path header = fs::path("src") / "solution.hpp";
    if (!fs::exists(header) && !write_file(header, shared_header))
        throw std::runtime_error("Could not create src/solution.hpp.");
    const fs::path runner = fs::path("src") / "aoc_runner.cpp";
    if (!fs::exists(runner) && !write_file(runner, shared_runner))
        throw std::runtime_error("Could not create src/aoc_runner.cpp.");
}

struct RemoveOnExit {
    std::vector<fs::path> paths;
    explicit RemoveOnExit(const fs::path &p) { paths.push_back(p); }
    void add(const fs::path &p) { paths.push_back(p); }
    ~RemoveOnExit() {
        for (const auto &p : paths) {
            std::error_code ec;
            fs::remove(p, ec);
        }
    }
};

static void help() {
    std::cout << R"HELP(Advent of Code C++17 CLI

Usage:
  aoc init
  aoc new DAY [-ex]
  aoc fetch DAY [-ex]
  aoc run DAY [-ex] [--part 1|2]
  aoc test DAY -ex
  aoc submit DAY PART

Examples:
  aoc new 1
  aoc new 1 -ex
  aoc fetch 1
  aoc fetch 1 -ex
  aoc run 1
  aoc run 1 -ex --part 2
  aoc test 1 -ex
  aoc submit 1 2

Shared files: src/solution.hpp and src/aoc_runner.cpp
-ex enables separate example.txt and example_answers.txt files.
fetch always refreshes puzzle.md and input.txt; raw HTML is not saved.
)HELP";
}

static void init_project() {
    fs::create_directories("days");
    ensure_shared_files();
    if (!fs::exists("aoc.conf"))
        write_file("aoc.conf", "year = 2026\ncompiler = clang++\nstandard = "
                               "c++17\nAOC_SESSION = \"\"\n");
    std::cout << "Workspace initialized. Set AOC_SESSION in aoc.conf before "
                 "using fetch/submit.\n";
}

static void generate_day(int day, bool with_example) {
    if (!valid_day(day))
        return;
    ensure_shared_files();

    const fs::path dir = day_dir(day);
    fs::create_directories(dir);

    if (!fs::exists(dir / "solution.cpp")) {
        write_file(dir / "solution.cpp", R"SOLUTION(#include "solution.hpp"

// Implement the puzzle solutions here.
long long part1(const string& input) {
    stringstream ss(input);
    return 0;
}

long long part2(const string& input) {
    (void)input;
    return 0;
}
)SOLUTION");
    }

    // Examples are opt-in: `aoc new DAY -ex`.
    if (with_example) {
        if (!fs::exists(dir / "example.txt"))
            write_file(dir / "example.txt", "");
        if (!fs::exists(dir / "example_answers.txt"))
            write_file(
                dir / "example_answers.txt",
                "# Enter sample answers from the puzzle:\npart1=\npart2=\n");
    }

    std::cout << "Generated " << dir.string();
    if (with_example)
        std::cout << " (example files enabled)";
    std::cout << "\n";
}

static void fetch_day(int day, bool with_example) {
    if (!valid_day(day))
        return;
    ensure_shared_files();

    const int year = configured_year();
    const fs::path dir = day_dir(day);
    fs::create_directories(dir);
    generate_day(day, with_example);

    const std::string cookie = session_cookie();
    const std::string base = "https://adventofcode.com/" +
                             std::to_string(year) + "/day/" +
                             std::to_string(day);

    std::cout << "Downloading puzzle page...\n";
    const std::string page = request(base, cookie);

    // Always refresh puzzle.md, including when fetching again for Part 2.
    std::regex article_re("<article[^>]*class=[\"'][^\"']*day-desc[^\"']*[\"']["
                          "^>]*>([\\s\\S]*?)</article>");
    const auto begin =
        std::sregex_iterator(page.begin(), page.end(), article_re);
    const auto end = std::sregex_iterator();

    std::string markdown;
    for (auto it = begin; it != end; ++it)
        markdown += html_to_markdown((*it)[1].str()) + "\n\n---\n\n";
    if (markdown.empty())
        markdown = html_to_markdown(page);

    if (!write_file(dir / "puzzle.md", markdown))
        throw std::runtime_error("Could not write puzzle.md.");

    if (with_example) {
        std::regex code_re(
            "<pre[^>]*>\\s*<code[^>]*>([\\s\\S]*?)</code>\\s*</pre>");
        std::smatch sample;
        if (std::regex_search(page, sample, code_re)) {
            write_file(dir / "example.txt", html_unescape(sample[1].str()));
            std::cout << "Extracted first code block to example.txt; verify it "
                         "is the sample input.\n";
        } else {
            std::cout << "No code sample found; create example.txt manually.\n";
        }
        if (!fs::exists(dir / "example_answers.txt"))
            write_file(dir / "example_answers.txt",
                       "# Enter sample answers:\npart1=\npart2=\n");
    }

    const std::string input = request(base + "/input", cookie);
    if (!write_file(dir / "input.txt", input))
        throw std::runtime_error("Could not write input.txt.");

    std::cout << "Updated puzzle.md and input.txt in " << dir.string() << ".\n";
}

static fs::path compile_day(int day) {
    ensure_shared_files();

    const fs::path dir = day_dir(day);
    const fs::path source = dir / "solution.cpp";
    const fs::path runner = fs::path("src") / "aoc_runner.cpp";
    const fs::path header = fs::path("src") / "solution.hpp";
    const fs::path build_dir = fs::path("build") / day_name(day);
    const fs::path binary = build_dir / "solution_bin";

    if (!fs::exists(source))
        throw std::runtime_error("Day template not found. Run: aoc new " +
                                 std::to_string(day));
    if (!fs::exists(header))
        throw std::runtime_error("Shared header src/solution.hpp is missing.");

    fs::create_directories(build_dir);

    // Reuse the existing executable unless one of its source files changed.
    bool needs_build = !fs::exists(binary);
    if (!needs_build) {
        const auto binary_time = fs::last_write_time(binary);
        needs_build = fs::last_write_time(source) > binary_time ||
                      fs::last_write_time(runner) > binary_time ||
                      fs::last_write_time(header) > binary_time;
    }

    if (!needs_build)
        return binary;

    const fs::path temporary_binary = build_dir / "solution_bin.tmp";
    const std::string cmd = "clang++ -std=c++17 -O3 -Wall -Wextra -pedantic " +
                            shell_quote(source.string()) + " " +
                            shell_quote(runner.string()) + " -Isrc -o " +
                            shell_quote(temporary_binary.string());
    const int rc = std::system(cmd.c_str());
    if (rc != 0) {
        std::error_code ec;
        fs::remove(temporary_binary, ec);
        throw std::runtime_error("Compilation failed.");
    }

    std::error_code ec;
    fs::rename(temporary_binary, binary, ec);
    if (ec) {
        fs::remove(binary, ec);
        ec.clear();
        fs::rename(temporary_binary, binary, ec);
        if (ec)
            throw std::runtime_error(
                "Could not move compiled executable into build directory: " +
                ec.message());
    }

    return binary;
}

static std::string run_binary(const fs::path &binary, const fs::path &input,
                              const std::string &part,
                              const fs::path &output = {}) {
    if (!fs::exists(input))
        throw std::runtime_error("Input file not found: " + input.string());

    const std::string cmd =
        shell_quote(binary.string()) + " " + shell_quote(part) + " < " +
        shell_quote(input.string()) +
        (output.empty() ? "" : " > " + shell_quote(output.string()));
    const int rc = std::system(cmd.c_str());
    if (rc != 0)
        throw std::runtime_error("Solution process failed.");
    return output.empty() ? "" : read_file(output);
}

static std::map<std::string, std::string> expected_answers(const fs::path &p) {
    std::map<std::string, std::string> result;
    std::istringstream in(read_file(p));
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#')
            continue;
        const auto eq = line.find('=');
        if (eq != std::string::npos)
            result[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return result;
}

static std::string answer_from_output(const std::string &output,
                                      const std::string &key) {
    std::istringstream in(output);
    std::string line;
    const std::string prefix = key + "=";
    while (std::getline(in, line))
        if (line.rfind(prefix, 0) == 0)
            return trim(line.substr(prefix.size()));
    return "";
}

static void test_day(int day, bool with_example) {
    if (!valid_day(day))
        return;
    if (!with_example)
        throw std::runtime_error("Example testing is opt-in. Run: aoc test " +
                                 std::to_string(day) + " -ex");

    const fs::path dir = day_dir(day);
    const auto expected = expected_answers(dir / "example_answers.txt");
    if (expected.empty())
        throw std::runtime_error("No expected answers configured. Edit " +
                                 (dir / "example_answers.txt").string());

    const fs::path binary = compile_day(day);
    const fs::path temp_output = dir / "test_output.tmp";
    RemoveOnExit cleanup(temp_output);

    int passed = 0;
    int failed = 0;
    for (const auto &item : expected) {
        const std::string part = item.first == "part1"   ? "1"
                                 : item.first == "part2" ? "2"
                                                         : "";
        if (part.empty() || item.second.empty())
            continue;

        const std::string output =
            run_binary(binary, dir / "example.txt", part, temp_output);
        const std::string actual = answer_from_output(
            output, item.first == "part1" ? "PART1" : "PART2");

        if (actual == item.second) {
            std::cout << "[PASS] " << item.first << "\n";
            ++passed;
        } else {
            std::cout << "[FAIL] " << item.first << " expected=" << item.second
                      << " actual=" << (actual.empty() ? "<no output>" : actual)
                      << "\n";
            ++failed;
        }
    }

    std::cout << passed << " passed, " << failed << " failed.\n";
    if (failed)
        throw std::runtime_error("One or more example tests failed.");
}

static std::string submit_answer(int year, int day, int part,
                                 const std::string &answer,
                                 const std::string &cookie) {
    CURL *c = curl_easy_init();
    if (!c)
        throw std::runtime_error("Could not initialize libcurl.");

    char *escaped =
        curl_easy_escape(c, answer.c_str(), static_cast<int>(answer.size()));
    if (!escaped) {
        curl_easy_cleanup(c);
        throw std::runtime_error("Could not URL-encode answer.");
    }

    const std::string body =
        "level=" + std::to_string(part) + "&answer=" + escaped;
    curl_free(escaped);

    std::string response;
    const std::string url = "https://adventofcode.com/" + std::to_string(year) +
                            "/day/" + std::to_string(day) + "/answer";
    const std::string cookie_header = "Cookie: session=" + cookie;
    struct curl_slist *headers = nullptr;
    headers = curl_slist_append(headers, cookie_header.c_str());

    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_POST, 1L);
    curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "aoc-cpp17-personal-cli/1.1");
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);

    const CURLcode rc = curl_easy_perform(c);
    long status = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(c);

    if (rc != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(rc));
    if (status < 200 || status >= 400)
        throw std::runtime_error("Submission HTTP status " +
                                 std::to_string(status));
    return response;
}

static void submit_day(int day, int part) {
    if (!valid_day(day))
        return;
    if (part != 1 && part != 2)
        throw std::runtime_error("Part must be 1 or 2.");

    const int year = configured_year();
    const fs::path dir = day_dir(day);
    const fs::path binary = compile_day(day);
    const fs::path temp_output = dir / "submit_output.tmp";
    RemoveOnExit cleanup(temp_output);

    const std::string output = run_binary(binary, dir / "input.txt",
                                          std::to_string(part), temp_output);
    const std::string key = part == 1 ? "PART1" : "PART2";
    const std::string answer = answer_from_output(output, key);
    if (answer.empty())
        throw std::runtime_error("Could not read solution output.");

    std::cout << "Day " << day << " Part " << part << " answer: " << answer
              << "\n";
    std::cout << "Submit this answer to Advent of Code? [Y/n] ";
    std::string confirm;
    std::getline(std::cin, confirm);
    if (!confirm.empty() && confirm != "y" && confirm != "Y") {
        std::cout << "Submission cancelled.\n";
        return;
    }

    const std::string response =
        submit_answer(year, day, part, answer, session_cookie());
    if (response.find("That's the right answer") != std::string::npos)
        std::cout << "CORRECT: answer accepted.\n";
    else if (response.find("That's not the right answer") != std::string::npos)
        std::cout << "INCORRECT: answer rejected.\n";
    else if (response.find("You don't seem to be solving the right level") !=
             std::string::npos)
        std::cout << "LEVEL LOCKED: solve the previous part first.\n";
    else if (response.find("You gave an answer too recently") !=
             std::string::npos)
        std::cout << "RATE LIMITED: wait before submitting again.\n";
    else if (response.find("Did you already complete it") != std::string::npos)
        std::cout << "ALREADY COMPLETED: this part appears to be solved.\n";
    else
        std::cout << "Unrecognized AoC response. Inspect the response on the "
                     "site; no automatic retry was made.\n";
}

int main(int argc, char **argv) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    try {
        if (argc < 2) {
            help();
            curl_global_cleanup();
            return 0;
        }

        const std::string command = argv[1];
        if (command == "help" || command == "--help" || command == "-h") {
            help();
        } else if (command == "init") {
            init_project();
        } else if (command == "new" && argc >= 3) {
            bool with_example = false;
            for (int i = 3; i < argc; ++i) {
                if (std::string(argv[i]) == "-ex")
                    with_example = true;
                else
                    throw std::runtime_error("Unknown option: " +
                                             std::string(argv[i]));
            }
            generate_day(std::stoi(argv[2]), with_example);
        } else if (command == "fetch" && argc >= 3) {
            bool with_example = false;
            for (int i = 3; i < argc; ++i) {
                if (std::string(argv[i]) == "-ex")
                    with_example = true;
                else
                    throw std::runtime_error("Unknown option: " +
                                             std::string(argv[i]));
            }
            fetch_day(std::stoi(argv[2]), with_example);
        } else if (command == "test" && argc >= 3) {
            bool with_example = false;
            for (int i = 3; i < argc; ++i) {
                if (std::string(argv[i]) == "-ex")
                    with_example = true;
                else
                    throw std::runtime_error("Unknown option: " +
                                             std::string(argv[i]));
            }
            test_day(std::stoi(argv[2]), with_example);
        } else if (command == "submit" && argc >= 4) {
            submit_day(std::stoi(argv[2]), std::stoi(argv[3]));
        } else if (command == "run" && argc >= 3) {
            const int day = std::stoi(argv[2]);
            if (!valid_day(day))
                throw std::runtime_error("Invalid day.");

            std::string part = "both";
            bool use_example = false;
            for (int i = 3; i < argc; ++i) {
                const std::string arg = argv[i];
                if (arg == "-ex")
                    use_example = true;
                else if (arg == "--part" && i + 1 < argc)
                    part = argv[++i];
                else if (arg == "--input" && i + 1 < argc) {
                    const std::string input = argv[++i];
                    if (input == "example")
                        use_example = true;
                    else if (input == "personal")
                        use_example = false;
                    else
                        throw std::runtime_error(
                            "--input must be personal or example.");
                } else {
                    throw std::runtime_error("Unknown or incomplete option: " +
                                             arg);
                }
            }

            if (part != "1" && part != "2" && part != "both")
                throw std::runtime_error("--part must be 1, 2, or both.");

            const fs::path binary = compile_day(day);
            const fs::path input_path =
                day_dir(day) / (use_example ? "example.txt" : "input.txt");
            run_binary(binary, input_path, part);
        } else {
            help();
            throw std::runtime_error("Invalid command or missing arguments.");
        }
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << "\n";
        curl_global_cleanup();
        return 1;
    }

    curl_global_cleanup();
    return 0;
}
