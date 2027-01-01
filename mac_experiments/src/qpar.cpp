// qpar.cpp — 统一冲突规则 Q(L,w) 的行二分列互补并行存表框架 (P-Split)
//            与预放置并行回溯基线 (P-DFS)
// 用法: qpar <prob> <n> <psplit|pdfs> <sym:0|G> [threads]
// 环境变量: CKPT, CKEVERY(默认8192), TIMELIMIT(秒), DCB, DCS, SEED(P-DFS 种子行数)
// 输出: RESULT ... 单行（TSV 键值）
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include <functional>
#include <unordered_set>

using u64 = uint64_t;
using i64 = int64_t;
static std::atomic<u64> aNodes{0}, aNlow{0}, aNup{0}, aPairs{0};
static std::atomic<u64> aLeafSkip{0}, aBlkSkip{0}, aSupSkip{0};
using Clock = std::chrono::steady_clock;
static const int MAXK = 6;
static const int MAXW = 4;
static const int CKPT_MAGIC = 0x52414B43; // "RAKC"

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
    } else if (s == "queens" || s == "rangek1" || s == "rangek2" || s == "rangek3") {
        p.name = s; p.lines = {{1,-1},{1,1}};
        if (s.size() > 6) p.w = s.back() - '0';
    } else { fprintf(stderr, "unknown prob %s\n", s.c_str()); exit(1); }
    return p;
}
static inline i64 linmin(int a, int b, int n) {
    return (i64)a + (b > 0 ? (i64)b : (i64)b * n);
}
static inline int bitpos(int a, int b, int i, int p, int n) {
    return (int)((i64)a * p + (i64)b * i - linmin(a, b, n));
}
static inline u64 fullMask(int n) { return (n >= 64) ? ~0ULL : ((1ULL << n) - 1); }
static inline u64 revCols(u64 m, int n) {
    u64 r = 0;
    for (int v = 1; v <= n; v++) if ((m >> (v-1)) & 1ULL) r |= 1ULL << (n - v);
    return r;
}

// 对称群：列反射 RC 与行反射 RR 是否封闭（须 (a,-b) ∈ L）
static bool symAllowed(const Prob& pb, bool rc) {
    int sgn = rc ? -1 : 1; // RC: (a,b)->(-a,b)~(a,-b); RR: (a,b)->(a,-b)
    for (auto& L : pb.lines) {
        bool found = false;
        for (auto& M : pb.lines) if (M.a == L.a && M.b == sgn * L.b) { found = true; break; }
        if (!found) return false;
    }
    return true;
}
// 群元素编码: bit0=RC, bit1=RR, bit2=ROT(=RC∘RR)
static std::vector<int> groupElems(const Prob& pb, int symMode) {
    bool rc = symAllowed(pb, true), rr = symAllowed(pb, false);
    std::vector<int> g;
    if (symMode == 0) { // 严格结构档：仅首行半区镜像（RC 封闭才可用）
        g.push_back(0);
        if (rc) g.push_back(1);
    } else {            // 完全对称档：G4 或 2 阶旋转
        g.push_back(0);
        if (rc && rr) { g.push_back(1); g.push_back(2); g.push_back(3); }
        else g.push_back(3); // 180° 旋转恒封闭
    }
    return g;
}

// ---------------- 任务（列分解）与对称作用 ----------------
struct Task { int c; u64 Cup; }; // c=0 偶阶；奇阶 c∈[1,n]
static Task applySym(const Task& t, int g, int n, u64 fm) {
    Task x = t;
    if (g & 2) { // RR: 上下半交换
        x.Cup = (~x.Cup) & fm;
        if (x.c) x.Cup &= ~(1ULL << (x.c - 1));
    }
    if (g & 1) { // RC: 列反射
        x.Cup = revCols(x.Cup, n);
        if (x.c) x.c = n + 1 - x.c;
    }
    return x;
}
static inline u64 taskCode(const Task& t, int n) {
    return ((u64)t.c << n) | t.Cup;
}
static std::vector<std::pair<Task,int>> genSplitTasks(const Prob& pb, int n, int symMode) {
    u64 fm = fullMask(n);
    int M = n / 2;
    auto gs = groupElems(pb, symMode);
    std::vector<std::pair<Task,int>> out;
    // 枚举 popcount=M 的列集 Cup
    std::vector<u64> combs;
    u64 lim = 1ULL << n;
    for (u64 s = 0; s < lim; s++) if (__builtin_popcountll(s) == M) combs.push_back(s);
    for (u64 Cup : combs) {
        std::vector<int> cs;
        if (n % 2 == 0) cs.push_back(0);
        else for (int c = 1; c <= n; c++) if (!((Cup >> (c-1)) & 1ULL)) cs.push_back(c);
        for (int c : cs) {
            Task t{c, Cup};
            u64 code = taskCode(t, n);
            u64 best = code; int mu = 0;
            for (int g : gs) {
                u64 q = taskCode(applySym(t, g, n, fm), n);
                if (q < best) best = q;
            }
            // 轨道大小 = 不同像的个数
            std::vector<u64> imgs;
            for (int g : gs) imgs.push_back(taskCode(applySym(t, g, n, fm), n));
            std::sort(imgs.begin(), imgs.end());
            imgs.erase(std::unique(imgs.begin(), imgs.end()), imgs.end());
            mu = (int)imgs.size();
            if (code == best) out.push_back({t, mu});
        }
    }
    return out;
}

// ---------------- P-Split 单任务 ----------------
struct Leaf { u64 m[MAXK]; int bord[MAXW]; int brow[MAXW]; };
struct Block { u64 com[MAXK]; int beg, end; };
struct Super { u64 com[MAXK]; int b0=0, b1=0; };
struct SStats { u64 nodes=0, Nlow=0, Nup=0, pairs=0, leafskip=0, blkskip=0, supskip=0; };

struct TaskSolver {
    const Prob* pb; int n, K, w, M, dcRow, iLo0, iLo1;
    int A[MAXK], B[MAXK];
    u64 Cup, Clow, fm;
    int cCol; // 奇阶中心列，偶阶 0
    int DCB, DCS;
    std::vector<Leaf> low;
    std::vector<Block> blk;
    std::vector<Super> sup;
    u64 nodes = 0, upLeaf = 0, pairs = 0, leafskip = 0, blkskip = 0, supskip = 0;
    int rowp[70];
    u64 curSup[MAXK], curBlk[MAXK];
    int curSupIdx = -1, curBlkIdx = -1;

    inline bool winok(int i, int p, int i0) const {
        if (w == 0) return true;
        int lo = cCol ? (i0 - 1) : i0; // 奇阶下半首行须检查中心行 M+1
        for (int d = 1; d <= w; d++) {
            int r = i - d;
            if (r < lo) break;
            int pr = rowp[r];
            if (pr && std::abs(p - pr) <= w) return false;
        }
        return true;
    }
    // 记录下半前 w 行的列号与行号
    void fillBord(Leaf& L) const {
        for (int t = 0; t < w; t++) { L.bord[t] = 0; L.brow[t] = 0; }
        if (w == 0) return;
        for (int t = 0; t < w; t++) {
            int r = iLo0 + t;
            if (r <= iLo1) { L.bord[t] = rowp[r]; L.brow[t] = r; }
        }
    }
    void goLow(int i, u64 used, u64 m[]) {
        ++nodes;
        if (i > iLo1) {
            Leaf L;
            for (int j = 0; j < K; j++) L.m[j] = m[j];
            for (int j = K; j < MAXK; j++) L.m[j] = 0;
            fillBord(L);
            low.push_back(L);
            if (curBlkIdx >= 0) blk[curBlkIdx].end = (int)low.size();
            return;
        }
        u64 avail = Clow & ~used;
        while (avail) {
            int p = __builtin_ctzll(avail) + 1;
            avail &= avail - 1;
            if (!winok(i, p, iLo0)) continue;
            int bp[MAXK]; bool bad = false;
            for (int j = 0; j < K; j++) {
                bp[j] = bitpos(A[j], B[j], i, p, n);
                if ((m[j] >> bp[j]) & 1ULL) { bad = true; break; }
            }
            if (bad) continue;
            u64 nm[MAXK];
            for (int j = 0; j < K; j++) nm[j] = m[j] | (1ULL << bp[j]);
            rowp[i] = p;
            // 超块入口（DCS）
            if (i == DCS) {
                Super S; for (int j = 0; j < MAXK; j++) { S.com[j] = j<K?nm[j]:0; curSup[j]=S.com[j]; }
                S.b0 = (int)blk.size();
                sup.push_back(S); curSupIdx = (int)sup.size() - 1;
            }
            // 块入口（DCB）
            if (i == DCB) {
                Block Bk; for (int j = 0; j < MAXK; j++) { Bk.com[j] = j<K?nm[j]:0; curBlk[j]=Bk.com[j]; }
                Bk.beg = (int)low.size(); Bk.end = Bk.beg;
                blk.push_back(Bk); curBlkIdx = (int)blk.size() - 1;
            }
            goLow(i + 1, used | (1ULL << (p-1)), nm);
            rowp[i] = 0;
            if (i == DCB) curBlkIdx = -1;
            if (i == DCS) {
                if (curSupIdx >= 0) sup[curSupIdx].b1 = (int)blk.size();
                curSupIdx = -1;
            }
        }
    }
    // 上半叶与下半表拼接
    u64 cMask[MAXK]; // 奇阶中心行位：上下半共同继承，须从跨半冲突判定中剔除
    inline void joinLeaf(const u64 um[]) {
        u64 upKey[MAXK];
        for (int j = 0; j < K; j++) upKey[j] = um[j] & ~cMask[j];
        // 超块级预筛
        for (const Super& S : sup) {
            bool skip = false;
            for (int j = 0; j < K; j++) if ((S.com[j] & ~cMask[j]) & upKey[j]) { skip = true; break; }
            if (skip) { ++supskip; continue; }
            for (int bi = S.b0; bi < S.b1; bi++) {
                const Block& Bk = blk[bi];
                skip = false;
                for (int j = 0; j < K; j++) if ((Bk.com[j] & ~cMask[j]) & upKey[j]) { skip = true; break; }
                if (skip) { ++blkskip; continue; }
                for (int li = Bk.beg; li < Bk.end; li++) {
                    const Leaf& L = low[li];
                    ++pairs;
                    bool bad = false;
                    for (int j = 0; j < K; j++) if ((L.m[j] & ~cMask[j]) & upKey[j]) { bad = true; break; }
                    if (bad) { ++leafskip; continue; }
                    // 跨半窗口（含奇阶中心行隔开的近邻对）
                    if (w) {
                        for (int a = 0; a < w; a++) {
                            int pa = upBord[a], ra = upBrow[a];
                            if (!pa) continue;
                            for (int b = 0; b < w; b++) {
                                int pbv = L.bord[b], rb = L.brow[b];
                                if (!pbv) continue;
                                if (std::abs(rb - ra) <= w && std::abs(pa - pbv) <= w) { bad = true; break; }
                            }
                            if (bad) break;
                        }
                    }
                    if (!bad) ++sol;
                }
            }
        }
    }
    u64 sol = 0;
    int upBord[MAXW], upBrow[MAXW];
    void goUp(int i, u64 used, u64 m[]) {
        ++nodes;
        if (i > M) {
            ++upLeaf;
            // 上半叶与奇阶中心行的窗口检查（中心行在下方）
            if (cCol && w) {
                for (int d = 1; d <= w; d++) {
                    int pr = rowp[M + 1 - d];
                    if (pr && std::abs(pr - cCol) <= w) return;
                }
            }
            if (w) {
                for (int t = 0; t < w; t++) { upBord[t] = 0; upBrow[t] = 0; }
                for (int t = 0; t < w; t++) {
                    int r = M - t;
                    if (r >= 1) { upBord[t] = rowp[r]; upBrow[t] = r; }
                }
            }
            joinLeaf(m);
            return;
        }
        u64 avail = Cup & ~used;
        while (avail) {
            int p = __builtin_ctzll(avail) + 1;
            avail &= avail - 1;
            if (!winok(i, p, 1)) continue;
            int bp[MAXK]; bool bad = false;
            for (int j = 0; j < K; j++) {
                bp[j] = bitpos(A[j], B[j], i, p, n);
                if ((m[j] >> bp[j]) & 1ULL) { bad = true; break; }
            }
            if (bad) continue;
            u64 nm[MAXK];
            for (int j = 0; j < K; j++) nm[j] = m[j] | (1ULL << bp[j]);
            rowp[i] = p;
            goUp(i + 1, used | (1ULL << (p-1)), nm);
            rowp[i] = 0;
        }
    }
    u64 run(const Task& t, const Prob& p, int nn, int dcb, int dcs) {
        pb = &p; n = nn; K = (int)p.lines.size(); w = p.w;
        M = n / 2; cCol = t.c; Cup = t.Cup; fm = fullMask(n);
        iLo0 = (cCol ? M + 2 : M + 1); iLo1 = n;
        // DCB/DCS 为绝对行号，裁剪到下半行区间 [iLo0, iLo1]
        DCB = std::max(iLo0, std::min(dcb, iLo1));
        DCS = std::max(iLo0, std::min(dcs, DCB));
        for (int j = 0; j < K; j++) { A[j] = p.lines[j].a; B[j] = p.lines[j].b; }
        Clow = fm & ~Cup;
        memset(rowp, 0, sizeof(rowp));
        u64 m0[MAXK], used0 = 0;
        for (int j = 0; j < K; j++) { m0[j] = 0; cMask[j] = 0; }
        if (cCol) {
            rowp[M+1] = cCol;
            used0 |= 1ULL << (cCol - 1);
            for (int j = 0; j < K; j++) {
                cMask[j] = 1ULL << bitpos(A[j], B[j], M+1, cCol, n);
                m0[j] |= cMask[j];
            }
            Clow &= ~(1ULL << (cCol - 1));
        }
        low.clear(); blk.clear(); sup.clear();
        nodes = upLeaf = pairs = leafskip = blkskip = supskip = sol = 0;
        curSupIdx = curBlkIdx = -1;
        goLow(iLo0, used0, m0);
        Nlow = low.size();
        goUp(1, used0, m0);
        return sol;
    }
    u64 Nlow = 0;
};

// ---------------- P-DFS 单任务（预放置并行回溯） ----------------
struct DfsSolver {
    const Prob* pb; int n, K, w, seed;
    int A[MAXK], B[MAXK], rowp[70];
    inline bool winok(int i, int p) const {
        if (!w) return true;
        for (int d = 1; d <= w && d < i; d++)
            if (std::abs(p - rowp[i-d]) <= w) return false;
        return true;
    }
    u64 countAll(int i, u64 used, u64 m[], u64& nd) {
        ++nd;
        if (i > n) return 1;
        u64 avail = (~used) & fullMask(n);
        u64 s = 0;
        while (avail) {
            int p = __builtin_ctzll(avail) + 1;
            avail &= avail - 1;
            if (!winok(i, p)) continue;
            int bp[MAXK]; bool bad = false;
            for (int j = 0; j < K; j++) {
                bp[j] = bitpos(A[j], B[j], i, p, n);
                if ((m[j] >> bp[j]) & 1ULL) { bad = true; break; }
            }
            if (bad) continue;
            u64 nm[MAXK]; for (int j = 0; j < K; j++) nm[j] = m[j] | (1ULL << bp[j]);
            rowp[i] = p;
            s += countAll(i + 1, used | (1ULL << (p-1)), nm, nd);
            rowp[i] = 0;
        }
        return s;
    }
    u64 run(const std::vector<int>& prefix, const Prob& p, int nn, u64& nd) {
        pb = &p; n = nn; K = (int)p.lines.size(); w = p.w;
        for (int j = 0; j < K; j++) { A[j] = p.lines[j].a; B[j] = p.lines[j].b; }
        memset(rowp, 0, sizeof(rowp));
        u64 m[MAXK] = {0}, used = 0;
        for (int i = 1; i <= (int)prefix.size(); i++) {
            int pv = prefix[i-1];
            rowp[i] = pv; used |= 1ULL << (pv-1);
            if (i > 1 && w) {
                for (int d = 1; d <= w && d < i; d++)
                    if (std::abs(pv - rowp[i-d]) <= w) { nd = 0; return 0; }
            }
            for (int j = 0; j < K; j++) {
                int bp = bitpos(A[j], B[j], i, pv, n);
                if ((m[j] >> bp) & 1ULL) { nd = 0; return 0; }
                m[j] |= 1ULL << bp;
            }
        }
        nd = 0;
        return countAll((int)prefix.size() + 1, used, m, nd);
    }
};

// 生成 P-DFS 种子前缀
static std::vector<std::pair<std::vector<int>,int>> genSeeds(const Prob& pb, int n, int seedDepth) {
    std::vector<std::pair<std::vector<int>,int>> seeds;
    std::vector<int> cur;
    int K = (int)pb.lines.size(), w = pb.w;
    int A[MAXK], B[MAXK];
    for (int j = 0; j < K; j++) { A[j] = pb.lines[j].a; B[j] = pb.lines[j].b; }
    u64 m[MAXK] = {0};
    std::function<void(int,u64)> rec2 = [&](int i, u64 used) {
        if (i > seedDepth) {
            int mu = 1;
            if (symAllowed(pb, true)) { // ρ_c 对称：首行半区 + 中心列档按重数
                int mid = (n + 1) / 2;
                mu = (cur[0] < mid || (n % 2 == 0)) ? 2 : 1;
            }
            seeds.push_back({cur, mu});
            return;
        }
        int hi = (i == 1 && symAllowed(pb, true)) ? (n + 1) / 2 : n;
        for (int p = 1; p <= hi; p++) {
            if ((used >> (p-1)) & 1ULL) continue;
            if (w) {
                bool bad = false;
                for (int d = 1; d <= w && d < i; d++)
                    if (std::abs(p - cur[i-1-d]) <= w) { bad = true; break; }
                if (bad) continue;
            }
            int bp[MAXK]; u64 old[MAXK]; bool bad = false;
            for (int j = 0; j < K; j++) {
                bp[j] = bitpos(A[j], B[j], i, p, n); old[j] = m[j];
                if ((m[j] >> bp[j]) & 1ULL) { bad = true; break; }
            }
            if (bad) continue;
            for (int j = 0; j < K; j++) m[j] |= 1ULL << bp[j];
            cur.push_back(p);
            rec2(i + 1, used | (1ULL << (p-1)));
            cur.pop_back();
            for (int j = 0; j < K; j++) m[j] = old[j];
        }
    };
    rec2(1, 0);
    return seeds;
}

// ---------------- 检查点与累计计时 ----------------
static const char* gCkpt = nullptr;
static int gCkEvery = 8192;
static double gPriorSec = 0.0;
static Clock::time_point gT0;
static std::atomic<int> gStop{0};
static double gTimeLimit = 0.0;
static double gLastCk = 0.0;
static std::mutex gCkMutex;

static void writeCkpt(const std::vector<unsigned char>& done,
                      const std::vector<u64>& contrib, const u64 stats[], int n, int K) {
    if (!gCkpt) return;
    std::string path(gCkpt), tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    int hdr[6] = { CKPT_MAGIC, n, K, 0, 1, (int)done.size() };
    fwrite(hdr, sizeof(int), 6, f);
    fwrite(done.data(), 1, done.size(), f);
    fwrite(contrib.data(), sizeof(u64), contrib.size(), f);
    fwrite(stats, sizeof(u64), 8, f);
    fclose(f);
    rename(tmp.c_str(), path.c_str());
    std::string sp = path + ".sec", st = sp + ".tmp";
    FILE* sf = fopen(st.c_str(), "w");
    if (sf) {
        double sec = gPriorSec + std::chrono::duration<double>(Clock::now() - gT0).count();
        fprintf(sf, "%.3f\n", sec);
        fclose(sf); rename(st.c_str(), sp.c_str());
    }
}
static bool readCkpt(const char* path, std::vector<unsigned char>& done,
                     std::vector<u64>& contrib, u64 stats[], int n, int K, double& priorSec) {
    FILE* f = fopen(path, "rb"); if (!f) return false;
    int hdr[6];
    if (fread(hdr, sizeof(int), 6, f) != 6) { fclose(f); return false; }
    if (hdr[0] != CKPT_MAGIC || hdr[1] != n || hdr[2] != K || hdr[3] != 0 || hdr[4] != 1) {
        fclose(f); return false;
    }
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
    if (argc < 5) {
        fprintf(stderr, "usage: qpar <prob> <n> <psplit|pdfs> <sym:0|G> [threads]\n");
        return 1;
    }
    Prob pb = getProb(argv[1]);
    int n = atoi(argv[2]);
    std::string meth = argv[3];
    int symMode = (strcmp(argv[4], "G") == 0) ? 1 : 0;
    int threads = (argc > 5) ? atoi(argv[5]) : 10;
    int K = (int)pb.lines.size();
    if (n < 1 || n > 22 || K > MAXK || pb.w > MAXW) {
        fprintf(stderr, "n out of range (1..22) or K/w too large\n"); return 1;
    }
    gCkpt = getenv("CKPT");
    if (getenv("CKEVERY")) gCkEvery = atoi(getenv("CKEVERY"));
    if (getenv("TIMELIMIT")) gTimeLimit = atof(getenv("TIMELIMIT"));
    int dcb = getenv("DCB") ? atoi(getenv("DCB")) : (n / 2);
    int dcs = getenv("DCS") ? atoi(getenv("DCS")) : std::max(1, n / 2 - 2);
    int seedDepth = getenv("SEED") ? atoi(getenv("SEED")) : 1;

    std::vector<std::pair<Task,int>> splitTasks;
    std::vector<std::pair<std::vector<int>,int>> dfsSeeds;
    if (n == 1) { // 退化情形：唯一排列
        printf("RESULT prob=%s n=1 method=%s sym=%d group_order=1 threads=%d "
               "sol=1 tasks=1 done=1 nodes=1 Nlow=0 Nup=0 pairs=0 "
               "leafskip=0 blkskip=0 supskip=0 time=0.000 timeThisRun=0.000 priorSec=0.000 "
               "dcb=0 dcs=0 seed=%d complete=1\n",
               pb.name.c_str(), meth.c_str(), symMode, threads, seedDepth);
        return 0;
    }
    if (meth == "psplit") splitTasks = genSplitTasks(pb, n, symMode);
    else if (meth == "pdfs") dfsSeeds = genSeeds(pb, n, seedDepth);
    else { fprintf(stderr, "unknown method %s\n", meth.c_str()); return 1; }
    size_t NT = (meth == "psplit") ? splitTasks.size() : dfsSeeds.size();

    std::vector<unsigned char> done(NT, 0);
    std::vector<u64> contrib(NT, 0);
    u64 stats[8] = {0}, priorStats[8] = {0}; // 0:总量 1:nodes 2:Nlow 3:Nup 4:pairs 5:leafskip 6:blkskip 7:supskip
    bool resumed = false;
    if (gCkpt) {
        resumed = readCkpt(gCkpt, done, contrib, priorStats, n, K, gPriorSec);
        if (resumed && (int)done.size() != (int)NT) {
            fprintf(stderr, "ckpt task count mismatch: %zu vs %zu\n", done.size(), NT); return 2;
        }
    }
    gT0 = Clock::now();
    std::atomic<size_t> next{0}, doneSeq{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) {
        pool.emplace_back([&]() {
            if (meth == "psplit") {
                TaskSolver sv;
                while (!gStop.load(std::memory_order_relaxed)) {
                    size_t idx = next.fetch_add(1);
                    if (idx >= NT) break;
                    if (done[idx]) continue;
                    const Task& tk = splitTasks[idx].first;
                    int mu = splitTasks[idx].second;
                    u64 val = sv.run(tk, pb, n, dcb, dcs);
                    contrib[idx] = val * (u64)mu;
                    // 每个线程独立累加工作量（近似：仅计本线程任务）
                    // 用线程局部统计在线程退出时汇总
                    aNodes.fetch_add(sv.nodes, std::memory_order_relaxed);
                    aNlow.fetch_add(sv.Nlow, std::memory_order_relaxed);
                    aNup.fetch_add(sv.upLeaf, std::memory_order_relaxed);
                    aPairs.fetch_add(sv.pairs, std::memory_order_relaxed);
                    aLeafSkip.fetch_add(sv.leafskip, std::memory_order_relaxed);
                    aBlkSkip.fetch_add(sv.blkskip, std::memory_order_relaxed);
                    aSupSkip.fetch_add(sv.supskip, std::memory_order_relaxed);
                    done[idx] = 1;
                    double el = std::chrono::duration<double>(Clock::now() - gT0).count();
                    if (gTimeLimit > 0 && el > gTimeLimit) gStop.store(1);
                    if (gCkpt) {
                        size_t c = doneSeq.fetch_add(1) + 1;
                        if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 60.0) {
                            std::lock_guard<std::mutex> lk(gCkMutex);
                            if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 60.0) {
                                writeCkpt(done, contrib, stats, n, K);
                                gLastCk = el;
                            }
                        }
                    }
                }
            } else {
                DfsSolver sv;
                while (!gStop.load(std::memory_order_relaxed)) {
                    size_t idx = next.fetch_add(1);
                    if (idx >= NT) break;
                    if (done[idx]) continue;
                    u64 nd = 0;
                    u64 val = sv.run(dfsSeeds[idx].first, pb, n, nd);
                    contrib[idx] = val * (u64)dfsSeeds[idx].second;
                    aNodes.fetch_add(nd, std::memory_order_relaxed);
                    done[idx] = 1;
                    double el = std::chrono::duration<double>(Clock::now() - gT0).count();
                    if (gTimeLimit > 0 && el > gTimeLimit) gStop.store(1);
                    if (gCkpt) {
                        size_t c = doneSeq.fetch_add(1) + 1;
                        if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 60.0) {
                            std::lock_guard<std::mutex> lk(gCkMutex);
                            if (c % (size_t)gCkEvery == 0 || el - gLastCk >= 60.0) {
                                writeCkpt(done, contrib, stats, n, K);
                                gLastCk = el;
                            }
                        }
                    }
                }
            }
        });
    }
    for (auto& th : pool) th.join();
    // 汇总线程局部统计（与续跑前的累计统计相加）
    for (int k = 1; k < 8; k++) stats[k] = priorStats[k];
    stats[1] += aNodes.load(); stats[2] += aNlow.load(); stats[3] += aNup.load();
    stats[4] += aPairs.load(); stats[5] += aLeafSkip.load();
    stats[6] += aBlkSkip.load(); stats[7] += aSupSkip.load();
    u64 total = 0; size_t ndone = 0;
    for (size_t i = 0; i < NT; i++) { total += contrib[i]; if (done[i]) ndone++; }
    stats[0] = total;
    if (gCkpt) writeCkpt(done, contrib, stats, n, K);
    double secRun = std::chrono::duration<double>(Clock::now() - gT0).count();
    double sec = gPriorSec + secRun;
    auto gs = groupElems(pb, symMode);
    printf("RESULT prob=%s n=%d method=%s sym=%d group_order=%zu threads=%d "
           "sol=%llu tasks=%zu done=%zu nodes=%llu Nlow=%llu Nup=%llu pairs=%llu "
           "leafskip=%llu blkskip=%llu supskip=%llu time=%.3f timeThisRun=%.3f priorSec=%.3f "
           "dcb=%d dcs=%d seed=%d complete=%d\n",
           pb.name.c_str(), n, meth.c_str(), symMode, gs.size(), threads,
           (unsigned long long)total, NT, ndone,
           (unsigned long long)stats[1], (unsigned long long)stats[2], (unsigned long long)stats[3],
           (unsigned long long)stats[4], (unsigned long long)stats[5], (unsigned long long)stats[6],
           (unsigned long long)stats[7], sec, secRun, gPriorSec,
           dcb, dcs, seedDepth, (int)(ndone == NT));
    return (ndone == NT) ? 0 : 2;
}
