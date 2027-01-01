// brute_gen.cpp — 通用线族+窗口暴力校验器（枚举全排列，无剪枝）
// 用法: brute_gen <prob> <n>
//   prob: semiq0 semiq1 semiq2 semiknight fullknight queens rangek1 rangek2 rangek3
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <numeric>

using u64 = uint64_t;
struct LineDef { int a, b; };
struct Prob { std::string name; std::vector<LineDef> lines; int w; };

static Prob getProb(const std::string& s) {
    Prob p; p.w = 0;
    if (s == "semiq0" || s == "semiq1" || s == "semiq2") {
        p.name = s; p.lines = {{1,-1}}; p.w = (s=="semiq1")?1:((s=="semiq2")?2:0);
    } else if (s == "semiknight") {
        p.name = s; p.lines = {{1,-2},{1,2}};
    } else if (s == "fullknight") {
        p.name = s; p.lines = {{1,-2},{1,2},{2,-1},{2,1}};
    } else if (s == "queens") {
        p.name = s; p.lines = {{1,-1},{1,1}};
    } else if (s == "rangek1" || s == "rangek2" || s == "rangek3") {
        p.name = s; p.lines = {{1,-1},{1,1}}; p.w = s.back() - '0';
    } else { fprintf(stderr, "unknown prob %s\n", s.c_str()); exit(1); }
    return p;
}

int n;
const Prob* GP;
long long cnt = 0;
std::vector<int> p;

static void check() {
    const int K = (int)GP->lines.size();
    const int w = GP->w;
    // 1-based perm pi[1..n] stored in p[0..n-1]
    for (int j = 0; j < K; j++) {
        int a = GP->lines[j].a, b = GP->lines[j].b;
        for (int i = 1; i <= n; i++)
            for (int k = i + 1; k <= n; k++)
                if (a * p[i-1] + b * i == a * p[k-1] + b * k) return;
    }
    for (int i = 1; i <= n; i++)
        for (int k = i + 1; k <= n && k - i <= w; k++)
            if (std::abs(p[k-1] - p[i-1]) <= w) return;
    cnt++;
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: brute_gen <prob> <n>\n"); return 1; }
    Prob pb = getProb(argv[1]); GP = &pb;
    n = atoi(argv[2]);
    if (n < 1 || n > 10) { fprintf(stderr, "n must be 1..10\n"); return 1; }
    p.resize(n); std::iota(p.begin(), p.end(), 1);
    do { check(); } while (std::next_permutation(p.begin(), p.end()));
    printf("%s\tn=%d\tbrute\tsol=%lld\n", pb.name.c_str(), n, cnt);
    return 0;
}
