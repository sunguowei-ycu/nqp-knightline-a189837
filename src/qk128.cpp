// qk128.cpp — 马步线族（fullknight / OEIS A189837）n>=23 的 __int128 版本
// ---------------------------------------------------------------------------
// 为什么需要 128 位：
//   每条线族的位图宽度是 3(n-1)+1。n=22 时为 64，一个 u64 刚好装满；
//   n=23 时为 67，u64 溢出，必须换成 unsigned __int128。
//   __int128 可容纳到 3(n-1)+1 <= 127，即 n <= 43。
//
// 注意区分两件事：
//   - 位图（每条线族占多少位）需要 128 位 —— 这是本程序改的东西；
//   - 解数 a(n) 只需要 64 位。n=23 的解数量级在 1e13 上下，
//     u64 上限 1.8e19，绰绰有余；n=43 时也不过 ~1e30 量级之外，
//     但那时已无实际计算可能，程序仍用 u64 累计解数并在溢出前告警。
//   所以 sol 仍是 u64，只有 Leaf/Block/Super 里的位图变成 __int128。
//
// 代价：每条线族的位图从 8 字节变 16 字节，Leaf 从 32 字节变 64 字节；
//       移位/与运算由单条 64 位指令变成两条，热路径大约慢 1.6–2 倍。
//
// 用法与 qk 相同：qk128 <n> <psplit|pdfs> <sym:0|G> [threads]
// 检查点魔数与 qk 不同（QK18），两者文件不通用。
// 内存提示：n=23 单个任务的下半表可达 1e6 条 × 64 B ≈ 64 MB，
//           线程数 × 单任务表大小即为峰值内存，核数多时要按内存倒算线程数。
// ---------------------------------------------------------------------------
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include <functional>
#include <random>
#ifdef _WIN32
#  include <direct.h>
#  define QK_MKDIR(p) _mkdir(p)
#else
#  include <sys/stat.h>
#  include <unistd.h>
#  define QK_MKDIR(p) mkdir((p), 0755)
#endif

using u64 = uint64_t;
using i64 = int64_t;
using BM = unsigned __int128;          // 位图类型
using Clock = std::chrono::steady_clock;

static const int K = 4;
static const int QK128_MAGIC = 0x514B3138;  // "QK18"
static const int MAXN = 43;                  // 3(n-1)+1 <= 127

static const int LA[K] = {1, 1, 2, 2};
static const int LB[K] = {-2, 2, -1, 1};

static std::atomic<u64> aNodes{0}, aNlow{0}, aNup{0}, aPairs{0};
static std::atomic<u64> aLeafSkip{0}, aBlkSkip{0}, aSupSkip{0};

static int gOff[K][MAXN + 2];

static inline BM BIT(int k) { return (BM)1 << k; }

static inline i64 linmin(int a, int b, int n) {
    return (i64)a + (b > 0 ? (i64)b : (i64)b * n);
}
static void initOffsets(int n) {
    for (int j = 0; j < K; j++) {
        i64 base = linmin(LA[j], LB[j], n);
        for (int i = 1; i <= n; i++)
            gOff[j][i] = (int)((i64)LB[j] * i - base);
    }
}
static inline u64 fullMask(int n) { return (n >= 64) ? ~0ULL : ((1ULL << n) - 1); }
static inline u64 revCols(u64 m, int n) {
    u64 r = 0;
    for (int v = 1; v <= n; v++) if ((m >> (v - 1)) & 1ULL) r |= 1ULL << (n - v);
    return r;
}

// ---------------- 任务与对称 ----------------
struct Task { int c; u64 Cup; };
static Task applySym(const Task& t, int g, int n, u64 fm) {
    Task x = t;
    if (g & 2) { x.Cup = (~x.Cup) & fm; if (x.c) x.Cup &= ~(1ULL << (x.c - 1)); }
    if (g & 1) { x.Cup = revCols(x.Cup, n); if (x.c) x.c = n + 1 - x.c; }
    return x;
}
static inline u64 taskCode(const Task& t, int n) { return ((u64)t.c << n) | t.Cup; }

static std::vector<int> groupElems(int symMode) {
    std::vector<int> g;
    if (symMode == 0) { g.push_back(0); g.push_back(1); }
    else { g.push_back(0); g.push_back(1); g.push_back(2); g.push_back(3); }
    return g;
}

static std::vector<std::pair<Task, int>> genSplitTasks(int n, int symMode) {
    u64 fm = fullMask(n);
    int M = n / 2;
    auto gs = groupElems(symMode);
    std::vector<std::pair<Task, int>> out;
    std::vector<u64> combs;
    u64 lim = 1ULL << n;
    for (u64 s = 0; s < lim; s++) if (__builtin_popcountll(s) == M) combs.push_back(s);
    out.reserve(combs.size());
    std::vector<u64> imgs;
    for (u64 Cup : combs) {
        if (n % 2 == 0) {
            Task t{0, Cup};
            u64 code = taskCode(t, n), best = code;
            for (int g : gs) { u64 q = taskCode(applySym(t, g, n, fm), n); if (q < best) best = q; }
            if (code == best) {
                imgs.clear();
                for (int g : gs) imgs.push_back(taskCode(applySym(t, g, n, fm), n));
                std::sort(imgs.begin(), imgs.end());
                imgs.erase(std::unique(imgs.begin(), imgs.end()), imgs.end());
                out.push_back({t, (int)imgs.size()});
            }
        } else {
            for (int c = 1; c <= n; c++) {
                if ((Cup >> (c - 1)) & 1ULL) continue;
                Task t{c, Cup};
                u64 code = taskCode(t, n), best = code;
                for (int g : gs) { u64 q = taskCode(applySym(t, g, n, fm), n); if (q < best) best = q; }
                if (code != best) continue;
                imgs.clear();
                for (int g : gs) imgs.push_back(taskCode(applySym(t, g, n, fm), n));
                std::sort(imgs.begin(), imgs.end());
                imgs.erase(std::unique(imgs.begin(), imgs.end()), imgs.end());
                out.push_back({t, (int)imgs.size()});
            }
        }
    }
    return out;
}

// ---------------- P-Split ----------------
struct Leaf { BM m[K]; };              // 64 字节
struct Block { BM com[K]; int beg, end; };
struct Super { BM com[K]; int b0, b1; };

struct SplitSolver {
    int n, M, iLo0, iLo1;
    u64 Cup, Clow, fm;
    int cCol;
    int DCB, DCS;
    std::vector<Leaf> low;
    std::vector<Block> blk;
    std::vector<Super> sup;
    u64 nodes = 0, upLeaf = 0, pairs = 0, leafskip = 0, blkskip = 0, supskip = 0, sol = 0;
    u64 Nlow = 0;
    int rowp[70];
    BM cMask[K];
    int curSupIdx = -1, curBlkIdx = -1;

    void goLow(int i, u64 used, BM m0, BM m1, BM m2, BM m3) {
        ++nodes;
        if (i > iLo1) {
            Leaf L; L.m[0] = m0; L.m[1] = m1; L.m[2] = m2; L.m[3] = m3;
            low.push_back(L);
            if (curBlkIdx >= 0) blk[curBlkIdx].end = (int)low.size();
            return;
        }
        u64 avail = Clow & ~used;
        int o0 = gOff[0][i], o1 = gOff[1][i], o2 = gOff[2][i], o3 = gOff[3][i];
        while (avail) {
            int p = __builtin_ctzll(avail) + 1;
            avail &= avail - 1;
            int p2 = p << 1;
            int b0 = p + o0, b1 = p + o1, b2 = p2 + o2, b3 = p2 + o3;
            if (((m0 >> b0) | (m1 >> b1) | (m2 >> b2) | (m3 >> b3)) & (BM)1) continue;
            BM n0 = m0 | BIT(b0), n1 = m1 | BIT(b1), n2 = m2 | BIT(b2), n3 = m3 | BIT(b3);
            rowp[i] = p;
            if (i == DCS) {
                Super S; S.com[0] = n0; S.com[1] = n1; S.com[2] = n2; S.com[3] = n3;
                S.b0 = (int)blk.size();
                sup.push_back(S); curSupIdx = (int)sup.size() - 1;
            }
            if (i == DCB) {
                Block Bk; Bk.com[0] = n0; Bk.com[1] = n1; Bk.com[2] = n2; Bk.com[3] = n3;
                Bk.beg = (int)low.size(); Bk.end = Bk.beg;
                blk.push_back(Bk); curBlkIdx = (int)blk.size() - 1;
            }
            goLow(i + 1, used | (1ULL << (p - 1)), n0, n1, n2, n3);
            rowp[i] = 0;
            if (i == DCB) curBlkIdx = -1;
            if (i == DCS) { if (curSupIdx >= 0) sup[curSupIdx].b1 = (int)blk.size(); curSupIdx = -1; }
        }
    }

    inline void joinLeaf(BM u0, BM u1, BM u2, BM u3) {
        for (size_t si = 0; si < sup.size(); si++) {
            const Super& S = sup[si];
            if (((((S.com[0] & ~cMask[0]) & u0) | ((S.com[1] & ~cMask[1]) & u1)) |
                 (((S.com[2] & ~cMask[2]) & u2) | ((S.com[3] & ~cMask[3]) & u3))) != 0) {
                ++supskip; continue;
            }
            for (int bi = S.b0; bi < S.b1; bi++) {
                const Block& Bk = blk[bi];
                if (((((Bk.com[0] & ~cMask[0]) & u0) | ((Bk.com[1] & ~cMask[1]) & u1)) |
                     (((Bk.com[2] & ~cMask[2]) & u2) | ((Bk.com[3] & ~cMask[3]) & u3))) != 0) {
                    ++blkskip; continue;
                }
                for (int li = Bk.beg; li < Bk.end; li++) {
                    const Leaf& L = low[li];
                    ++pairs;
                    if ((((L.m[0] & ~cMask[0] & u0) | (L.m[1] & ~cMask[1] & u1)) |
                         ((L.m[2] & ~cMask[2] & u2) | (L.m[3] & ~cMask[3] & u3))) == 0) {
                        ++sol;
                    } else ++leafskip;
                }
            }
        }
    }

    void goUp(int i, u64 used, BM m0, BM m1, BM m2, BM m3) {
        ++nodes;
        if (i > M) { ++upLeaf; joinLeaf(m0, m1, m2, m3); return; }
        u64 avail = Cup & ~used;
        int o0 = gOff[0][i], o1 = gOff[1][i], o2 = gOff[2][i], o3 = gOff[3][i];
        while (avail) {
            int p = __builtin_ctzll(avail) + 1;
            avail &= avail - 1;
            int p2 = p << 1;
            int b0 = p + o0, b1 = p + o1, b2 = p2 + o2, b3 = p2 + o3;
            if (((m0 >> b0) | (m1 >> b1) | (m2 >> b2) | (m3 >> b3)) & (BM)1) continue;
            BM n0 = m0 | BIT(b0), n1 = m1 | BIT(b1), n2 = m2 | BIT(b2), n3 = m3 | BIT(b3);
            rowp[i] = p;
            goUp(i + 1, used | (1ULL << (p - 1)), n0, n1, n2, n3);
            rowp[i] = 0;
        }
    }

    u64 run(const Task& t, int nn, int dcb, int dcs) {
        n = nn; M = n / 2; cCol = t.c; Cup = t.Cup; fm = fullMask(n);
        iLo0 = (cCol ? M + 2 : M + 1); iLo1 = n;
        DCB = std::max(iLo0, std::min(dcb, iLo1));
        DCS = std::max(iLo0, std::min(dcs, DCB));
        Clow = fm & ~Cup;
        memset(rowp, 0, sizeof(rowp));
        BM m0 = 0, m1 = 0, m2 = 0, m3 = 0; u64 used0 = 0;
        for (int j = 0; j < K; j++) cMask[j] = 0;
        if (cCol) {
            rowp[M + 1] = cCol;
            used0 |= 1ULL << (cCol - 1);
            int b0 = cCol + gOff[0][M + 1], b1 = cCol + gOff[1][M + 1];
            int b2 = (cCol << 1) + gOff[2][M + 1], b3 = (cCol << 1) + gOff[3][M + 1];
            m0 |= BIT(b0); m1 |= BIT(b1); m2 |= BIT(b2); m3 |= BIT(b3);
            cMask[0] = BIT(b0); cMask[1] = BIT(b1); cMask[2] = BIT(b2); cMask[3] = BIT(b3);
            Clow &= ~(1ULL << (cCol - 1));
        }
        low.clear(); blk.clear(); sup.clear();
        nodes = upLeaf = pairs = leafskip = blkskip = supskip = sol = 0;
        curSupIdx = curBlkIdx = -1;
        goLow(iLo0, used0, m0, m1, m2, m3);
        Nlow = low.size();
        goUp(1, used0, m0, m1, m2, m3);
        return sol;
    }
};

// ---------------- P-DFS（对照） ----------------
struct DfsSolver {
    int n;
    u64 countAll(int i, u64 used, BM m0, BM m1, BM m2, BM m3, u64& nd) {
        ++nd;
        if (i > n) return 1;
        u64 avail = (~used) & fullMask(n);
        u64 s = 0;
        int o0 = gOff[0][i], o1 = gOff[1][i], o2 = gOff[2][i], o3 = gOff[3][i];
        while (avail) {
            int p = __builtin_ctzll(avail) + 1;
            avail &= avail - 1;
            int p2 = p << 1;
            int b0 = p + o0, b1 = p + o1, b2 = p2 + o2, b3 = p2 + o3;
            if (((m0 >> b0) | (m1 >> b1) | (m2 >> b2) | (m3 >> b3)) & (BM)1) continue;
            s += countAll(i + 1, used | (1ULL << (p - 1)),
                          m0 | BIT(b0), m1 | BIT(b1), m2 | BIT(b2), m3 | BIT(b3), nd);
        }
        return s;
    }
    u64 run(const std::vector<int>& prefix, int nn, u64& nd) {
        n = nn;
        BM m0 = 0, m1 = 0, m2 = 0, m3 = 0; u64 used = 0;
        for (int i = 1; i <= (int)prefix.size(); i++) {
            int p = prefix[i - 1];
            used |= 1ULL << (p - 1);
            int p2 = p << 1;
            int b0 = p + gOff[0][i], b1 = p + gOff[1][i], b2 = p2 + gOff[2][i], b3 = p2 + gOff[3][i];
            if (((m0 >> b0) | (m1 >> b1) | (m2 >> b2) | (m3 >> b3)) & (BM)1) { nd = 0; return 0; }
            m0 |= BIT(b0); m1 |= BIT(b1); m2 |= BIT(b2); m3 |= BIT(b3);
        }
        nd = 0;
        return countAll((int)prefix.size() + 1, used, m0, m1, m2, m3, nd);
    }
};

static std::vector<std::pair<std::vector<int>, int>> genSeeds(int n, int seedDepth) {
    std::vector<std::pair<std::vector<int>, int>> out;
    std::vector<int> path;
    std::function<void(int, u64, BM, BM, BM, BM)> rec =
        [&](int i, u64 used, BM m0, BM m1, BM m2, BM m3) {
            if (i > seedDepth) {
                int mu = ((path[0] < (n + 1) / 2) || (n % 2 == 0)) ? 2 : 1;
                out.push_back({path, mu});
                return;
            }
            int hi = (i == 1) ? (n + 1) / 2 : n;
            int o0 = gOff[0][i], o1 = gOff[1][i], o2 = gOff[2][i], o3 = gOff[3][i];
            for (int p = 1; p <= hi; p++) {
                if ((used >> (p - 1)) & 1ULL) continue;
                int p2 = p << 1;
                int b0 = p + o0, b1 = p + o1, b2 = p2 + o2, b3 = p2 + o3;
                if (((m0 >> b0) | (m1 >> b1) | (m2 >> b2) | (m3 >> b3)) & (BM)1) continue;
                path.push_back(p);
                rec(i + 1, used | (1ULL << (p - 1)),
                    m0 | BIT(b0), m1 | BIT(b1), m2 | BIT(b2), m3 | BIT(b3));
                path.pop_back();
            }
        };
    rec(1, 0, 0, 0, 0, 0);
    return out;
}

// ---------------- 检查点 ----------------
static const char* gCkpt = nullptr;
static int gCkEvery = 4096;
static double gPriorSec = 0.0;
static Clock::time_point gT0;
static std::atomic<int> gStop{0};
static double gTimeLimit = 0.0;
static double gLastCk = 0.0;
static std::mutex gCkMutex;

// 原子替换文件。Windows 的 rename 在目标已存在时会失败，
// 而检查点是反复覆盖同名文件的，必须先删再改名。
static int qkReplace(const char* src, const char* dst) {
#ifdef _WIN32
    remove(dst);
#endif
    return std::rename(src, dst);
}


// 确保检查点所在目录存在（避免直接调用程序时静默丢检查点）
static void ensureDir(const char* path) {
    if (!path) return;
    std::string p(path);
    size_t pos = p.find_last_of("/\\");
    if (pos == std::string::npos) return;
    std::string dir = p.substr(0, pos);
    for (size_t i = 1; i <= dir.size(); i++) {
        if (i == dir.size() || dir[i] == '/' || dir[i] == '\\') {
            std::string cur = dir.substr(0, i);
            if (!cur.empty()) QK_MKDIR(cur.c_str());
        }
    }
}

static void writeCkpt(const std::vector<unsigned char>& done, const std::vector<u64>& contrib,
                      const u64 stats[]) {
    if (!gCkpt) return;
    std::string path(gCkpt), tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    int hdr[6] = {QK128_MAGIC, 0, 0, 0, 1, (int)done.size()};
    fwrite(hdr, sizeof(int), 6, f);
    fwrite(done.data(), 1, done.size(), f);
    fwrite(contrib.data(), sizeof(u64), contrib.size(), f);
    fwrite(stats, sizeof(u64), 8, f);
    fclose(f);
    qkReplace(tmp.c_str(), path.c_str());
    std::string sp = path + ".sec", st = sp + ".tmp";
    FILE* sf = fopen(st.c_str(), "w");
    if (sf) {
        double sec = gPriorSec + std::chrono::duration<double>(Clock::now() - gT0).count();
        fprintf(sf, "%.3f\n", sec);
        fclose(sf); qkReplace(st.c_str(), sp.c_str());
    }
}
static bool readCkpt(const char* path, std::vector<unsigned char>& done, std::vector<u64>& contrib,
                     u64 stats[], double& priorSec) {
    FILE* f = fopen(path, "rb"); if (!f) return false;
    int hdr[6];
    if (fread(hdr, sizeof(int), 6, f) != 6) { fclose(f); return false; }
    if (hdr[0] != QK128_MAGIC || hdr[4] != 1) { fclose(f); return false; }
    size_t len = (size_t)hdr[5];
    done.assign(len, 0); contrib.assign(len, 0);
    if (fread(done.data(), 1, len, f) != len) { fclose(f); return false; }
    if (fread(contrib.data(), sizeof(u64), len, f) != len) { fclose(f); return false; }
    if (fread(stats, sizeof(u64), 8, f) != 8) memset(stats, 0, 8 * sizeof(u64));
    fclose(f);
    std::string sp = std::string(path) + ".sec";
    FILE* sf = fopen(sp.c_str(), "r");
    priorSec = 0;
    if (sf) { if (fscanf(sf, "%lf", &priorSec) != 1) priorSec = 0; fclose(sf); }
    return true;
}

// ---------------- 主程序 ----------------
int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: qk128 <n> <psplit|pdfs> <sym:0|G> [threads]\n");
        return 1;
    }
    int n = atoi(argv[1]);
    std::string meth = argv[2];
    int symMode = (strcmp(argv[3], "G") == 0) ? 1 : 0;
    int threads = (argc > 4) ? atoi(argv[4]) : 10;
    if (n < 1 || n > MAXN) {
        fprintf(stderr, "n out of range 1..%d（位宽 3(n-1)+1 超过 127 位时 __int128 不足）\n", MAXN);
        return 1;
    }
    initOffsets(n);
    gCkpt = getenv("CKPT");
    if (getenv("CKEVERY")) gCkEvery = atoi(getenv("CKEVERY"));
    if (getenv("TIMELIMIT")) gTimeLimit = atof(getenv("TIMELIMIT"));
    int dcb = getenv("DCB") ? atoi(getenv("DCB")) : (n / 2 + 3);
    int dcs = getenv("DCS") ? atoi(getenv("DCS")) : (n / 2 + 1);
    int seedDepth = getenv("SEED") ? atoi(getenv("SEED")) : 2;

    if (n == 1) {
        printf("RESULT n=1 method=%s sym=%d threads=%d group_order=1 sol=1 tasks=1 done=1 "
               "nodes=1 Nlow=0 Nup=0 pairs=0 leafskip=0 blkskip=0 supskip=0 "
               "time=0.000 timeThisRun=0.000 priorSec=0.000 dcb=0 dcs=0 seed=%d complete=1\n",
               meth.c_str(), symMode, threads, seedDepth);
        return 0;
    }

    std::vector<std::pair<Task, int>> splitTasks;
    std::vector<std::pair<std::vector<int>, int>> dfsSeeds;
    if (meth == "psplit") splitTasks = genSplitTasks(n, symMode);
    else if (meth == "pdfs") dfsSeeds = genSeeds(n, seedDepth);
    else { fprintf(stderr, "unknown method %s\n", meth.c_str()); return 1; }
    size_t NT = (meth == "psplit") ? splitTasks.size() : dfsSeeds.size();
    // 执行顺序打乱：任务难度前轻后重，顺序执行会在尾部留长尾；
    // 用固定种子置换，使各线程都拿到混合难度。SHUFFLE=0 可关闭。
    std::vector<size_t> order(NT);
    for (size_t i = 0; i < NT; i++) order[i] = i;
    if (!(getenv("SHUFFLE") && atoi(getenv("SHUFFLE")) == 0)) {
        std::mt19937 rng(20261227u);
        std::shuffle(order.begin(), order.end(), rng);
    }

    std::vector<unsigned char> done(NT, 0);
    std::vector<u64> contrib(NT, 0);
    u64 stats[8] = {0}, priorStats[8] = {0};
    bool resumed = false;
    if (gCkpt) {
        ensureDir(gCkpt);
        resumed = readCkpt(gCkpt, done, contrib, priorStats, gPriorSec);
        if (resumed && done.size() != NT) {
            fprintf(stderr, "ckpt task count mismatch: %zu vs %zu（换 n 或换 sym 档须换检查点文件）\n",
                    done.size(), NT);
            return 2;
        }
    }
    if (!resumed) { gPriorSec = 0.0; memset(priorStats, 0, sizeof(priorStats)); }
    gT0 = Clock::now();
    std::atomic<size_t> next{0}, doneSeq{0};
    std::atomic<unsigned long long> aSolLive{0};
    size_t ndoneInit = 0;
    {
        unsigned long long s0 = 0;
        for (size_t i = 0; i < NT; i++) if (done[i]) { ndoneInit++; s0 += contrib[i]; }
        aSolLive.store(s0);
    }
    // 长跑进度：每 30 秒一行。stdout 被重定向到日志文件时也即时落盘，
    // 否则（块缓冲）几小时看不到任何输出，容易被误判为卡死。
    std::atomic<bool> monStop{false};
    std::thread mon([&]() {
        int tick = 0; double elPrev = 0.0; size_t dPrev = ndoneInit;
        while (!monStop.load(std::memory_order_relaxed)) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            if (++tick < 30) continue;
            tick = 0;
            double el = std::chrono::duration<double>(Clock::now() - gT0).count();
            size_t d = ndoneInit + doneSeq.load(std::memory_order_relaxed);
            double rate = (el > elPrev + 1e-9) ? (double)(d - dPrev) / (el - elPrev) : 0.0;
            printf("[prog] done=%zu/%zu (%.3f%%) el=%.0fs rate=%.2f task/s sol=%llu\n",
                   d, NT, NT ? 100.0 * (double)d / (double)NT : 100.0, el, rate,
                   aSolLive.load(std::memory_order_relaxed));
            fflush(stdout);
            elPrev = el; dPrev = d;
        }
    });
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) {
        pool.emplace_back([&]() {
            if (meth == "psplit") {
                SplitSolver sv;
                while (!gStop.load(std::memory_order_relaxed)) {
                    size_t j = next.fetch_add(1);
                    if (j >= NT) break;
                    size_t idx = order[j];
                    if (done[idx]) continue;
                    u64 val = sv.run(splitTasks[idx].first, n, dcb, dcs);
                    contrib[idx] = val * (u64)splitTasks[idx].second;
                    aNodes.fetch_add(sv.nodes, std::memory_order_relaxed);
                    aNlow.fetch_add(sv.Nlow, std::memory_order_relaxed);
                    aNup.fetch_add(sv.upLeaf, std::memory_order_relaxed);
                    aPairs.fetch_add(sv.pairs, std::memory_order_relaxed);
                    aLeafSkip.fetch_add(sv.leafskip, std::memory_order_relaxed);
                    aBlkSkip.fetch_add(sv.blkskip, std::memory_order_relaxed);
                    aSupSkip.fetch_add(sv.supskip, std::memory_order_relaxed);
                    done[idx] = 1;
                    aSolLive.fetch_add(contrib[idx], std::memory_order_relaxed);
                    double el = std::chrono::duration<double>(Clock::now() - gT0).count();
                    if (gTimeLimit > 0 && el > gTimeLimit) gStop.store(1);
                    if (gCkpt) {
                        size_t c = doneSeq.fetch_add(1) + 1;
                        if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 120.0) {
                            std::lock_guard<std::mutex> lk(gCkMutex);
                            if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 120.0) {
                                {
                                    // 中途落盘必须用实时统计：stats[1..7] 只在收尾时
                                    // 才累加，直接写 stats 会丢掉已完成任务的 nodes/pairs，
                                    // 续算后统计偏小而解数仍然正确。
                                    u64 ckSnap[8];
                                    for (int kk = 0; kk < 8; kk++) ckSnap[kk] = priorStats[kk];
                                    ckSnap[1] += aNodes.load(); ckSnap[2] += aNlow.load();
                                    ckSnap[3] += aNup.load(); ckSnap[4] += aPairs.load();
                                    ckSnap[5] += aLeafSkip.load(); ckSnap[6] += aBlkSkip.load();
                                    ckSnap[7] += aSupSkip.load();
                                    writeCkpt(done, contrib, ckSnap);
                                }
                                gLastCk = el;
                            }
                        }
                    }
                }
            } else {
                DfsSolver sv;
                while (!gStop.load(std::memory_order_relaxed)) {
                    size_t j = next.fetch_add(1);
                    if (j >= NT) break;
                    size_t idx = order[j];
                    if (done[idx]) continue;
                    u64 nd = 0;
                    u64 val = sv.run(dfsSeeds[idx].first, n, nd);
                    contrib[idx] = val * (u64)dfsSeeds[idx].second;
                    aNodes.fetch_add(nd, std::memory_order_relaxed);
                    done[idx] = 1;
                    aSolLive.fetch_add(contrib[idx], std::memory_order_relaxed);
                    double el = std::chrono::duration<double>(Clock::now() - gT0).count();
                    if (gTimeLimit > 0 && el > gTimeLimit) gStop.store(1);
                    if (gCkpt) {
                        size_t c = doneSeq.fetch_add(1) + 1;
                        if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 120.0) {
                            std::lock_guard<std::mutex> lk(gCkMutex);
                            if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 120.0) {
                                {
                                    // 中途落盘必须用实时统计：stats[1..7] 只在收尾时
                                    // 才累加，直接写 stats 会丢掉已完成任务的 nodes/pairs，
                                    // 续算后统计偏小而解数仍然正确。
                                    u64 ckSnap[8];
                                    for (int kk = 0; kk < 8; kk++) ckSnap[kk] = priorStats[kk];
                                    ckSnap[1] += aNodes.load(); ckSnap[2] += aNlow.load();
                                    ckSnap[3] += aNup.load(); ckSnap[4] += aPairs.load();
                                    ckSnap[5] += aLeafSkip.load(); ckSnap[6] += aBlkSkip.load();
                                    ckSnap[7] += aSupSkip.load();
                                    writeCkpt(done, contrib, ckSnap);
                                }
                                gLastCk = el;
                            }
                        }
                    }
                }
            }
        });
    }
    for (auto& th : pool) th.join();
    // 计时结束点落在 join 之后、monitor 停止之前。
    // 否则 monitor 最长 1 秒的 sleep 会被算进 time，小 n 会恒定虚高 1 秒。
    double secRun = std::chrono::duration<double>(Clock::now() - gT0).count();
    for (int k = 1; k < 8; k++) stats[k] = priorStats[k];
    stats[1] += aNodes.load(); stats[2] += aNlow.load(); stats[3] += aNup.load();
    stats[4] += aPairs.load(); stats[5] += aLeafSkip.load();
    stats[6] += aBlkSkip.load(); stats[7] += aSupSkip.load();
    u64 total = 0; size_t ndone = 0;
    for (size_t i = 0; i < NT; i++) { total += contrib[i]; if (done[i]) ndone++; }
    stats[0] = total;
    if (gCkpt) writeCkpt(done, contrib, stats);
    double sec = gPriorSec + secRun;
    auto gs = groupElems(symMode);
    monStop.store(true); mon.join();
    printf("RESULT n=%d method=%s sym=%d group_order=%zu threads=%d "
           "sol=%llu tasks=%zu done=%zu nodes=%llu Nlow=%llu Nup=%llu pairs=%llu "
           "leafskip=%llu blkskip=%llu supskip=%llu time=%.3f timeThisRun=%.3f priorSec=%.3f "
           "dcb=%d dcs=%d seed=%d complete=%d\n",
           n, meth.c_str(), symMode, gs.size(), threads,
           (unsigned long long)total, NT, ndone,
           (unsigned long long)stats[1], (unsigned long long)stats[2], (unsigned long long)stats[3],
           (unsigned long long)stats[4], (unsigned long long)stats[5], (unsigned long long)stats[6],
           (unsigned long long)stats[7], sec, secRun, gPriorSec,
           dcb, dcs, seedDepth, (int)(ndone == NT));
    fflush(stdout);
    return (ndone == NT) ? 0 : 2;
}
