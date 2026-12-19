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


def compile_and_run_cpp(name: str, source: str, binary: Path, env: dict[str, str]) -> list[dict]:
    compile_step = run_step(
        f"{name}_compile",
        [
            "/usr/bin/clang++", "-std=c++17", "-O2", "-Wall", "-Wextra",
            "-Igame_lab", source, "-o", str(binary),
        ],
        env,
    )
    if not compile_step["passed"]:
        return [compile_step]
    return [compile_step, run_step(name, [str(binary)], env)]


def main() -> int:
    env = dict(os.environ)
    data_root = env.get("EMPEROR_GAMEDATA_ROOT") or str(ROOT / "GameData")
    if Path(data_root).is_dir():
        env["EMPEROR_GAMEDATA_ROOT"] = data_root

    steps: list[dict] = []
    with tempfile.TemporaryDirectory(prefix="emperor-full-verify-") as tmp:
        tmp_path = Path(tmp)
        # 1. Demolish & player building unit tests
        steps.extend(compile_and_run_cpp(
            "player_building_and_demolish_tests",
            "game_lab/original_player_building_tests.cpp",
            tmp_path / "test_player_building",
            env,
        ))
        # 2. All 27 monuments catalog loader test
        steps.extend(compile_and_run_cpp(
            "monument_catalog_27_tests",
            "game_lab/original_monument_catalog_tests.cpp",
            tmp_path / "test_monument_catalog",
            env,
        ))
        # 3. Military & Diplomacy engine tests
        steps.extend(compile_and_run_cpp(
            "military_and_diplomacy_tests",
            "game_lab/original_diplomacy_military_tests.cpp",
            tmp_path / "test_diplomacy_military",
            env,
        ))
        # 4. Icon pipeline and release packager unit tests
        steps.append(run_step(
            "create_app_icon_tests",
            ["/usr/bin/python3", "-I", "-B", "scripts/create_app_icon_tests.py", "-v"],
            env,
        ))
        steps.append(run_step(
            "package_native_release_tests",
            ["/usr/bin/python3", "-I", "-B", "scripts/package_native_release_tests.py", "-v"],
            env,
        ))
        # 5. Make targets: app-surface-test, pak-native-test, building-update-test
        steps.append(run_step("app_surface_test", ["make", "app-surface-test"], env))
        steps.append(run_step("pak_native_test", ["make", "pak-native-test"], env))
        steps.append(run_step("building_update_test", ["make", "building-update-test"], env))
        # 6. Native macOS App bundle build (without copying GameData into /tmp)
        app_dir = tmp_path / "app-build"
        env_app = dict(env, EMPEROR_BUILD_DIR=str(app_dir), EMPEROR_BUNDLE_GAMEDATA="none")
        steps.append(run_step("macos_app_bundle_build", ["/bin/sh", "game_lab/app/build.sh"], env_app))
        # 7. Primary metric regression gate (N=100; pass --full-year for N=9792)
        updates = "9792" if "--full-year" in sys.argv else "100"
        steps.append(run_step(f"primary_metric_N{updates}", ["make", "primary-metric", f"UPDATES={updates}"], env))

    all_passed = all(s["passed"] for s in steps)
    print(json.dumps({"passed": all_passed, "steps": steps}, indent=2, ensure_ascii=False))
    return 0 if all_passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
