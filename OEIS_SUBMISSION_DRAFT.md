# Draft OEIS A189837 extension (n=23 independent recomputation passed; not yet submitted)

**Status**: draft, not submitted. Item 1 of `TODO.md` was completed on
2027-01-01: the `sym=0` recomputation gives an exactly equal `sol`, `nodes`
2.0054x the G version, and `complete=1`.
This release covers only up to $n=23$; $n=24$ will be published separately later.

## Proposed submission content

**Append to DATA** (the current OEIS DATA ends at a(21)=175398054696):

```
..., 175398054696, 1444965468110, 11595404550308
```

- `a(22) = 1444965468110` (64/128-bit dual-implementation cross-check: sol and nodes=363137883164 both agree)
- `a(23) = 11595404550308` (level-E independent recomputation passed: the server `sym=0` run gave the same value)

**Suggested COMMENTS sentence** (to be written in the authors' own words before
submission; see the OEIS "Use of AI for OEIS Submissions" policy):

> a(22) and a(23) computed by Guowei Sun and Ali Mai (2026) using row bisection with column complementation and stored-table reuse; programs and data available at https://github.com/sunguowei-ycu/nqp-knightline-a189837.

**Suggested LINKS additions**:

- b-file updated to $n=23$ (upload as `b189837.txt`, one `n a(n)` pair per line, space-separated, plain ASCII, ending with a blank line)
- https://github.com/sunguowei-ycu/nqp-knightline-a189837 (with `qk`/`qk128` sources, the A189837 result tables, and the Mac `qpar` supplementary experiments)

**Suggested EXTENSIONS** (form entries, without the `%E A189837` prefix):

```
a(22) from _Guowei Sun_ and Ali Mai, Dec 30 2026
a(23) from _Guowei Sun_ and Ali Mai, Jan 1 2027
```

## Pre-submission checklist

- [x] n=23 `qk128 23 psplit 0 32` complete: `sol=11595404550308`, `done=tasks=8112468`, `nodes=8652738340208` (2.0054x), `complete=1` (2027-01-01)
- [x] dual-width (qk and qk128) sol and nodes agree: n=22 complete, n=21 added 2027-01-01
- [x] repository URL fixed as `https://github.com/sunguowei-ycu/nqp-knightline-a189837` and filled in above; still to be created and made public
- [ ] release repository publicly accessible, with one-line reproduction commands and expected values in the README
- [ ] b-file has one `n a(n)` pair per line, n=1..23, no extra spaces; values agree with DATA
- [ ] submitting OEIS account is Sun or Mai; COMMENTS signature agrees with EXTENSIONS

## Verification values ready to cite

| n | a(n) | Verification |
|---:|---:|---|
| 21 | 175 398 054 696 | agrees with OEIS/Kotesovec; Mac qpar 64-bit sol/nodes=168 469 786 691; server qk and qk128 dual-width sol and nodes agree (level C) |
| 22 | 1 444 965 468 110 | 64/128-bit dual implementation, sol and nodes=363 137 883 164 agree |
| 23 | 11 595 404 550 308 | all tasks complete, completeness passed; level-E independent recomputation passed (sym=0, nodes 2.0054x) |
