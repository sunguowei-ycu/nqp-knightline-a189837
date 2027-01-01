# Outstanding Checks

The release contains only completed and verified work. The list below gives the
remaining work in priority order and keeps the acceptance record of completed
items.

---

## 1. Independent recomputation of n=23 (level E) -- completed 2027-01-01

**Why it was necessary**: `qk` uses 64-bit bitmaps, while $n=23$ needs 67 bits,
so no 64-bit counterpart is physically possible. Level E (independent
recomputation with symmetry reduction disabled) is therefore the only strong
criterion available for $n\ge 23$.

| Item | Value |
|---|---|
| Command | `qk128.exe 23 psplit 0 32` (`sym=0`, 2-element group $\{e, RC\}$) |
| Tasks | 8 112 468 (about 2x the G version's 4 056 746) |
| Wall time | 182 092.244 s (50.58 h), consistent with the 50-51 h estimate |
| Log | `data/n23_sym0_server_log_20270101.txt`; excerpt in `data/n23_sym0_result_excerpt.md` |

**Acceptance criteria (fixed in advance) and measurements**:

| Criterion | Measured | Verdict |
|---|---|---|
| `sol` exactly `11 595 404 550 308` | 11 595 404 550 308 | digit for digit |
| `nodes` about 2x the G version (approx. 8.63x10^12) | 8 652 738 340 208 = 2.0054x of 4 314 691 535 810 | pass |
| `done == tasks`, `complete == 1` | 8 112 468 == 8 112 468, complete=1 | pass |

`Nlow = Nup = 278 508 796 556` are equal, a direct consequence of upper/lower
symmetry when `sym=0` selects no representative side. The raw log has 5977
progress lines, `el` 30 to 182 073, no gap above 60 s, 0 anomalies, and
`priorSec=0.000` (no checkpoint resume).

> Note: the generic `qpar` uses `uint64_t`; the knight-line width $3(n-1)+1$ is
> 67 bits at $n=23$, beyond 64 bits, so `mac_experiments/` covers only $n\le 21$.

---

## 2. 64-bit baseline at n=21 -- completed 2027-01-01

**Why it was done**: with the complete `qk` result, $n=21$ reaches level C
(two implementations agreeing in solution count and node count).

| Item | Value |
|---|---|
| Commands | `qk.exe 21 psplit G 32`, then `qk128.exe 21 psplit G 32` |
| Wall time | 493.157 s (8.22 min) / 852.920 s (14.22 min); qk128 is 1.73x qk, the 128-bit arithmetic overhead |
| Process statistics | `data/process_stats.tsv` has an added $n=21$ row (the `qk.exe` baseline, `time_s=493.157`) |

**Key `RESULT` fields of both runs** (`sol=175398054696`, `tasks=done=970288`,
`nodes=168469786691`, `Nlow=6778788839`, `Nup=4503820700`,
`pairs=4745605826839`, `leafskip=4701734613574`, `blkskip=61303225419`,
`supskip=25794845982`, `dcb=13`, `dcs=11`, `seed=2`, 32 threads,
`priorSec=0.000`, `complete=1`): **all 15 fields except `time` are bit-identical**,
stronger than the level-C requirement (sol + nodes agreeing).

**Acceptance criteria and measurements**:

| Criterion | Measured | Verdict |
|---|---|---|
| `sol` equals 175 398 054 696 | 175 398 054 696 (both runs) | pass |
| `nodes` agrees with the `qk128` value | 168 469 786 691 (same in both) | pass |
| Completeness | `tasks=done=970288`, `complete=1`, `priorSec=0.000` (no resume) | pass |

**Cross-check**: the Mac generic `qpar` ($n=21$, `psplit G`, 10 threads,
DCB=10/DCS=8) agrees bit for bit in `sol / tasks / nodes / Nlow / Nup`; only
`pairs` differs (server 13/11: 4 745 605 826 839; Mac 10/8:
11 498 208 770 198), because block depth affects in-table scanning while
`nodes` does not. That `nodes` is unchanged across machines, compilers, and
10 vs 32 threads is also evidence of thread-count independence.

> Caution: the $n=21$ row `nodes=117250425381` found in an internal Windows
> verification table comes from a mid-run checkpoint resume made before the
> checkpoint-statistics fix (`priorSec=255.848`); it is 0.6960 of the normal
> value and **must not be used as a baseline**. That internal table and its
> accompanying note are not included in this repository.

---

## 3. n=24 and beyond -- later release

$n=24$ lies beyond the feasible range of the CPU machines used here and
requires a change of implementation (the algorithm itself is unchanged), not
merely parameter tuning. **This release covers only up to n=23**: it contains no
results, process statistics or causal analysis for $n=24$; the related material
will be published in a later version.

---

## 4. Optional: cross-machine reproduction

All results so far come from a single machine (2 x Xeon Silver 4510 / 32
threads). If another machine becomes available, rerunning $n=20$ or $n=22$
would confirm that the results do not depend on the specific hardware or thread
count. The criterion is again agreement in both `sol` and `nodes`.

---

## Summary

| Priority | Item | Scale | Estimated time | Criterion |
|---|---|---|---|---|
| ~~high~~ completed | n=23 `sym=0` recomputation | 8 112 468 tasks | 50.58 h actual | exact sol + nodes 2.0054x, all passed (2027-01-01) |
| ~~medium~~ completed | n=21 `qk` / `qk128` dual-width baseline | 970 288 tasks | 8.22 / 14.22 min | sol and nodes agree, all fields except time bit-identical (2027-01-01) |
| later | n=24 | -- | beyond the CPU machines used here; needs a different implementation; results and analysis published later | not in this release |
| optional | cross-machine reproduction | n=20 or 22 | 10 min / 6 h | sol + nodes agree |
