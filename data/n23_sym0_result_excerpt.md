# Excerpt of the n=23 independent recomputation (level E)

Source: `n23_sym0_server_log_20270101.txt` (raw CPU-server console output,
converted from Windows Simplified Chinese GBK to UTF-8; the user name, host
name, local paths and volume serial number in the command-prompt lines have been
redacted). All `[prog]` lines and the ASCII `RESULT` line are unchanged; the
`RESULT` line is reproduced verbatim below.

## RESULT line (verbatim)

```
RESULT n=23 method=psplit sym=0 group_order=2 threads=32 sol=11595404550308 tasks=8112468 done=8112468 nodes=8652738340208 Nlow=278508796556 Nup=278508796556 pairs=1344350682924871 leafskip=1338552980649717 blkskip=4367220288882 supskip=1806833896191 time=182092.244 timeThisRun=182092.244 priorSec=0.000 dcb=14 dcs=12 seed=2 complete=1
```

## Against the acceptance criteria fixed in `TODO.md` section 1

| Criterion (fixed in advance) | Measured | Verdict |
|---|---|---|
| `sol` exactly 11 595 404 550 308 | 11 595 404 550 308 | digit for digit |
| `nodes` about twice the G version (approx. 8.63x10^12) | 8 652 738 340 208 / 4 314 691 535 810 = 2.0054x | pass |
| `done == tasks`, `complete == 1` | 8 112 468 == 8 112 468, complete=1 | pass |

Wall time 182 092.244 s (50.58 h), consistent with the 50-51 h estimate, and
1.8955 times the G version's 96 063.065 s.
`Nlow = Nup = 278 508 796 556` are equal, a direct consequence of the
upper/lower symmetry when `sym=0` (2-element group $\{e, RC\}$) selects no
representative side.

## Run completeness

The raw log has 6101 lines and 5977 `[prog]` progress lines, with `el` running
30 to 182 073; 5975 of the print intervals are at most 35 s, the maximum is
37 s, and there is no gap above 60 s. There are 0 error/fail/abort lines, and
`priorSec=0.000` (single run to completion, no checkpoint resume). The rate
ranges 35.62-53.08 task/s with mean 44.55 task/s.
