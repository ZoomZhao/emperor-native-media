# Mission and working rules

Make users’ legally owned ORIGINAL Emperor data load and render natively on macOS, then port logic. Current phase: **ORIGINAL CITY FIDELITY** (the previous phase, ORIGINAL CITY RUNS, reached 6/6 for a full in-game year on 2026-11-03; `make primary-metric` stays as a regression gate).

## North-star metric

- **Primary: original SAVs whose port state equals the original EXE (run under `emu_spike/`) on every scored `fidelity.py` field at every checkpoint of the stage, X/6** (current corpus). Stage 1: every N = 1..5. Stage 2: N = 10, 25, 50, 100. Stage 3: N = 200, 400, 600, 800, 1000. A save passes a stage only if all of its checkpoints match; a mismatch that later disappears still fails. Later first mismatches found by bisection between checkpoints are "first observed", not proven earliest.
- References come only from the canonical recipe `emu_spike/scripts/reference.py` with the DATA1024 EXE (SHA-256 `0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`), `--fixed-clock`, and its committed dialog policy (`HYPOTHESIS(dialog-choice-policy)`: OK notices, permit emissaries, accept cash gifts; every choice is logged). The reference must be reproducible: repeat, probe and loaded runs produce byte-identical SAVs and identical logged inputs. Until it is, making it so is the first blocker.
- The official score replays the original's recorded external inputs (farmer-clock reads `FARM_CLOCK`, dialog choices) into the port, which must make the same reads in the same kinds and counts. The default-clock score is always reported alongside as a second number.
- In-game dialog choices (accept/decline gifts, permit/refuse emissaries, OK notices) are game logic, not user decisions: choose the reference policy yourself, and port the effect of every option the references use. Varying the choice to exercise other branches is allowed; log each choice and do not ask the user.
- Every change must either advance the primary metric or remove the blocker currently stopping it. Raising any other count (checks, fields, records, pixels) is not progress on its own.
- Always work on the **first** divergence: the earliest update, and within it the earliest field the original writes, at which port and original differ. When it is fixed, run again, record the next divergence in STATUS.md and continue there.
- `make primary-metric UPDATES=9792` (6/6 full-year runs without refusal) must not regress. A fidelity fix that breaks it is not done.
- Original SAV pairs remain secondary evidence; a pair divergence that points to a wrong existing port is a blocker once the emulator path does not cover it.

## Unknowns and hypotheses

- When the original behavior is not fully proven, implement the best-supported reading anyway, mark it in code as `HYPOTHESIS(<id>)`, and list it in STATUS.md with its evidence and how it could be verified. Do not stop at an unknown.
- Hypotheses must never be reported as verified original behavior. Replace them with proven logic as evidence arrives; a hypothesis later contradicted by evidence is fixed, not defended.
- Labelled fallbacks that keep the primary path running (for example "no pending event") are allowed if they are hypotheses as above and the refusal mode remains selectable for tests.

## Time-boxing and escalation

- Spend at most one working day on a single blocker without moving the primary metric. Then stop and report to the user: what is known, what was tried, the concrete question, and the proposed hypothesis to continue with.
- Do not switch to side tracks while a blocker is open; escalate instead.
- Scope guard: a commit that adds more than ~500 lines of non-test code, or touches a frozen side track beyond a build fix, without moving the primary metric, needs the user's approval first. Stop and ask.

## Frozen side tracks

Until the primary metric reaches 6/6 at Stage 3, do not extend: CitySimulation, EMP1, native v6/v8 gameplay, `.emworld` checkpoints, CPU/Metal pixel parity, path/filesystem hardening, Market/House atomicity beyond what the primary path needs, and the `*_lab` components. Keep them building and their existing tests passing; fix them only when they break. `emu_spike/` is not frozen: it is the reference for the primary metric.

## Verification tiers

- **Inner loop (every change):** Release only, the tests touching the changed code, plus the primary-path run on the original corpus. No UBSan, no full regression, no new docs files per port. Keep this fast: if the primary-path run exceeds ~60 s, speeding it up (semantics unchanged, results identical) is allowed tooling work.
- **Milestone / before push:** Release and UBSan full regression, frozen golden files, user-data protection check.
- Do not add tests for code paths outside the primary path in the current phase.

## Data and repository rules

- Local App bundles may include a local `GameData` directory in `Contents/Resources/GameData` (and still honor `--data-root` or `EMPEROR_GAMEDATA_ROOT` overrides). Real-data tests read `EMPEROR_GAMEDATA_ROOT` and exit successfully with SKIP when unset; never alter the global environment.
- Never commit original assets or derivatives: sprites, atlases, pixel/hash dumps, screenshots, binaries, captures or game-code archives. Aggregate metrics and authored test source are allowed. Keep all user data read-only.
- STATUS.md is one screen: primary metric, current blocker, open hypotheses, next step. Details go in one document per format; do not add per-round reports or evidence JSON to docs/. Keep README.md. Preserve licenses and repository contribution metadata. Delete stale round reports via ordinary recoverable Git commits; never rewrite history or remove untracked user files/local task evidence.
- Use explicit path manifests for commits, normal main pushes and direct remote SHA verification. No force pushes. Do not turn a permission failure for one action into a ban on all data work.
