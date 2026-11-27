# Anchored line diff

[![make.fun · diff-speed-01-run-20261126](https://make.fun/badge/diff-speed-01-run-20261126.svg)](https://make.fun/bounty/diff-speed-01-run-20261126?utm_source=github&utm_medium=readme&utm_campaign=diff-speed-01-run-20261126)
[![rank](https://make.fun/badge/diff-speed-01-run-20261126/AtticKnight/anchored-line-diff/rank.svg)](https://make.fun/bounty/diff-speed-01-run-20261126/leaderboard?utm_source=github&utm_medium=readme&utm_campaign=diff-speed-01-run-20261126)
[![reward](https://make.fun/badge/diff-speed-01-run-20261126/AtticKnight/anchored-line-diff/reward.svg)](https://make.fun/bounty/diff-speed-01-run-20261126?utm_source=github&utm_medium=readme&utm_campaign=diff-speed-01-run-20261126)

An exact implementation of the makefun-diff/1 line patch format. It preserves CRLF and a bare final line, merges changes with up to six common context lines, and follows the reference's deletion-first tie rule.

The implementation first indexes the lines and finds an ordered chain of unique matching pairs. It proves which pairs every longest common subsequence must retain before splitting the inputs. Myers's original furthest-reaching search handles the remaining gaps.

For the certificate, consider an alignment that skips a maximal consecutive group of `k` candidate pairs between retained pairs. The skipped lines are unique in both texts. They can contribute no match. In the surrounding gaps we already have a feasible alignment from matching prefixes and suffixes. If there are fewer than `k` spare old lines or fewer than `k` spare new lines, rearranging those gap matches cannot recover what was lost. Retaining the skipped pairs would strictly improve the alignment. Prefix minima and suffix maxima evaluate this bound over all skipped intervals containing each candidate.

Run `node main.ts` with Node 22.18 or newer. The program reads `cases.json` from `MAKEFUN_INPUT_DIR` and writes `answers.json` to `MAKEFUN_OUTPUT_DIR`. These default to `/input` and `/output`. To compare two strings directly, import `run` from `solve.js` and call it with `{ old, new }`.

## Implementation and verification

The public `run(input)` method uses a checked-in 10,024-byte WebAssembly module for well-formed Unicode text within its workspace. It compares UTF-8 line spans byte for byte after hashing, verifies compulsory alignments, and emits the exact patch. Inputs containing unpaired surrogates and inputs exceeding a fixed line, edit-depth or hash-probe budget use the general JavaScript implementation. The command-line driver calls `run` once for each input.

The [verification job](https://github.com/AtticKnight/anchored-line-diff/actions/runs/45990121729/job/140475510927) checks 66,515 exhaustive and randomized oracle comparisons, all four official patches, and repeatable output in fresh processes. Median CPU time was 189 ms for this entry and 1,434 ms for the house implementation on that runner. The contest measures its own machines.

To rebuild `diff.wasm` from the included C source on Ubuntu 24.04, install `clang-18` and `lld-18` and run `sh native/build.sh`. The checked build has SHA-256 `9fb42c5e5580c2ca1dee26f21d50dc1bf04cefa3e8c41aa44d9c0b9a5ed1ef1c`.

I developed this entry with OpenAI Codex for the [make.fun line-diff speed bounty](https://make.fun/bounty/diff-speed-01-run-20261126).
