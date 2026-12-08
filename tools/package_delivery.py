"""Package MazeLab generation, solving, full GUI source and Windows runtime."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT).decode('utf-8').strip()


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding='utf-8', newline='\n')


def copy(source, destination, origins):
    if source.is_dir():
        for child in sorted(source.rglob('*')):
            if child.is_file():
                copy(child, destination / child.relative_to(source), origins)
    else:
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)
        origins[str(destination)] = source.relative_to(ROOT).as_posix()


def archive(folder, commit, tag, origins):
    files = {p.relative_to(folder).as_posix(): {'sha256': sha(p), 'bytes': p.stat().st_size,
             'source': origins.get(str(p), 'generated or deployed dependency')}
             for p in sorted(folder.rglob('*')) if p.is_file()}
    write(folder / 'PACKAGE_MANIFEST.json', json.dumps({'source_commit': commit, 'tag': tag,
          'source_dirty': bool(git('status', '--porcelain')), 'files': files}, ensure_ascii=False, indent=2))
    output = folder.with_suffix('.zip')
    with zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for p in sorted(folder.rglob('*')):
            if p.is_file():
                z.write(p, (Path(folder.name) / p.relative_to(folder)).as_posix())
    with zipfile.ZipFile(output) as z:
        if z.testzip() is not None:
            raise RuntimeError('ZIP CRC failed')
        for name, info in files.items():
            if hashlib.sha256(z.read(folder.name + '/' + name)).hexdigest() != info['sha256']:
                raise RuntimeError('ZIP hash failed: ' + name)
    print('Created:', output.name, output.stat().st_size, 'bytes', flush=True)
    return {'file': str(output), 'sha256': sha(output), 'bytes': output.stat().st_size}


def cmake(module, suites):
    result = '''cmake_minimum_required(VERSION 3.20)
project(MazeLabModule LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
file(GLOB_RECURSE module_sources CONFIGURE_DEPENDS src/*.cpp deps/src/*.cpp)
add_library(MazeModule ${module_sources})
target_include_directories(MazeModule PUBLIC src deps/src)
target_compile_definitions(MazeModule PRIVATE MAZELAB_BUILD_TYPE="$<CONFIG>" MAZELAB_HOST_SYSTEM="${CMAKE_HOST_SYSTEM_NAME}")
if(MSVC)
    target_compile_options(MazeModule PUBLIC /utf-8)
endif()
'''
    if module == 'Solving':
        result += '''find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(FIXTURE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/Fixtures.h")
add_custom_command(OUTPUT "${FIXTURE_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/generate_fixture_header.py"
        "${FIXTURE_HEADER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/search_cases.maze.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mechanics_cases.maze.json"
    DEPENDS tests/generate_fixture_header.py tests/fixtures/search_cases.maze.json tests/fixtures/mechanics_cases.maze.json)
add_custom_target(fixtures DEPENDS "${FIXTURE_HEADER}")
add_executable(mazelab_benchmark tools/run_benchmark.cpp)
add_dependencies(mazelab_benchmark fixtures)
target_include_directories(mazelab_benchmark PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(mazelab_benchmark PRIVATE MazeModule)
target_compile_definitions(mazelab_benchmark PRIVATE MAZELAB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
'''
    result += 'if(BUILD_TESTING)\n'
    for suite in suites:
        result += f'''    add_executable(test_{suite} tests/test_{suite}.cpp)
    target_link_libraries(test_{suite} PRIVATE MazeModule)
    target_include_directories(test_{suite} PRIVATE tests "${{CMAKE_CURRENT_BINARY_DIR}}/generated")
    target_compile_definitions(test_{suite} PRIVATE MAZELAB_SOURCE_DIR="${{CMAKE_CURRENT_SOURCE_DIR}}" MAZELAB_LAYOUT_CAPTURE_DIR="${{CMAKE_CURRENT_BINARY_DIR}}/layout-checks")
    add_test(NAME test_{suite} COMMAND test_{suite})
'''
        if module == 'Solving':
            result += f'    add_dependencies(test_{suite} fixtures)\n'
    return result + 'endif()\n'


def module_source(base, module, commit, tag):
    folder = base / ('MazeLab-' + module + '-Source')
    folder.mkdir(parents=True)
    origins = {}
    primary = ['common', 'generation'] if module == 'Generation' else ['common', 'search', 'lab']
    dependencies = ['search'] if module == 'Generation' else ['generation']
    for name in primary:
        copy(ROOT / 'src' / name, folder / 'src' / name, origins)
    for name in dependencies:
        copy(ROOT / 'src' / name, folder / 'deps/src' / name, origins)
    for name in ['MazeWorkflow.h', 'MazeWorkflow.cpp']:
        copy(ROOT / 'src/app' / name, folder / 'deps/src/app' / name, origins)
    suites = ['union_find', 'min_heap', 'generation', 'layout'] if module == 'Generation' else ['search', 'mechanics', 'benchmark']
    for suite in suites:
        copy(ROOT / f'tests/test_{suite}.cpp', folder / f'tests/test_{suite}.cpp', origins)
    copy(ROOT / 'tests/TestSupport.h', folder / 'tests/TestSupport.h', origins)
    copy(ROOT / 'data', folder / 'data', origins)
    docs = ['generation_design.md', 'test_records_A.md', 'layout_progression.md'] if module == 'Generation' else ['search_design.md', 'test_records_B.md', 'performance_analysis.md']
    for name in [*docs, 'interface_contract.md']:
        copy(ROOT / 'docs' / name, folder / 'docs' / name, origins)
    if module == 'Solving':
        copy(ROOT / 'tests/fixtures', folder / 'tests/fixtures', origins)
        copy(ROOT / 'tests/generate_fixture_header.py', folder / 'tests/generate_fixture_header.py', origins)
        copy(ROOT / 'tools/run_benchmark.cpp', folder / 'tools/run_benchmark.cpp', origins)
    write(folder / 'CMakeLists.txt', cmake(module, suites))
    write(folder / 'README.md', f'''# MazeLab {module} source

Tag: {tag}; source commit: {commit}.

Primary module code is in src/. Identical-version cross-module dependencies are in deps/src/.
Generation depends on search + MazeWorkflow for full-state validation. Solving depends on generation
(including shared MinHeap) + MazeWorkflow for benchmarks. Dependency copies do not change code ownership.

Build requirements: C++17 and CMake 3.20+. No Qt required. {'Python 3 is required for fixture generation.' if module == 'Solving' else 'No Python required for this package.'}

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Other platforms may choose another C++17 CMake generator.
Tests: {', '.join(suites)}. Full GUI source includes the complete project and all 12 suites.
{'Benchmark CLI: build/Release/mazelab_benchmark.exe results search' if module == 'Solving' else ''}

PACKAGE_MANIFEST.json records exact hashes and original repository paths.
''')
    return archive(folder, commit, tag, origins)


def full_source(base, commit, tag):
    folder = base / 'MazeLab-GUI-Source'
    folder.mkdir(parents=True)
    origins = {}
    files = subprocess.check_output(['git', 'ls-files', '-c', '-o', '--exclude-standard', '-z'], cwd=ROOT).decode('utf-8').split('\0')
    for name in sorted(set(files)):
        if name and (ROOT / name).is_file():
            copy(ROOT / name, folder / name, origins)
    write(folder / 'PACKAGE_README.md', f'''# Complete MazeLab GUI source

{tag}; commit {commit}. Full integrated project, excluding .git, build output and the Qt SDK.
Install VS2022 C++, CMake, Python 3 and Qt 6 MSVC 2022 x64. Use your actual Qt SDK path:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\\tools\\build_gui.ps1 -QtPrefixPath 'C:\\Qt\\6.12.1\\msvc2022_64'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\\tools\\run_gui.ps1
```

The separate Windows x64 package runs without development tools.
''')
    return archive(folder, commit, tag, origins)


def runtime(base, commit, tag, build):
    folder = base / 'MazeLab-Windows-x64'
    folder.mkdir(parents=True)
    shutil.copy2(build / 'Release/MazeLab.exe', folder / 'MazeLab.exe')
    manifest = json.loads((ROOT / 'build-tools/gui-toolchain.json').read_text(encoding='utf-8-sig'))
    qt = ROOT / manifest['qtPrefixRelative']
    env = dict(os.environ)
    env['PATH'] = str(qt / 'bin') + os.pathsep + env.get('PATH', '')
    result = subprocess.run([str(qt / 'bin/windeployqt.exe'), '--release', '--compiler-runtime',
        '--no-translations', str(folder / 'MazeLab.exe')], env=env, capture_output=True, text=True, errors='replace')
    write(base.parent / 'qt-deployment.log', result.stdout + result.stderr)
    if result.returncode:
        raise RuntimeError('windeployqt failed; see qt-deployment.log')
    vswhere = Path(os.environ.get('ProgramFiles(x86)', 'C:/Program Files (x86)')) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    vs = Path(subprocess.check_output([str(vswhere), '-latest', '-version', '[17.0,18.0)', '-products', '*', '-property', 'installationPath']).decode().strip())
    redists = sorted((vs / 'VC/Redist/MSVC').glob('*/x64/Microsoft.VC143.CRT'),
        key=lambda p: tuple(int(v) for v in p.parents[1].name.split('.')))
    if not redists:
        raise FileNotFoundError('MSVC x64 CRT redistributable directory not found')
    for p in redists[-1].glob('*.dll'):
        shutil.copy2(p, folder / p.name)
    origins = {}
    copy(ROOT / 'data', folder / 'data', origins)
    copy(ROOT / 'assets/fonts/OFL.txt', folder / 'licenses/PixelifySans-OFL.txt', origins)
    write(folder / 'qt.conf', '[Paths]\nPrefix=.\nPlugins=.\n')
    (folder / 'Start MazeLab.cmd').write_bytes(b'@echo off\r\ncd /d "%~dp0"\r\nstart "" "%~dp0MazeLab.exe"\r\n')
    write(folder / 'README.txt', f'''MazeLab {tag} - Windows x64
Commit: {commit}

Extract the whole folder. Double-click Start MazeLab.cmd or MazeLab.exe.
Keep DLLs, plugins, data and qt.conf together. No Qt SDK or PowerShell scripts required to run.
The default maze, font and floor atlas are embedded in the executable.

Explore: WASD / arrows, New Maze, Restart, Hint.
Lab: choose an algorithm, Run, then Play / Pause / Step / Reset / Seek.
New Maze: true Kruskal / Prim generation, Settings, Details, Use selected maze.

This version is a 2D maze application. Recursive searches retain their resource guards.
Qt {manifest['qtVersion']}: https://www.qt.io/ and https://code.qt.io/cgit/qt/qtbase.git/
Font license: licenses/PixelifySans-OFL.txt. Full source: MazeLab-GUI-Source.zip.
''')
    return archive(folder, commit, tag, origins)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--tag', default='v2026.12.08')
    parser.add_argument('--build-directory', type=Path, default=ROOT / 'build-gui')
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists():
        raise SystemExit('Output exists; choose a fresh delivery directory')
    output.mkdir(parents=True)
    commit = git('rev-parse', 'HEAD')
    artifacts = [module_source(output / '01_Generation', 'Generation', commit, args.tag),
                 module_source(output / '02_Solving', 'Solving', commit, args.tag),
                 full_source(output / '03_GUI', commit, args.tag),
                 runtime(output / '03_GUI', commit, args.tag, args.build_directory.resolve())]
    for item in artifacts:
        item['file'] = Path(item['file']).relative_to(output).as_posix()
    write(output / 'release_manifest.json', json.dumps({'tag': args.tag, 'source_commit': commit,
        'source_dirty': bool(git('status', '--porcelain')), 'artifacts': artifacts}, ensure_ascii=False, indent=2))
    write(output / 'SHA256SUMS.txt', ''.join(a['sha256'] + '  ' + a['file'] + '\n' for a in artifacts))
    write(output / 'README.md', f'''# MazeLab {args.tag}

01_Generation: generation source/tests.\n02_Solving: solving/benchmark source/tests.\n03_GUI: full GUI source and Windows x64 runtime.

Source commit: {commit}. See each package README and PACKAGE_MANIFEST.json.
Repository: https://github.com/Aquyue/MazeLab/tree/feature/gui-integration
''')
    print('Delivery ready:', output, flush=True)


if __name__ == '__main__':
    main()
