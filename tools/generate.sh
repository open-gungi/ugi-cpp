#!/usr/bin/env bash
# Makes generated/ from spec/ugi.types.schema.json, or another folder if one is named.
# Needs jq, quicktype 23 and clang-format. `nix run .#generate` brings them all.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-$root/generated}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

jq -f "$root/tools/schema_for_quicktype.jq" "$root/spec/ugi.types.schema.json" >"$work/schema.json"

generate() {
  quicktype --quiet --lang c++ --src-lang schema --src "$work/schema.json#/\$defs/" \
    --namespace ugi --no-boost --hide-null-optional --code-format with-struct \
    --type-style pascal-case --member-style underscore-case --enumerator-style underscore-case \
    --const-style west-const --include-location global-include "$@"
}

header() {
  echo "// Made by quicktype from spec/ugi.types.schema.json with tools/generate.sh. Do not edit."
  echo "// The sections named here are those of spec/ugi.md."
  echo
  echo "#pragma once"
  echo
}

mkdir -p "$out/public/ugi" "$out/private"

# The types: every member gets a value from the start, and the other names for strings and maps at
# the end are left out.
generate --just-types --out "$work/types.hpp"
{
  header
  printf '#include <%s>\n' cstdint map optional string variant vector
  echo
  echo "// Visible outside of a shared library."
  echo "#if defined(__GNUC__) && !defined(_WIN32)"
  echo "#pragma GCC visibility push(default)"
  echo "#endif"
  echo
  echo "namespace ugi {"
  sed -e '/^#/d' -e '/^namespace ugi {/,$d' \
    -e 's/^\(    [^ *].*\);$/\1{};/' \
    -e 's/int64_t/std::int64_t/g' \
    -e 's/option_default/default_value/g' "$work/types.hpp"
  echo "}  // namespace ugi"
  echo
  echo "#if defined(__GNUC__) && !defined(_WIN32)"
  echo "#pragma GCC visibility pop"
  echo "#endif"
} >"$out/public/ugi/types.hpp"

# To and from JSON: for the library alone, which checks a value before it reads it.
mkdir "$work/json"
generate --source-style multi-source --out "$work/json/all.hpp"
{
  header
  echo "#include <nlohmann/json.hpp>"
  echo "#include <ugi/types.hpp>"
  cat "$work/json/helper.hpp" "$work/json/Generators.hpp" |
    sed -e '/^#include/d' -e '/^#pragma/d' -e '/^\/\//d' \
      -e 's/option_default/default_value/g'
} >"$out/private/types_json.hpp"

clang-format -i --style="file:$root/.clang-format" "$out/public/ugi/types.hpp" "$out/private/types_json.hpp"
