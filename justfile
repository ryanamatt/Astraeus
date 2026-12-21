set default-list := true
set shell := ["bash", "-euo", "pipefail", "-c"]

# --- Build ---

# Build everything, or one module (e.g. `just build time`)
[group('build')]
build module="":
    ./tools/build.sh {{module}}

# Optimized build
[group('build')]
release:
    ./tools/build.sh --release

# Wipe build/ and rebuild from scratch
[group('build')]
rebuild:
    ./tools/build.sh --clean

# Remove build/
[group('build')]
clean:
    rm -rf build

# --- Run ---

# Run the dev build from the repo (extra args go to wisp, e.g. `just run -d run`)
[group('run')]
run *args:
    ./tools/run.sh {{args}}

# Build, then run
[group('run')]
dev *args: build
    ./tools/run.sh {{args}}

# --- Test ---

# Build, then run the tests (extra args go to ctest, e.g. `just test -R args`)
[group('test')]
test *args: build
    ctest --test-dir "${BUILD_DIR:-build}" --output-on-failure --no-tests=error {{args}}

# --- Quality ---

# Run Format or Check Formatting
[group('quality')]
[arg("check", long="check", value="--check")]
format check="":
    ./tools/format.sh {{ check }}

# Run clang-tidy on src/, or on files/dirs (e.g. `just lint src/cli src/app/main.cpp`); add `--check` to fail on warnings
[group('quality')]
lint *args: build
    ./tools/lint.sh {{args}}

# Run's clang-tidy without building
[group('quality')]
lint-only *args:
    ./tools/lint.sh {{args}}

# Run qmlformat or check QML formatting
[group('quality')]
[arg("check", long="check", value="--check")]
qml-format check="":
    ./tools/qmlformat.sh {{ check }}

# Run qmllint on qml/, or on files/dirs; add `--check` to fail on warnings
[group('quality')]
qml-lint *args: build
    ./tools/qmllint.sh {{args}}

# Run qmllint without building
[group('quality')]
qml-lint-only *args:
    ./tools/qmllint.sh {{args}}

# Run qmllint and lint
[group('quality')]
lint-all *args: build
    ./tools/lint.sh {{args}}
    ./tools/qmllint.sh {{args}}

