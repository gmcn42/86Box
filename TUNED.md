# tuned/dynarec-r3

Test branch: 86Box master with two open recompiler pull requests stacked on top, tested together on an ARM64
host (Raspberry Pi 5) and an x86-64 host. It is not an official 86Box build and not meant for merging as it is.

This is the third version of `tuned/dynarec`, rebuilt on a newer master. `tuned/dynarec` (tag
`tuned/dynarec-2026-11-25`) and `tuned/dynarec-r2` (tag `tuned/dynarec-r2-2026-11-26`) stay as they were.

## Contents

| | head |
|---|---|
| master | `13975e7ba` |
| PR 8829 "New dynarec: aarch64 performance work" | `8d36721f9`, all 12 commits |
| PR 8917 "CPU/dynarec: performance fixes for SMC, links, code memory, segment loads and the interpreter" | `320ec7e90`, 11 of its 35 commits |

The same choices as in `tuned/dynarec-r2`: where the two PRs reimplement the same code (block lookup, code memory,
link routine), this branch keeps PR 8829's version and takes PR 8917's commits that stand on their own: #AC and
PSE-36, interpreter overhead, segment descriptor reads, small x86-64 code generation changes. Every commit keeps its
author and names its original commit; adapted commits say how in their messages.

New in this version, from master's changes since r2:
- PR 8829's arm64 commit: an immediate that the block reads from RAM at run time is still marked as code when
  master's K5 timing model priced its bytes, so rewriting such a byte recompiles the block.
- PR 8829's disk writer: images with 256-byte sectors (PC-98) and SASI-padded images use the direct path; an IDE read
  counts for SMART's sectors read; braces around a log call that master's PC-98 disk test builds with `-Werror`.
- The run control commit keeps only its debt limit; master's pacing change replaced the rest.

The commits are ordered by topic. Tags `tuned/topic-r3/NN-name` mark the last commit of each topic, and every tag
builds and boots.

## Tested (2026-12-02)

- Speed against `tuned/dynarec-r2`, 3 interleaved rounds each, the same workloads as r2 on both hosts: this version
  costs 0 to 6 % more host CPU per emulated second. Master alone got 1 to 8 % more expensive between the two bases in
  the same workloads, so the difference comes from master. Scores are the same, and everything that ran at real time
  on r2 still does, including the DOS benchmarks and the Wing Commander III/IV and Final Unity intros on the Pi.
- Stability on x86-64: 160 boots of the WfW VM, 50 Quake II/GLQuake runs, REP string checksums (same as r2), protected-mode
  page fault tests 20/20 and the PR 8829 boot repro set 8/8.
- Test suite: no new failures against master; the disk image and PC-98 disk tests pass.
- Every topic tag builds and boots the WfW VM.
