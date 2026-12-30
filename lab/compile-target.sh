#!/usr/bin/env bash
set -euo pipefail
export ZIG_GLOBAL_CACHE_DIR="$PWD/zig-cache-global" ZIG_LOCAL_CACHE_DIR="$PWD/zig-cache-local"
for src in preset mini_libc main_adapter menu sysex target_m120; do
 python -m ziglang cc -target thumb-freestanding-eabi -mcpu=cortex_m4 -mfloat-abi=soft -Oz -std=c11 -ffreestanding -fno-stack-protector -fno-builtin -Wall -Werror -DNTS1_FREESTANDING -c "$src.c" -o "$src-target.o"
done
python -m ziglang ld.lld -T target.ld *-target.o -o target.elf
