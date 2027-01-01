# Parallel Computation of the Knight-Line Family (rook + nightrider, OEIS A189837)

This repository contains the programs and the results for counting nonattacking
arrangements of $n$ composite pieces *rook + rider[1,2]* (the fairy-chess piece
**Waran**) on an $n\times n$ board, i.e. OEIS **A189837**.

In this release the sequence is extended by two terms beyond the OEIS b-file
(which ends at $n=21$):

| n | a(n) | Verification status |
|---|---|---|
| 22 | 1 444 965 468 110 | solution count and node count agree with the 64-bit implementation |
| 23 | 11 595 404 550 308 | confirmed by an independent server recomputation with `sym=0` (§5.4, §6) |

---

## 1. Problem

A189837 counts the permutations of $n$ rook + nightrider (rook + rider[1,2])
pieces on an $n\times n$ board with no two pieces attacking each other.
Following the OEIS definition, a permutation $p$ is admissible iff for every
$k\ge 1$

$$|p_{i+k}-p_i| \ne 2k, \qquad |p_{j+2k}-p_j| \ne k .$$

The two conditions split exactly into four **global line-family** constraints
with distinct slopes:

| Condition | Invariant | Line direction |
|---|---|---|
| $p_i-2i$ all distinct | $p-2i$ | $(1,-2)$ |
| $p_i+2i$ all distinct | $p+2i$ | $(1,2)$ |
| $2p_i-i$ all distinct | $2p-i$ | $(2,-1)$ |
| $2p_i+i$ all distinct | $2p+i$ | $(2,1)$ |

That is, no two pieces may lie on the same full line; there is no local window
constraint. The program implements the four lines as bitmasks of $3(n-1)+1$
bits each:

```cpp
static const int K = 4;
static const int LA[K] = {1, 1, 2, 2};
static const int LB[K] = {-2, 2, -1, 1};
```

---

## 2. Method: row bisection + column complementation + stored-table reuse

1. Take the upper half of the board, $M=\lfloor n/2\rfloor$ rows, and enumerate
   its column set $C_{\text{up}}$; the lower half is fixed to the complement
   $C_{\text{low}} = \complement C_{\text{up}}$. Each combination is one **task**.
2. For each task, enumerate all legal lower-half layouts on $C_{\text{low}}$ once
   by backtracking, pack each into a `Leaf` (one bitmask per line), and store
   them in a flat array. This pass is done only once.
3. Backtrack over the upper half; for each complete upper-half layout, query the
   lower-half table with its bitmasks and test conflicts by bitwise AND.

Queries use three levels:

| Level | Structure | Effect |
|---|---|---|
| Super | common mask of a group of Blocks | skip the whole group, counted in `supskip` |
| Block | common mask of a contiguous run of Leaves | skip the whole block, counted in `blkskip` |
| Leaf | bitmasks of a single layout | compare one by one, counted in `pairs` |

The common mask is the bitwise **OR** of the member Leaf masks (a conservative
necessary condition, so no solutions are lost).

**Bit width.** Each line occupies $3(n-1)+1$ bits: exactly 64 at $n=22$, so `qk`
uses `uint64_t`; $n\ge 23$ needs 67 bits or more, so `qk128` uses
`unsigned __int128` (valid up to $n\le 43$). It is the bitmaps, not the solution
count, that require 128 bits -- the accumulated `sol` stays `u64`.

**Symmetry reduction (corrected 2026-12-30).** The program actually uses the
4-element group $G_4$ (see `groupElems` in `qk128.cpp`):
`sym=0` is $\{e,\mathrm{RC}\}$ (2 elements, still including the column reflection
/ first-row half mirror, *not* "enumerate every permutation");
`sym=G` is $G_4=\{e,\mathrm{RC},\mathrm{RR},\mathrm{RC}\circ\mathrm{RR}\}$
(4 elements), counting orbit representatives and multiplying back by orbit size.
An earlier README said "D4 (8 elements)", which disagreed with the implementation
and the paper's notation; this has been corrected. The G level has about half as
many tasks as the 0 level (e.g. 970 288 vs 1 940 064 at $n=21$).

---

## 3. Programs

| File | Bitmap | Applicable range |
|---|---|---|
| `src/qk.cpp` | `uint64_t` | $n \le 22$ |
| `src/qk128.cpp` | `unsigned __int128` | $n \le 43$ (required for $n \ge 23$) |
| `src/brute_gen.cpp` | -- | $n \le 10$, brute force over all permutations, independent implementation |
| `bin/*.exe` | -- | Windows x86-64 static binaries (depend only on `KERNEL32.dll` and the system UCRT) |

Usage:

```
qk128.exe <n> <psplit|pdfs> <sym:0|G> [threads]
```

Environment variables:

| Variable | Default | Meaning |
|---|---|---|
| `CKPT` | empty | checkpoint path; empty means no checkpointing |
| `CKEVERY` | 4096 | write a checkpoint every this many completed tasks |
| `TIMELIMIT` | 0 | seconds, 0 = unlimited |
| `DCB` / `DCS` | $n/2+3$ / $n/2+1$ | Block / Super depth |

Build:

```bash
g++ -O3 -std=c++17 -pthread -o qk128 qk128.cpp                    # Linux
zig c++ -target x86_64-windows-gnu -O3 -std=c++17 -static \
        -o qk128.exe qk128.cpp                                     # Windows
```

`src/build.sh` builds all executables with `-march=x86-64-v2` (plus `-static`
variants) so the binaries run on other machines; `NATIVE=1` builds a
machine-specific version for local use only.

---

## 4. Computing environment

| Item | Value |
|---|---|
| System | Windows Server 2019 (10.0.17763.1339) |
| CPU | 2 x Xeon Silver 4510, 24 physical cores / 48 logical cores |
| Memory | 127.7 GB |
| Threads | 32 |
| Parameters | `psplit G`, default `DCB` / `DCS` |

---

## 5. Results

### 5.1 Solution counts

The full table is in `data/solution_counts.tsv`.

| n | a(n) | Ratio to previous term |
|---|---|---|
| 21 (last OEIS term) | 175 398 054 696 | -- |
| **22** | **1 444 965 468 110** | x8.238 |
| **23** | **11 595 404 550 308** | x8.025 |

The two new ratios, 8.238 and 8.025, exceed the last published ones
(7.514 at $n=20$ and 7.114 at $n=21$). Earlier ratios fluctuate considerably
(none above 4.8 for $n\le 13$), so only the measured ratios are reported here;
no asymptotic growth-rate claim is made.

### 5.2 Process statistics

See `data/process_stats.tsv`.

| Metric | n=22 | n=23 |
|---|---|---|
| Tasks | 176 870 | 4 056 746 |
| Recursion nodes `nodes` | 363 137 883 164 | 4 314 691 535 810 |
| Leaf-level comparisons `pairs` | 5.1678x10^13 | 6.6607x10^14 |
| Lower-half table entries `Nlow` (cumulative) | 1.8215x10^10 | 1.6782x10^11 |
| `pairs` / `nodes` | 142.3 | 154.4 |
| Wall time | 21 800.3 s | 96 063.1 s |

`nodes` counts recursion entries and reflects the size of the search tree;
`pairs` counts one-by-one comparisons at the leaf level and reflects the amount
of in-table scanning. The two are independent and can be used as reproduction
checks.

The 64-bit baseline at $n=21$ is also listed in `data/process_stats.tsv`
(`qk.exe 21 psplit G 32`, 493.157 s). At $n=21$, `qk` and `qk128` agree
**bit for bit in all 15 fields except `time`** (the 128-bit build takes
852.920 s); see `TODO.md` §2. `pairs` is not directly comparable with the Mac
`qpar` figures because of different block depths.

### 5.3 Mac-side supplementary experiments (added 2026-12-30)

Besides the server (Windows, 32 threads), experiments were run on a single
Apple M1 Pro (10 threads) with the unified solver `qpar`: P-Split (G/0) and
P-DFS$_3$ comparisons for $n=14\dots21$, strong scaling at $n=18$, and a
preplacement-depth ablation. All solution counts match OEIS A189837 term by
term, and the three methods agree at each $n$; at $n=21$,
`sol=175398054696, nodes=168469786691`. With the block depths set to the
server values (DCB=12, DCS=10) at $n=18$, the Mac and the server agree in all
six quantities `sol / tasks / nodes / Nlow / Nup / pairs`.
See `mac_experiments/README.md`; that directory covers only $n\le 21$ (`qpar`
uses 64 bits, whereas $n=23$ needs more than 67 bits). The server results for
$n=22/23$ are in §5.2.

### 5.4 Independent recomputation of n=23 (level E, completed 2027-01-01)

Within the release scope, the $n=23$ solution count is given by two independent
server runs with the same value 11 595 404 550 308:

| Run | Program / decomposition | Symmetry | Tasks | Threads | Time | sol |
|---|---|---|---:|---:|---:|---:|
| First computation | `qk128` row bisection + column complementation | G (4 elements) | 4 056 746 | 32 | 96 063.065 s (26.68 h) | 11 595 404 550 308 |
| E-level recomputation | same, with G reduction disabled | 0 (2 elements) | 8 112 468 | 32 | 182 092.244 s (50.58 h) | 11 595 404 550 308 |

All acceptance criteria fixed in advance in `TODO.md` §1 are met: `sol` agrees
digit for digit; `sym=0` gives `nodes=8 652 738 340 208`, which is 2.0054 times
the G value 4 314 691 535 810 (about 2x); `done=tasks` and `complete=1`.
The remaining process statistics and the complete `RESULT` line are in
`data/process_stats.tsv` and `data/n23_sym0_result_excerpt.md` (the raw console
log is in the same directory).

---

## 6. Verification

| Level | Content | Coverage |
|---|---|---|
| A | term-by-term agreement with the OEIS A189837 b-file | n=1...21 |
| B | agreement with brute-force `brute_gen` over all permutations | n <= 10 |
| C | `qk` (64-bit) and `qk128` (128-bit) agree in **both solution count and node count** | n=20, 21, 22 (n=21 added 2027-01-01) |
| D | all tasks completed, no duplicates, no out-of-range, `complete=1` | n=22, 23 (including the `sym=0` recomputation) |
| E | independent recomputation with symmetry reduction disabled, identical solution count | n=23 OK (2027-01-01, see §5.4) |
| F | Mac generic `qpar` cross-platform reproduction: three methods equal A189837 for n=14...21 | n=14...21 OK |
| G | Mac and server process statistics identical at matched settings (DCB=12/DCS=10, n=18) | OK |

Requiring `nodes` to agree as well rules out "two implementations happening to be
wrong in the same way" -- `nodes` reflects the search-tree structure and is
harder to match by chance than the solution count alone. In the $n=21$ C-level
check the two implementations agree bit for bit in all 15 fields except `time`
(see `TODO.md` §2), which is stronger than this criterion.

---

## 7. Reproduction

```bat
:: Windows, working directory = repository root (bin/ on PATH)
qk.exe   12 psplit G 2        :: expect sol=24528
qk.exe   13 psplit G 4        :: expect sol=96402
qk128.exe 18 psplit G 8       :: expect sol=512425626
qk.exe   21 psplit G 32       :: expect sol=175398054696, nodes=168469786691
qk128.exe 21 psplit G 32      :: expect the same (sol/nodes bit-identical to qk.exe)
qk128.exe 22 psplit G 32      :: expect sol=1444965468110, nodes=363137883164
qk128.exe 23 psplit 0 32      :: expect sol=11595404550308, nodes=8652738340208, done=tasks=8112468
```

On Linux, compile from source in the same way. `qk128` is required for $n\ge 23$.

---

## 8. Outstanding checks

See `TODO.md`. In brief:

1. ~~**Independent recomputation of n=23** (level E)~~ -- **completed** (2027-01-01): the `sym=0` recomputation gave the same solution count; see §5.4 and `TODO.md`.
2. ~~**64-bit baseline at n=21**~~ -- **completed** (2027-01-01): `qk.exe` and `qk128.exe` agree bit for bit in every field except `time`, extending C-level coverage to $n=21$; see `TODO.md` §2.
3. $n=24$ and beyond -- beyond the feasible range of the CPU machines used
   here; it requires a change of implementation (not of the algorithm).
   **This release covers only up to n=23**, and the results and analysis for
   $n=24$ will be published separately later.

---

## 9. Directory layout

```
README.md
ACKNOWLEDGMENTS.md
LICENSE                 MIT
CITATION.cff            citation metadata
.gitignore
src/                    README.md, qk.cpp, qk128.cpp, brute_gen.cpp, build.sh
bin/                    qk.exe, qk128.exe, brute_gen.exe
data/                   a189837.tsv (n=1...23), solution_counts.tsv, process_stats.tsv,
                        n23_sym0_server_log_20270101.txt, n23_sym0_result_excerpt.md
verification/           checksums_md5.txt
TODO.md
mac_experiments/        README.md, src/qpar.cpp, bin/qpar_mac_arm64,
                        data/*.tsv, verification/md5_mac.txt
OEIS_SUBMISSION_DRAFT.md
```

---

## 10. Naming, language and data provenance

- Directory and file names are ASCII (lowercase with underscores/hyphens),
  following the convention of the companion range-k repository; non-ASCII paths
  are fragile for git, Windows builds and CI. The Chinese edition of this
  release uses Chinese names for the same files and the same structure.
- **The C++ sources are byte-identical to the Chinese edition** (their comments
  are in Chinese). Command-line interfaces and program output are ASCII. Changing
  the sources would break the MD5 checksum chain, so they are left untouched.
  `src/build.sh` differs from the Chinese edition by one line only: a self-check
  hint referring to a `run.sh` script not present in this repository was removed.
- `data/a189837.tsv` is the OEIS b-file format (two space-separated columns,
  `n a(n)`, no header, LF line endings). Other TSV column names are English,
  UTF-8, tab-separated, LF line endings. Missing measurements are left
  **empty**: no estimates, no `-1`/`0` placeholders.
- The raw server console log `data/n23_sym0_server_log_20270101.txt` is UTF-8
  (converted from the original Windows Simplified Chinese GBK output); the user
  name, host name, local paths and volume serial number in the command-prompt
  lines have been redacted. All `[prog]` lines and the ASCII `RESULT` line are
  unchanged; the `RESULT` line is reproduced verbatim in
  `data/n23_sym0_result_excerpt.md`.
- All times are wall clock from the in-program timer (`time=` in `RESULT`);
  thread counts are given. Server: 32 threads, 2 x Xeon Silver 4510. Mac:
  M1 Pro, 10 threads.
- Checkpoints, temporary files and binaries are excluded by `.gitignore` where
  appropriate; the three Windows binaries in `bin/` are intentionally included
  and covered by `verification/checksums_md5.txt`.

---

## 11. Scope

This release contains the completed work only: programs, the A189837 result
table up to $n=23$, process statistics, the raw log and excerpt of the
independent $n=23$ recomputation, the Mac-side supplementary experiments,
checksums, and the OEIS submission draft. Results and analysis for $n=24$ are
**not** part of this release and will be published separately later.

---

## 12. Authors

**Guowei Sun (孙国伟)** -- first author and **corresponding author**;
**Ali Mai (买阿丽)** -- second author.
Affiliation: Yuncheng University, Yuncheng 044000, China.
Correspondence: sunkanry@163.com.

---

## 13. Acknowledgments

See `ACKNOWLEDGMENTS.md`. In brief: the CPU server carrying all server-side
computations was provided by the
Shanxi Engineering Research Center of Data Intelligence Technology and Its
Application (Yuncheng 044000); algorithm suggestions by Prof. Lin Wang
(University of New Brunswick, Canada); project support by Baoli Wang
(Department of Artificial Intelligence, Yuncheng University); program-running
help by Ruidong Han and Wei Chen. Assistance with literature retrieval, program
debugging, data aggregation and document translation is acknowledged in
`ACKNOWLEDGMENTS.md`.

---

## 14. Citation, license and references

- Citation metadata: `CITATION.cff`.
- This repository contains programs and data only.
- License: MIT (see `LICENSE`).
- OEIS sequence: [A189837](https://oeis.org/A189837) --
  *Number of ways to place n nonattacking composite pieces rook + rider[1,2]
  on an n X n chessboard*; the OEIS comments identify rider[1,2] as the
  nightrider and rook + nightrider as *Waran*.
- V. Kotesovec, *Non-attacking chess pieces*, 6th ed., 2013, p. 665
  ("Rook + Rider [1,2] A189837 (Waran)").
