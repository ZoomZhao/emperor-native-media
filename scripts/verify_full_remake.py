#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""End-to-end verification suite for the native macOS Emperor remake."""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def run_step(name: str, cmd: list[str], env: dict[str, str]) -> dict:
    proc = subprocess.run(cmd, cwd=ROOT, env=env, capture_output=True, text=True)
    ok = proc.returncode == 0
    tail = (proc.stdout + "\n" + proc.stderr).strip().splitlines()[-8:]
    return {"name": name, "passed": ok, "returncode": proc.returncode, "tail": tail}


def main() -> int:
    env = dict(os.environ)
    data_root = env.get("EMPEROR_GAMEDATA_ROOT") or str(ROOT / "GameData")
    if Path(data_root).is_dir():
        env["EMPEROR_GAMEDATA_ROOT"] = data_root

    steps: list[dict] = []
    with tempfile.TemporaryDirectory(prefix="emperor-full-verify-") as tmp:
        # 1. Demolish & player building unit tests
        bin_pb = Path(tmp) / "test_player_building"
        steps.append(run_step(
            "player_building_and_demolish_tests",
            ["bash", "-lc", f"clang++ -std=c++20 -O2 -Wall -Wextra -Igame_lab game_lab/original_player_building_tests.cpp -o {bin_pb} && {bin_pb}"],
            env,
        ))
        # 2. All 27 monuments catalog loader test
        bin_mon = Path(tmp) / "test_monument_catalog"
        steps.append(run_step(
            "monument_catalog_27_tests",
            ["bash", "-lc", f"clang++ -std=c++20 -O2 -Wall -Wextra -Igame_lab game_lab/original_monument_catalog_tests.cpp -o {bin_mon} && {bin_mon}"],
            env,
        ))
        # 3. Military & Diplomacy engine tests
        bin_dip = Path(tmp) / "test_diplomacy_military"
        steps.append(run_step(
            "military_and_diplomacy_tests",
            ["bash", "-lc", f"clang++ -std=c++20 -O2 -Wall -Wextra -Igame_lab game_lab/original_diplomacy_military_tests.cpp -o {bin_dip} && {bin_dip}"],
            env,
        ))
        # 4. Make targets: app-surface-test, pak-native-test, building-update-test
        steps.append(run_step("app_surface_test", ["make", "app-surface-test"], env))
        steps.append(run_step("pak_native_test", ["make", "pak-native-test"], env))
        steps.append(run_step("building_update_test", ["make", "building-update-test"], env))
        # 5. Native macOS App bundle build
        app_dir = Path(tmp) / "app-build"
        env_app = dict(env, EMPEROR_BUILD_DIR=str(app_dir))
        steps.append(run_step("macos_app_bundle_build", ["/bin/sh", "game_lab/app/build.sh"], env_app))
        # 6. Primary metric regression gate (N=100; pass --full-year for N=9792)
        updates = "9792" if "--full-year" in sys.argv else "100"
        steps.append(run_step(f"primary_metric_N{updates}", ["make", "primary-metric", f"UPDATES={updates}"], env))

    all_passed = all(s["passed"] for s in steps)
    print(json.dumps({"passed": all_passed, "steps": steps}, indent=2, ensure_ascii=False))
    return 0 if all_passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
