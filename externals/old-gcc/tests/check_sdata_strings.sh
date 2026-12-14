#!/bin/sh
set -eu
task_gcc=$1
task_prefix=$2
task_baseline=${3:-$task_prefix}
task_tests=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
task_out=$(mktemp -d)
echo "Small-data strings smoke outputs: $task_out"

task_compile()
{
    task_lane=$1; task_bin=$2; shift 2
    mkdir "$task_out/$task_lane"
    (cd "$task_out/$task_lane" && "$task_gcc" -B"$task_bin/" -S -O2 \
        -G8 -msoft-float "$@" -o raw.s "$task_tests/sdata_strings.c") \
        > "$task_out/$task_lane/stdout" 2> "$task_out/$task_lane/stderr"
    test ! -s "$task_out/$task_lane/stdout"
    test ! -s "$task_out/$task_lane/stderr"
}

# 1. Default ON identity against baseline and flag precedence (with and without -fdata-sections).
for task_mode in plain ds; do
    task_extra=""
    if [ "$task_mode" = "ds" ]; then
        task_extra="-fdata-sections"
    fi
    task_compile "base_$task_mode" "$task_baseline" $task_extra
    task_compile "def_$task_mode" "$task_prefix" $task_extra
    task_compile "on_$task_mode" "$task_prefix" $task_extra -fsdata-strings
    task_compile "last_on_$task_mode" "$task_prefix" $task_extra -fno-sdata-strings -fsdata-strings
    task_compile "off_$task_mode" "$task_prefix" $task_extra -fno-sdata-strings
    task_compile "last_off_$task_mode" "$task_prefix" $task_extra -fsdata-strings -fno-sdata-strings
    cmp "$task_out/base_$task_mode/raw.s" "$task_out/def_$task_mode/raw.s"
    cmp "$task_out/def_$task_mode/raw.s" "$task_out/on_$task_mode/raw.s"
    cmp "$task_out/on_$task_mode/raw.s" "$task_out/last_on_$task_mode/raw.s"
    cmp "$task_out/off_$task_mode/raw.s" "$task_out/last_off_$task_mode/raw.s"
    if cmp -s "$task_out/def_$task_mode/raw.s" "$task_out/off_$task_mode/raw.s"; then
        exit 1
    fi
done

# 2. Under -fdata-sections -fno-sdata-strings: string arrays move to .data/.rodata,
# while non-string byte arrays and scalars stay in .sdata.
grep -Fq '.section .sdata.short_str,"aw",@progbits' "$task_out/on_ds/raw.s"
grep -Fq '.section .sdata.const_short_str,"a",@progbits' "$task_out/on_ds/raw.s"

grep -Fq '.section .data.short_str,"aw",@progbits' "$task_out/off_ds/raw.s"
grep -Fq '.section .rodata.const_short_str,"a",@progbits' "$task_out/off_ds/raw.s"
grep -Fq '.section .sdata.byte_arr,"aw",@progbits' "$task_out/off_ds/raw.s"
grep -Fq '.section .sdata.small_scalar,"aw",@progbits' "$task_out/off_ds/raw.s"
grep -Fq '.section .data.long_str,"aw",@progbits' "$task_out/off_ds/raw.s"

# 3. Under plain -G8 -fno-sdata-strings: short_str goes to .data, const_short_str to .rdata.
grep -Eq '^\s*\.data$' "$task_out/off_plain/raw.s"
grep -Eq '^\s*\.rdata$' "$task_out/off_plain/raw.s"

echo 'Small-data strings controls passed (default ON; precedence; plain/-fdata-sections; string vs byte array).'
