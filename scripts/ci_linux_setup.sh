#!/usr/bin/env bash
set -euo pipefail

sudo apt-get update -qq
sudo apt-get install -y -qq ninja-build xorg-dev mesa-vulkan-drivers libvulkan1 vulkan-tools

ICD=$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' -print -quit)
[ -n "$ICD" ] || { echo "ci-linux-setup: FAIL — lavapipe не установлен"; exit 1; }
SUMMARY=$(VK_ICD_FILENAMES="$ICD" vulkaninfo --summary 2>&1 || true)
grep -qi 'llvmpipe\|lavapipe' <<<"$SUMMARY" || {
    echo "$SUMMARY"
    echo "ci-linux-setup: FAIL — lavapipe не отвечает"
    exit 1
}
echo "VK_ICD_FILENAMES=$ICD" >>"$GITHUB_ENV"
