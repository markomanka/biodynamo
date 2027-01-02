#!/usr/bin/env bash
# -----------------------------------------------------------------------------
#
# Copyright (C) 2021 CERN & University of Surrey for the benefit of the
# BioDynaMo collaboration. All Rights Reserved.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
#
# See the LICENSE file distributed with this work for details.
# See the NOTICE file distributed with this work for additional information
# regarding copyright ownership.
#
# -----------------------------------------------------------------------------
#
# This file: Copyright (C) 2026 markomanka. Written for the BioDynaMo
# skunkworks fork (https://github.com/markomanka/biodynamo) and licensed under
# the Apache License, Version 2.0. The header above is kept because
# BioDynaMo's repository checks require it on every source file.
#
# Describes every demo's agents and behaviors to abm-io and compiles the check
# that each agent class can be written and read (bdm_abmio_descriptions in
# cmake/BioDynaMo.cmake). Nothing is run, and nothing else of the demos is
# compiled.
#
# usage: . <BioDynaMo built with -Dabmio=ON>/bin/thisbdm.sh
#        test/abmio-demos.sh <folder for the builds and logs> [demo...]

set -uo pipefail

if [ $# -lt 1 ] || [ -z "${BDMSYS:-}" ]; then
  echo "usage: source thisbdm.sh, then $0 <folder> [demo...]" >&2
  exit 2
fi

# Demos that do not pass, with the reason in CI-COVERAGE.md. One that passes
# again fails this script, so that it is taken off the list.
export KNOWN_FAILURES=" binding_cells "
# sbml_integration needs libRoadRunner, which the environment does not have.
LEFT_OUT=" sbml_integration "

export DEMOS="$(cd "$(dirname "$0")/../demo" && pwd)"
mkdir -p "$1"
export OUT="$(cd "$1" && pwd)"
shift

check() {
  local demo=$1 build="$OUT/$1" log="$OUT/$1.log" object result=failed
  rm -rf "$build"
  if cmake -G Ninja -S "$DEMOS/$demo" -B "$build" -DCMAKE_BUILD_TYPE=Release > "$log" 2>&1; then
    object=$(ninja -C "$build" -t targets all | sed -n 's/^\(.*abmio_check\.cc\.o\): .*/\1/p')
    if [ -n "$object" ] && cmake --build "$build" --target "$object" >> "$log" 2>&1; then
      result=passed
    fi
  fi
  if [[ "$KNOWN_FAILURES" == *" $demo "* ]]; then
    if [ $result = passed ]; then
      echo "UNEXPECTED: $demo passes; take it off the list of known failures"
      return 1
    fi
    echo "known failure: $demo"
  elif [ $result = failed ]; then
    echo "FAILED: $demo"
    grep -E ' error: |^abm-gen: /|CMake Error' "$log" | head -5
    return 1
  else
    echo "passed: $demo"
  fi
}
export -f check

if [ $# -eq 0 ]; then
  for f in "$DEMOS"/*/CMakeLists.txt; do
    demo=$(basename "$(dirname "$f")")
    [[ "$LEFT_OUT" == *" $demo "* ]] || set -- "$@" "$demo"
  done
fi
# Each check takes about 1 GB of memory.
printf '%s\n' "$@" | xargs -P "${JOBS:-2}" -I{} bash -c 'check {}'
