# Mission and working rules

Build a complete, playable native macOS port of *Emperor: Rise of the Middle Kingdom* using users' legally owned original data. Original city fidelity reached **6/6 across Stages 1–4** (30/30 recorded checkpoints) and **6/6** full-year playback (`make primary-metric UPDATES=9792`); current work focuses on full campaign playability, natural playthroughs, native macOS UI/controls parity, and closing remaining fidelity hypotheses without regressing existing gates.

## Regression gates and fidelity baseline

- **Fidelity baseline:** `make primary-metric UPDATES=9792` (**6/6** full-year runs without refusal) and recorded fidelity Stages 1–4 (**6/6**, 30/30 checkpoints) must not regress.
- **Canonical reference:** When comparing against original behavior, references come from `emu_spike/scripts/reference.py` with the DATA1024 EXE (SHA-256 `0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`), `--fixed-clock`, and its committed dialog policy (`HYPOTHESIS(dialog-choice-policy)`: OK notices, permit emissaries, accept cash gifts; every choice is logged). Report default-clock scores alongside recorded scores.
- **In-game dialog choices** (accept/decline gifts, permit/refuse emissaries, OK notices) are game logic, not user decisions: choose the policy yourself, port the effect of every branch used, and log each choice without asking the user.
- **First-divergence discipline:** When debugging a fidelity or simulation divergence, always work on the earliest update and earliest differing field, then re-run and continue from the next divergence.
- **Playability gates:** Preserve `campaign-opening-test` (31/31), `campaign-all-missions-test` (68/68), `return-city-test` (6/6), `dynasty-buildings-test` (23/23), `special-buildings-test` (8/8), natural playthrough tests, `--playable-ui-window-test`, and `.emworld` Release/UBSan golden compatibility.

## Unknowns and hypotheses

- When original behavior is not fully proven, implement the best-supported reading, mark it in code as `HYPOTHESIS(<id>)`, and list it in `STATUS.md` with its evidence and how it can be verified. Do not stop at an unknown.
- Never report hypotheses, test-seeded transitions, or synthetic fixtures as verified original behavior or natural campaign completion. Replace hypotheses with proven logic as evidence arrives; fix contradicted hypotheses rather than defending them.
- Labelled fallbacks that keep gameplay running are allowed when marked as hypotheses and when refusal mode remains selectable for tests.

## Time-boxing and escalation

- Spend at most one working day on a single stuck blocker without meaningful progress. Then stop and report to the user: what is known, what was tried, the concrete question, and the proposed hypothesis to continue with.

## Verification tiers

- **Inner loop (every change):** Release build, targeted tests touching the changed code, and fast primary-path sanity checks.
- **Milestone / before push:** Release and UBSan `.emworld` checkpoint regression (including frozen goldens), `make primary-metric UPDATES=9792`, campaign/UI acceptance suites, and user-data protection check.

## Data and repository rules

- Local App bundles may include a local `GameData` directory in `Contents/Resources/GameData` (and still honor `--data-root` or `EMPEROR_GAMEDATA_ROOT` overrides). Real-data tests read `EMPEROR_GAMEDATA_ROOT` and exit successfully with SKIP when unset; never alter the global environment.
- Never commit original assets or derivatives to Git: sprites, atlases, pixel/hash dumps, screenshots, binaries, captures, or game-code archives. Aggregate metrics and authored test source are allowed. Keep `GameData` and user saves read-only.
- Keep the top of `STATUS.md` concise (current metrics, open hypotheses, next step) and put format details in one document per format; do not add per-round report files or evidence JSON to `docs/`. Keep `README.md`, licenses, and contribution metadata intact.
- Use explicit path manifests for commits, normal `main` pushes, and direct remote SHA verification. Never force-push or rewrite history, and never delete untracked user files or local task evidence.
