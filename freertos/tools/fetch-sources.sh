#!/bin/sh
# fetch-sources.sh - download the sources the code builds against into
# third_party/ (not committed) and check that they are the pinned ones.
#   sh tools/fetch-sources.sh
# Git sources are pinned by tag and commit; a mismatch stops the
# script. The ST PDFs are updated in place by ST: a different
# checksum is a warning (the book cites the revisions listed below).
set -eu
BOOK=$(cd "$(dirname "$0")/.." && pwd)
TP="$BOOK/third_party"
mkdir -p "$TP/docs"

clone() {  # url tag commit dir [sparse paths...]
    url=$1 tag=$2 commit=$3 dir=$4
    shift 4
    if [ ! -d "$TP/$dir" ]; then
        echo "fetching $dir $tag"
        git -c advice.detachedHead=false clone -q --depth 1 --branch "$tag" --filter=blob:none \
            --sparse "$url" "$TP/$dir"
        git -C "$TP/$dir" sparse-checkout set "$@"
    fi
    test "$(git -C "$TP/$dir" rev-parse HEAD)" = "$commit" || {
        echo "ERROR: third_party/$dir is not at $commit" >&2; exit 1; }
}

fetch() {  # url file sha256 strict|warn
    if [ ! -f "$2" ]; then
        echo "fetching $1"
        curl -fsSL -A "Mozilla/5.0" -o "$2" "$1"
    fi
    got=$(sha256sum "$2" | cut -d' ' -f1)
    if [ "$got" != "$3" ]; then
        if [ "$4" = strict ]; then
            echo "ERROR: $2: sha256 $got, expected $3" >&2
            exit 1
        fi
        echo "WARNING: $2 is a different revision (sha256 $got)" >&2
    fi
}

# FreeRTOS kernel V11.3.3 (MIT).
clone https://github.com/FreeRTOS/FreeRTOS-Kernel V11.3.3 \
    89592801dd8b73329a7583719b7e3567b50910e5 FreeRTOS-Kernel \
    include portable/GCC/ARM_CM4F portable/MemMang
# ST device header for the STM32F407 (Apache-2.0): register names and
# addresses only, no HAL.
clone https://github.com/STMicroelectronics/cmsis-device-f4 v2.6.12 \
    8c79dcf2f1d866d139a5d66240083ae6194b6dd1 cmsis-device-f4 Include
# Arm CMSIS 5.9.0 core headers (Apache-2.0): NVIC, SysTick, SCB.
clone https://github.com/ARM-software/CMSIS_5 5.9.0 \
    2b7495b8535bdcb306dac29b9ded4cfb679d7e5c CMSIS_5 CMSIS/Core/Include
