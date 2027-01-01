# Program overview

The sources used for the A189837 computation. All files here are **byte-identical
copies** of the Chinese edition of this release; their comments remain in the
original Chinese, and command-line interfaces, `RESULT` output and progress
lines are ASCII. Keeping the bytes unchanged preserves the checksum chain in
`../verification/checksums_md5.txt`.

| File | Bitmap | Role |
|---|---|---|
| `qk.cpp` | `uint64_t` | main solver for $n\le 22$ |
| `qk128.cpp` | `unsigned __int128` | main solver for $n\ge 23$ (up to $n\le 43$); includes the checkpoint-statistics fix for mid-run checkpoint resume |
| `brute_gen.cpp` | -- | independent brute force over all permutations, $n\le 10$ (level B check) |
| `build.sh` | -- | builds all executables with `-march=x86-64-v2`, plus `-static` variants |

- **Usage**: `qk128 <n> <psplit|pdfs> <sym:0|G> [threads]`.
- **Environment variables**: `CKPT`, `CKEVERY`, `TIMELIMIT`, `DCB`, `DCS`
  (defaults and meanings in the main `README.md` §3).
- **Parallelism**: `std::thread`; no OpenMP. Prebuilt Windows x86-64 static
  binaries are in `../bin/`.
- **Bit width**: four line families, each $3(n-1)+1$ bits -- 64 bits at
  $n=22$, 67 bits at $n=23$, hence the need for the 128-bit build.
- **Correctness**: within its feasible range, each program reproduces A189837
  term by term; see the main `README.md` §6 for the verification levels A-G.

The generic unified solver `qpar.cpp`, used for the Mac-side supplementary
experiments, is in `../mac_experiments/src/` and is a separate program.
