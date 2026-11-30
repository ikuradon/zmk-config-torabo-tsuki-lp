#!/usr/bin/env bash
# Run every formatter check and linter used in CI. Needs uv and Node.js.
# Pass --fix to rewrite files instead of only checking them.
set -euo pipefail

cd "$(dirname "$0")/.."

fix=false
if [ "${1:-}" = "--fix" ]; then
  fix=true
fi

uvx() {
  command uvx --quiet "$@"
}

mapfile -t dts_files < <(git ls-files '*.dts' '*.dtsi' '*.overlay' '*.keymap')
mapfile -t c_files < <(git ls-files '*.c' '*.h')
mapfile -t py_files < <(git ls-files '*.py')
mapfile -t prettier_files < <(git ls-files '*.md' '*.json' '*.yml' '*.yaml')

if ${fix}; then
  python3 scripts/dts-fmt.py "${dts_files[@]}"
  uvx clang-format@19.1.7 -i "${c_files[@]}"
  uvx ruff@0.17.6 format "${py_files[@]}"
  npx --yes prettier@3.10.1 --write "${prettier_files[@]}"
fi

echo "== dts-fmt"
python3 scripts/dts-fmt.py --check "${dts_files[@]}"
echo "== clang-format"
uvx clang-format@19.1.7 --dry-run --Werror "${c_files[@]}"
echo "== ruff"
uvx ruff@0.17.6 format --check "${py_files[@]}"
uvx ruff@0.17.6 check "${py_files[@]}"
echo "== prettier"
npx --yes prettier@3.10.1 --check "${prettier_files[@]}"
echo "== yamllint"
uvx yamllint@1.38.0 --strict .
echo "== actionlint"
uvx --from actionlint-py@1.7.12.25 --with shellcheck-py actionlint
echo "== shellcheck"
uvx --from shellcheck-py shellcheck scripts/*.sh
echo "== editorconfig-checker"
uvx --from editorconfig-checker@3.11.1 ec
echo "All checks passed."
