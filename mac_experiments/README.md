# Mac-side Supplementary Experiments: Knight-Line Family (A189837), n=14...21

This directory adds the knight-line experiments run on a Mac between
2026-12-27 and 12-30 to the release, as **cross-platform reproduction and
process-statistics supplements** to the server results in `data/`. All
computations were done on a single Apple M1 Pro and do not replace the server
results for $n=22/23$.

---

## 1. Environment and program

| Item | Value |
|---|---|
| Machine | Apple M1 Pro (8 performance + 2 efficiency cores, 10 logical cores) |
| Memory | 32 GB |
| System | macOS 26.4.1 (25E253), arm64 |
| Compiler | Apple clang 21.0.0 |
| Program | `src/qpar.cpp` (P-Split / P-DFS parallel implementation of the unified problem $\mathcal Q_n(\mathcal L,w)$) |
| Executable | `bin/qpar_mac_arm64` (runs directly on arm64 macOS) |
| Threads | 10 (except where strong scaling and depth ablation state otherwise) |

Build and usage:

```bash
g++ -O3 -std=c++17 -pthread -o qpar qpar.cpp
./qpar fullknight 21 psplit G 10
./qpar fullknight 21 pdfs 0 10      # with default SEED=3: use SEED=3 ./qpar ...
```

`qpar` is the multi-problem unified version; `qk.cpp` / `qk128.cpp` are its
knight-line specializations (identical task decomposition). The Mac results are
therefore **cross-platform / cross-compiler reproduction of the same task
decomposition**, not an independent check by a second algorithm. The
independent recomputation of $n=23$ was done on the server with
`qk128 23 psplit 0 32` (2027-01-01, see `TODO.md` and the main README §5.4) and
is outside this directory's scope.

---

## 2. Symmetry-level convention (difference from the old README)

The old release README said "sym=G uses D4 (8 elements)" and "sym=0 disables
symmetry reduction", which disagreed with the implementation; this has been
corrected:

| Parameter | Group actually used | Note |
|---|---|---|
| `sym=0` | $\{e,\mathrm{RC}\}$ (2 elements) | **still includes** the column reflection RC (first-row half mirror), not "enumerate every permutation" |
| `sym=G` | $G_4=\{e,\mathrm{RC},\mathrm{RR},\mathrm{RC}\circ\mathrm{RR}\}$ (4 elements) | a 4-element group, not the 8-element D4; $G_4$ matches the paper's notation |

Hence `sym=G` has about half as many tasks as `sym=0` (e.g. 970 288 vs
1 940 064 at $n=21$), not 1/4 or 1/8. The program's `group_order=` output is
the order of the group in use (2 for level 0, 4 for level G).

---

## 3. Main results: n=14...21

Data files: `data/mac_fullknight_n14_n21.tsv` (wide table) and
`data/mac_fullknight_raw.tsv` (long table, including Nlow/Nup/pairs/DCB/DCS).
10 threads (task-level parallelism for P-DFS, 10 threads); times are the `time`
field of the `RESULT` line, in seconds.

| n | a(n) (OEIS A189837) | P-Split G | P-Split 0 | P-DFS$_3$ 0 | three methods agree |
|---:|---:|---:|---:|---:|:---:|
| 14 | 466 922 | 0.011 s | 0.022 s | 0.042 s | OK |
| 15 | 2 271 738 | 0.075 s | 0.150 s | 0.259 s | OK |
| 16 | 13 723 826 | 0.283 s | 0.571 s | 1.520 s | OK |
| 17 | 76 579 326 | 1.706 s | 3.483 s | 10.509 s | OK |
| 18 | 512 425 626 | 14.025 s | 28.436 s | 69.737 s | OK |
| 19 | 3 281 233 020 | 73.859 s | 148.202 s | 543.207 s | OK |
| 20 | 24 654 941 268 | 985.623 s | 2 041.842 s | 3 835.391 s | OK |
| 21 | 175 398 054 696 | 4 606.640 s | 9 491.112 s | 31 395.664 s | OK |

- P-DFS$_3$ is parallel backtracking with 3 preplaced rows (`SEED=3`); `*_tasks` columns are in the wide table.
- At $n=21$ the P-Split G solution count 175 398 054 696 matches the last OEIS term; the node count 168 469 786 691 is recorded in `data/mac_fullknight_n14_n21.tsv`.
- For $n=14\dots20$ an additional `SEED=1` P-DFS comparison was run (`method=pdfs, seed=1` in the long table); at $n=21$ `SEED=1` was excluded because the first-row split gives only 11 tasks and a very long tail.
- Default block depths: `qpar` uses `DCB=n/2`, `DCS=n/2-2` (10/8 at $n=21$); the server `qk` uses `n/2+3`, `n/2+1` (14/12 at $n=23$). Therefore `pairs` is not directly comparable across the two tables, while `nodes` and `sol` are unaffected.

---

## 4. Strong scaling (n=18, SYM=0, P-Split)

File: `data/mac_n18_scaling.tsv`. Fixed task set of 24 310 tasks, only the
thread count changes:

| Threads | 1 | 2 | 4 | 6 | 8 | 10 | 12 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Time / s | 218.281 | 110.557 | 56.747 | 37.988 | 29.251 | 26.500 | 26.807 |
| Relative to 1 thread | 1.00x | 1.97x | 3.85x | 5.75x | 7.46x | 8.24x | 8.14x |

No further gain beyond 10 threads (M1 Pro: 8 performance + 2 efficiency cores),
consistent with the hardware topology.

---

## 5. Preplacement-depth ablation (n=18, SYM=0, P-DFS, 6 threads)

File: `data/mac_n18_depth.tsv`.

| Depth d | Tasks T_d | Time / s | Relative to d=1 |
|---:|---:|---:|---:|
| 1 | 9 | 128.351 | 1.00x |
| 2 | 137 | 97.308 | 0.76x |
| 3 | 1 554 | 96.795 | 0.75x |
| 4 | 15 358 | 96.407 | 0.75x |

The total node count is essentially unchanged across the four depths (about
1.3436x10^10); the gain comes from eliminating the long tail, and once the
plateau is reached, increasing the depth only adds tasks.

---

## 6. Convention-alignment check against the server program (n=18)

The server's internal variant notes give the $n=18$ `psplit G` baseline
`sol=512425626, nodes=743003388, pairs=4420775626` (DCB=12, DCS=10). Rerunning
on the Mac with the same block depths:

```bash
DCB=12 DCS=10 ./qpar fullknight 18 psplit G 2
```

gives `sol=512425626, tasks=12283, nodes=743003388, Nlow=40812900,
Nup=22997832, pairs=4420775626` (`data/mac_n18_qk_match.tsv`), i.e. **all six
process quantities agree item by item with the server convention**. This shows
that the Mac and the server use consistent counting conventions for the same
task decomposition and boundary conditions, and serves as an anchor for
cross-platform reproduction.

---

## 7. Verification checklist

| Level | Content | Result |
|---|---|---|
| M1 | solution counts for n=14...21 match OEIS A189837 term by term | 8/8 OK |
| M2 | at each n, P-Split G, P-Split 0 and P-DFS$_3$ agree in solution count | 8/8 OK |
| M3 | `tasks`/`done`/`complete` complete for n=14...21, no unfinished tasks | OK |
| M4 | n=18 with the server qk convention (DCB=12/DCS=10): sol/tasks/nodes/Nlow/Nup/pairs all equal | OK |
| M5 | strong scaling and depth ablation: solution count 512 425 626 in every case | OK |

MD5 checksums are in `verification/md5_mac.txt`.

---

## 8. Limitations and boundaries

1. **n=22/23 are not on the Mac**: `qpar` uses `uint64_t`, and the knight-line width $3(n-1)+1$ is exactly 64 bits at $n=22$ and 67 bits at $n=23$; the Mac side covers only $n\le 21$. The level-C dual-width check at $n=22$, the full-task run at $n=23$ and the completed independent recomputation are in the main README and `TODO.md`.
2. **The n=21 qk.exe 64-bit baseline was added on 2027-01-01** (see `TODO.md` §2): the server `qk.exe` and `qk128.exe` give `sol=175398054696`, `nodes=168469786691`, agreeing with the generic `qpar` in this directory in sol/tasks/nodes/Nlow/Nup; only `pairs` differs (server default block depth 13/11: 4 745 605 826 839; here 10/8: 11 498 208 770 198), because block depth affects in-table scanning while `nodes` does not.
3. Times are for relative comparison on the same machine only; absolute times are not comparable across platforms (M1 Pro 10 threads vs Xeon Silver 4510 32 threads).

---

## 9. File list

```
mac_experiments/
  README.md                              this file
  src/qpar.cpp                           unified-problem solver source (fullknight / semiknight / ...)
  bin/qpar_mac_arm64                     compiled Mac arm64 executable
  data/mac_fullknight_n14_n21.tsv        wide table for n=14...21, three methods (time / nodes / tasks)
  data/mac_fullknight_raw.tsv            long table of all Mac runs (Nlow/Nup/pairs/DCB/DCS/seed)
  data/mac_n18_scaling.tsv               n=18 strong scaling (1...12 threads)
  data/mac_n18_depth.tsv                 n=18 preplacement-depth ablation (d=1...4)
  data/mac_n18_qk_match.tsv              n=18 convention-alignment check against the server qk
  verification/md5_mac.txt               MD5 of the files in this directory
```
