#!/usr/bin/env python3
"""Copy a verified self-authored App to a new version directory; no game data."""
from pathlib import Path
import argparse, hashlib, json, os, plistlib, shutil, subprocess

SCHEMA = 'EMPEROR_SELF_AUTHORED_APP_BUILD_V1'
FILES = {
    'Contents/Info.plist',
    'Contents/PkgInfo',
    'Contents/MacOS/EmperorApp',
    'Contents/Resources/LICENSE',
    'Contents/Resources/THIRD_PARTY_NOTICES.md',
    'Contents/Resources/README.md',
    'Contents/Resources/source-manifest.json',
    'Contents/_CodeSignature/CodeResources',
}
OPTIONAL_FILES = {
    'Contents/Resources/AppIcon.icns',
    'Contents/Resources/SelfAuthoredData/SelfAuthoredIcon.jpg',
    'Contents/Resources/SelfAuthoredData/TitleBackdrop.jpg',
    'Contents/Resources/SelfAuthoredData/VictoryBanner.jpg',
}
PLAY = '''Emperor: Rise of the Middle Kingdom (Native macOS) · 版本化交付

启动方式：
- Start.command：默认 CPU 启动路径（双击或终端运行）。
- Start-Metal.command：同一应用包的可选 Metal 渲染路径。
- 请保持本目录完整。应用、启动器与 release.json 使用相对路径，可整体移动；不会安装登录项。

外部数据目录（GameData）：
- 本交付包不包含任何原版游戏素材、存档或个人目录配置（original_data_bundled = false）。
- 首次启动可通过目录选择器指定合法拥有的原版 GameData 目录（含 DATA、Model 等子目录）。
- 也可在命令行传入 --data-root /absolute/owned/GameData，或设置当前进程的 EMPEROR_GAMEDATA_ROOT。
- 显式指定了无效路径时程序不会静默改用其他目录；请退出后重新指定正确路径。

原版历史战役与存档（.emworld）：
- 在启动器中选择历史朝代与战役任务即可开始游玩；支持建设、拆除、道路、农业、工业、商业、
  外交、军事、纪念碑与各项大臣顾问面板。
- 原版城市进度可保存为 .emworld 检查点文件并随时继续载入。
- 原版 GameData 目录始终按只读方式访问，不会被修改。

自绘原生城市模式（.encity）：
- 首页 → 新建原生城市… → 选择“数据通过”的空城来源（不勾开发选项为 v6；开发版为 v8）。
- 暂停时也可建设，1×/2×/4× 只调整墙钟速度。
- 使用新的 .encity 文件名保存，继续… 会核对原始来源与模型策略，不自动迁移旧档。

退出请使用菜单或 Cmd+Q；有未保存内容时请先另存或取消退出。
保留旧版本目录及对应存档以便回退。release.json 与包内 source-manifest.json 绑定本构建。
'''


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def verify_signature(app):
    x = subprocess.run(
        ['/usr/bin/codesign', '--verify', '--deep', '--strict', str(app)],
        capture_output=True, text=True,
    )
    if x.returncode:
        raise ValueError('strict App signature verification failed: ' + x.stderr.strip())


def validate_bundle(app):
    app = Path(app)
    if app.is_symlink() or not app.is_dir() or app.suffix != '.app':
        raise ValueError('regular .app directory required')
    if (app / 'Contents/Resources/GameData').exists():
        raise ValueError('refusing to package bundled GameData; build with EMPEROR_BUNDLE_GAMEDATA=none')
    files = {}
    for path in app.rglob('*'):
        if path.is_symlink():
            raise ValueError('symlink in App bundle')
        if path.is_file():
            name = path.relative_to(app).as_posix()
            if name.startswith('Contents/Resources/GameData/'):
                raise ValueError('refusing to package bundled GameData; build with EMPEROR_BUNDLE_GAMEDATA=none')
            if name not in FILES and name not in OPTIONAL_FILES:
                raise ValueError('unexpected bundle file: ' + name)
            files[name] = sha(path)
    if not FILES.issubset(files):
        raise ValueError('incomplete App metadata/executable/signature')
    info = plistlib.loads((app / 'Contents/Info.plist').read_bytes())
    if info.get('CFBundleExecutable') != 'EmperorApp':
        raise ValueError('unexpected executable')
    icon = info.get('CFBundleIconFile')
    if icon:
        icon_name = icon if icon.endswith('.icns') else icon + '.icns'
        if 'Contents/Resources/' + icon_name not in files:
            raise ValueError('declared App icon missing')
    manifest = json.loads((app / 'Contents/Resources/source-manifest.json').read_text())
    if manifest.get('schema') != SCHEMA or not manifest.get('sources_sha256') or not manifest.get('compiled_sources'):
        raise ValueError('missing production provenance')
    verify_signature(app)
    return files, manifest


def launcher(metal):
    return '''#!/bin/sh
set -u
native_release_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
native_app="$native_release_dir/EmperorApp.app/Contents/MacOS/EmperorApp"
if [ ! -f "$native_release_dir/release.json" ] || [ -f "$native_release_dir/DELIVERY-INCOMPLETE.txt" ] || [ ! -x "$native_app" ]; then
  printf '%s\n' 'This version is incomplete. Keep the App, launchers and release.json together.' >&2
  exit 2
fi
EMPEROR_NATIVE_METAL=''' + ('1' if metal else '0') + ''' "$native_app" "$@"
native_rc=$?
if [ "$native_rc" -ne 0 ]; then
  printf '%s\n' 'App did not start normally. See PLAY.txt; use --data-root with the correct original directory.' >&2
  if [ -t 0 ]; then printf '%s' 'Press Return to close: '; IFS= read -r native_reply || :; fi
fi
exit "$native_rc"
'''


def package(app, output):
    app = Path(app).absolute()
    provided = Path(output).absolute()
    root = Path(__file__).resolve().parents[1]
    if provided.is_symlink():
        raise FileExistsError('symlink delivery destination refused')
    output = provided.resolve()
    if output == root or root in output.parents:
        raise ValueError('release must be outside repository')
    if output == app.resolve() or app.resolve() in output.parents or output in app.resolve().parents:
        raise ValueError('delivery and source App must be separate')
    if output.exists() or output.is_symlink():
        raise FileExistsError('new unique version directory required')
    if not output.parent.is_dir():
        raise ValueError('existing delivery parent required')
    files, manifest = validate_bundle(app)
    # Exclusive reservation prevents replacement even if another process races.
    output.mkdir()
    target = output / 'EmperorApp.app'
    try:
        shutil.copytree(app, target, copy_function=shutil.copy2)
        copied, _ = validate_bundle(target)
        if copied != files:
            raise ValueError('copied App bytes differ')
        for name, metal in [('Start.command', False), ('Start-Metal.command', True)]:
            p = output / name
            p.write_text(launcher(metal))
            p.chmod(0o755)
        (output / 'PLAY.txt').write_text(PLAY)
        release = {
            'schema': 'EMPEROR_NATIVE_VERSIONED_DELIVERY_V1',
            'App': 'EmperorApp.app',
            'binary_sha256': files['Contents/MacOS/EmperorApp'],
            'production_files': len(manifest['sources_sha256']),
            'compiled_units': len(manifest['compiled_sources']),
            'bundle_files_sha256': files,
            'launchers_sha256': {n: sha(output / n) for n in ['Start.command', 'Start-Metal.command', 'PLAY.txt']},
            'original_data_bundled': False,
            'resource_root_saved': False,
            'default_rules': 6,
            'old_packages_overwritten': False,
            'packager_sha256': sha(__file__),
        }
        if validate_bundle(app)[0] != files:
            raise ValueError('source App changed during delivery')
        # Launchers refuse until this complete final receipt is atomically published.
        receipt = output / '.release-receipt.tmp'
        with receipt.open('x') as f:
            f.write(json.dumps(release, indent=2) + '\n')
            f.flush()
            os.fsync(f.fileno())
        os.link(receipt, output / 'release.json')
        receipt.unlink()
        return release
    except Exception as e:
        (output / 'DELIVERY-INCOMPLETE.txt').write_text('Not a verified release: ' + str(e) + '\n')
        raise


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--app', type=Path, required=True)
    p.add_argument('--output-dir', type=Path, required=True)
    a = p.parse_args()
    r = package(a.app, a.output_dir)
    print(json.dumps({
        'output': str(a.output_dir),
        'binary_sha256': r['binary_sha256'],
        'production_files': r['production_files'],
        'original_data_bundled': False,
    }))


if __name__ == '__main__':
    main()
