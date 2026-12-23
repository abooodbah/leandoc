#!/usr/bin/env bash
# Checks that the linked Linux program holds no code that nothing calls, and
# offers none of its functions to other libraries:
#   bash tests/hosts/Test-LinuxBinary.sh BUILD/leandoc [nm]
# Works on the build's own program, before packaging strips its symbols.
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 ]]; then
  echo "Usage: Test-LinuxBinary.sh <leandoc> [nm]" >&2
  exit 2
fi
binary=$1
nm=${2:-nm}

symbols=$("$nm" --defined-only "$binary")
if ! grep -Eq ' [Tt] tinfl_decompress$' <<<"$symbols"; then
  echo "The program has no symbol table to check." >&2
  exit 1
fi
status=0
# LeanDoc reads ZIP files through a callback and never compresses, so
# miniz's compressor and heap helpers are never called.
unused=$(grep -E ' [Tt] (tdefl_compress|tdefl_init|tinfl_decompress_mem_to_heap)$' <<<"$symbols" || true)
if [[ -n $unused ]]; then
  printf 'The program holds functions that nothing calls:\n%s\n' "$unused" >&2
  status=1
fi
exported=$("$nm" -D --defined-only "$binary" | grep -cE ' T .*(leandoc|pugi|mz_|tinfl_|tdefl_)' || true)
if [[ $exported -ne 0 ]]; then
  echo "The program exports $exported of its own functions." >&2
  status=1
fi
[[ $status -eq 0 ]] && echo "LeanDoc Linux program check passed."
exit "$status"
