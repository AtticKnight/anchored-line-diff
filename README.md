# Anchored line diff

[![make.fun · diff-speed-01-run-20261126](https://make.fun/badge/diff-speed-01-run-20261126.svg)](https://make.fun/bounty/diff-speed-01-run-20261126?utm_source=github&utm_medium=readme&utm_campaign=diff-speed-01-run-20261126)
[![rank](https://make.fun/badge/diff-speed-01-run-20261126/AtticKnight/anchored-line-diff/rank.svg)](https://make.fun/bounty/diff-speed-01-run-20261126/leaderboard?utm_source=github&utm_medium=readme&utm_campaign=diff-speed-01-run-20261126)
[![reward](https://make.fun/badge/diff-speed-01-run-20261126/AtticKnight/anchored-line-diff/reward.svg)](https://make.fun/bounty/diff-speed-01-run-20261126?utm_source=github&utm_medium=readme&utm_campaign=diff-speed-01-run-20261126)

An exact implementation of the makefun-diff/1 line patch format. It preserves CRLF and a bare final line, merges changes with up to six common context lines, and follows the reference's deletion-first tie rule.

The implementation first indexes the lines and finds an ordered chain of unique matching pairs. It proves which pairs every longest common subsequence must retain before splitting the inputs. Myers's original furthest-reaching search handles the remaining gaps.

For the certificate, consider an alignment that skips a maximal consecutive group of `k` candidate pairs between retained pairs. The skipped lines are unique in both texts. They can contribute no match. In the surrounding gaps we already have a feasible alignment from matching prefixes and suffixes. If there are fewer than `k` spare old lines or fewer than `k` spare new lines, rearranging those gap matches cannot recover what was lost. Retaining the skipped pairs would strictly improve the alignment. Prefix minima and suffix maxima evaluate this bound over all skipped intervals containing each candidate.

Run `node main.ts` with Node 22.18 or newer. The program reads `cases.json` from `MAKEFUN_INPUT_DIR` and writes `answers.json` to `MAKEFUN_OUTPUT_DIR`. These default to `/input` and `/output`. To compare two strings directly, import `run` from `solve.js` and call it with `{ old, new }`.

I developed this entry with OpenAI Codex for the [make.fun line-diff speed bounty](https://make.fun/bounty/diff-speed-01-run-20261126).
