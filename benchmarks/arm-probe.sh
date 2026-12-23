#!/usr/bin/env bash
# Cross-compile only; no firmware link, device I/O or hardware timing.
set -euo pipefail

cxx=${ARM_CXX:-arm-none-eabi-g++}
size=${ARM_SIZE:-arm-none-eabi-size}
nm=${ARM_NM:-arm-none-eabi-nm}
out=${QSTEP_ARM_PROBE_DIR:-build/arm-probe}
mkdir -p "$out"
"$cxx" --version

common=(-std=c++23 -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -Iinclude)
for target in m0plus m4f; do
  if [[ "$target" = m0plus ]]; then
    flags=(-mcpu=cortex-m0plus -mthumb -mfloat-abi=soft)
  else
    flags=(-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
  fi
  "$cxx" "${common[@]}" "${flags[@]}" -Os -c benchmarks/arm-contracts.cpp \
    -o "$out/$target-contracts.o"
  for opt in Os O2; do
    for method in q_format scaled range dynamic; do
      object="$out/$target-$opt-$method.o"
      "$cxx" "${common[@]}" "${flags[@]}" "-$opt" \
        "-DQSTEP_PROBE_METHOD=qstep::method::$method" \
        -c benchmarks/probe.cpp -o "$object"
      sections=$("$size" -A "$object" | awk '
        /^\.text/ { text += $2 }
        /^\.rodata/ { ro += $2 }
        /^\.data/ { data += $2 }
        /^\.bss/ { bss += $2 }
        END { printf "%d %d %d %d", text, ro, data, bss }
      ')
      echo "QSTEP_ARM $target $opt $method $sections"
      unresolved=$("$nm" -u "$object")
      printf '%s\n' "$unresolved"
      if grep -Eq '(^|[[:space:]])(malloc|calloc|realloc|free|_Zn[a-zA-Z0-9_]+|_Zd[la][a-zA-Z0-9_]*|__cxa_throw|__gxx_personality_v0|__dynamic_cast)$' <<< "$unresolved"; then
        echo "Unexpected allocation, exception or RTTI helper in cost probe" >&2
        exit 1
      fi
    done
  done
done
