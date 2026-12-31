#!/usr/bin/env bash
set -euo pipefail

# 用法:
#   ./remove_dbgs.sh [installed_root]
# 默认清理 /opt/vcpkg/installed 下各目录中的 debug 安装目录。
# 会跳过 node_modules 内同名的 debug 包目录，避免误删。

ROOT="${1:-/opt/vcpkg/installed}"

if [[ ! -d "$ROOT" ]]; then
  echo "[remove_dbgs] not found: $ROOT" >&2
  exit 1
fi

found=0

# 优先/明确匹配 vcpkg triplet 下的 debug 目录（如 x64-linux/debug）
shopt -s nullglob
for d in "$ROOT"/*/debug; do
  [[ -d "$d" ]] || continue
  found=1
  echo "[remove_dbgs] deleting: $d"
  rm -rf -- "$d"
  echo "[remove_dbgs] deleted:  $d"
done

# 同时清理其他位置的 dbg 目录（如 tools/*/debug），但跳过 node_modules
while IFS= read -r -d '' d; do
  # 已在上面处理过的顶层 triplet/debug 跳过
  case "$d" in
    "$ROOT"/*/debug) continue ;;
  esac
  case "$d" in
    */node_modules/*) continue ;;
  esac
  found=1
  echo "[remove_dbgs] deleting: $d"
  rm -rf -- "$d"
  echo "[remove_dbgs] deleted:  $d"
done < <(find "$ROOT" -type d -name debug -print0)

if [[ "$found" -eq 0 ]]; then
  echo "[remove_dbgs] no debug dirs under: $ROOT"
fi
