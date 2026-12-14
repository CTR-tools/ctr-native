#!/bin/sh
set -eu
task_gcc=$1
task_prefix=$2
task_baseline=${3:-$task_prefix}
task_tests=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
task_out=$(mktemp -d)
echo "Data-sections smoke outputs: $task_out"

task_compile()
{
    task_lane=$1; task_bin=$2; shift 2
    mkdir "$task_out/$task_lane"
    (cd "$task_out/$task_lane" && "$task_gcc" -B"$task_bin/" -S -O2 \
        -msoft-float "$@" -o raw.s "$task_tests/data_sections.c") \
        > "$task_out/$task_lane/stdout" 2> "$task_out/$task_lane/stderr"
    test ! -s "$task_out/$task_lane/stdout"
    test ! -s "$task_out/$task_lane/stderr"
}

# 1. Default OFF identity against baseline and flag precedence (-G0 and -G8).
for task_g in 0 8; do
    task_compile "base_g$task_g" "$task_baseline" "-G$task_g" -ffunction-sections
    task_compile "def_g$task_g" "$task_prefix" "-G$task_g" -ffunction-sections
    task_compile "off_g$task_g" "$task_prefix" "-G$task_g" -ffunction-sections -fno-data-sections
    task_compile "last_off_g$task_g" "$task_prefix" "-G$task_g" -ffunction-sections -fdata-sections -fno-data-sections
    task_compile "on_g$task_g" "$task_prefix" "-G$task_g" -ffunction-sections -fdata-sections
    task_compile "last_on_g$task_g" "$task_prefix" "-G$task_g" -ffunction-sections -fno-data-sections -fdata-sections
    cmp "$task_out/base_g$task_g/raw.s" "$task_out/def_g$task_g/raw.s"
    cmp "$task_out/def_g$task_g/raw.s" "$task_out/off_g$task_g/raw.s"
    cmp "$task_out/off_g$task_g/raw.s" "$task_out/last_off_g$task_g/raw.s"
    cmp "$task_out/on_g$task_g/raw.s" "$task_out/last_on_g$task_g/raw.s"
    if cmp -s "$task_out/def_g$task_g/raw.s" "$task_out/on_g$task_g/raw.s"; then
        exit 1
    fi
done

# 2. -G0 -fdata-sections with default -fcommon preserves .comm for public uninit.
grep -Fq '.section .data.pub_init,"aw",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .data.pub_zero,"aw",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .data.stat_init,"aw",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .bss.stat_uninit,"aw",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .rodata.pub_ro_small,"a",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .rodata.pub_ro_big,"a",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .data.pub_big_init,"aw",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .data.pub_pair_init,"aw",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .rodata.pub_pair_ro,"a",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .custom.keep,"aw",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .fn_a,"ax",@progbits' "$task_out/on_g0/raw.s"
grep -Fq '.section .fn_b,"ax",@progbits' "$task_out/on_g0/raw.s"
grep -Eq '^\s*\.comm\s+pub_uninit,4$' "$task_out/on_g0/raw.s"
grep -Eq '^\s*\.comm\s+pub_big_uninit,16$' "$task_out/on_g0/raw.s"
if grep -Fq '.lcomm' "$task_out/on_g0/raw.s"; then exit 1; fi

# Distinct function-local static sections.
local_count=$(grep -Ec '^\s*\.section \.bss\.local_state\.[0-9]+,"aw",@progbits$' "$task_out/on_g0/raw.s")
test "$local_count" -eq 2

# 3. -G0 -fdata-sections -fno-common puts public uninit into .bss.<name>.
task_compile "on_g0_nc" "$task_prefix" -G0 -fdata-sections -fno-common
grep -Fq '.section .bss.pub_uninit,"aw",@progbits' "$task_out/on_g0_nc/raw.s"
grep -Fq '.section .bss.pub_big_uninit,"aw",@progbits' "$task_out/on_g0_nc/raw.s"
if grep -Eq '^\s*\.l?comm\b' "$task_out/on_g0_nc/raw.s"; then exit 1; fi

# 4. -G8 -fdata-sections -fno-common splits small data/bss vs regular data/rodata/bss.
task_compile "on_g8_nc" "$task_prefix" -G8 -fdata-sections -fno-common
grep -Fq '.section .sdata.pub_init,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sdata.pub_zero,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sbss.pub_uninit,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sdata.stat_init,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sbss.stat_uninit,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sdata.pub_ro_small,"a",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .rodata.pub_ro_big,"a",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .data.pub_big_init,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .bss.pub_big_uninit,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sdata.pub_pair_init,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sbss.pub_pair_uninit,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .sdata.pub_pair_ro,"a",@progbits' "$task_out/on_g8_nc/raw.s"
grep -Fq '.section .custom.keep,"aw",@progbits' "$task_out/on_g8_nc/raw.s"
local_g8_count=$(grep -Ec '^\s*\.section \.sbss\.local_state\.[0-9]+,"aw",@progbits$' "$task_out/on_g8_nc/raw.s")
test "$local_g8_count" -eq 2
if grep -Eq '^\s*\.l?comm\b' "$task_out/on_g8_nc/raw.s"; then exit 1; fi

echo 'Data-sections controls passed (G0/G8; default OFF; precedence; common/no-common; explicit section).'
