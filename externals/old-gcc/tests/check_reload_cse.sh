#!/bin/sh
set -eu
task_gcc=$1
task_prefix=$2
task_baseline=${3:-$task_prefix}
task_tests=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
task_out=$(mktemp -d)
echo "Reload-CSE smoke outputs: $task_out"
task_compile()
{
    task_lane=$1; task_bin=$2; task_level=$3; shift 3
    mkdir "$task_out/$task_lane"
    (cd "$task_out/$task_lane" && "$task_gcc" -B"$task_bin/" -S "-O$task_level" \
        -G0 -msoft-float -mno-split-addresses -da "$@" -o raw.s "$task_tests/reload_cse.c") \
        > "$task_out/$task_lane/stdout" 2> "$task_out/$task_lane/stderr"
    test ! -s "$task_out/$task_lane/stdout"; test ! -s "$task_out/$task_lane/stderr"
}
task_equal()
{
    for task_file in raw.s reload_cse.c.*; do
        cmp "$task_out/$1/$task_file" "$task_out/$2/$task_file"
    done
}
for task_level in 0 2; do
    task_compile "base$task_level" "$task_baseline" "$task_level"
    task_compile "default$task_level" "$task_prefix" "$task_level"
    task_compile "on$task_level" "$task_prefix" "$task_level" -freload-cse
    task_compile "off$task_level" "$task_prefix" "$task_level" -fno-reload-cse
    task_compile "last-on$task_level" "$task_prefix" "$task_level" -fno-reload-cse -freload-cse
    task_compile "last-off$task_level" "$task_prefix" "$task_level" -freload-cse -fno-reload-cse
    (cd "$task_out/default$task_level" && task_equal "base$task_level" "default$task_level")
    (cd "$task_out/default$task_level" && task_equal "default$task_level" "on$task_level")
    (cd "$task_out/default$task_level" && task_equal "on$task_level" "last-on$task_level")
    (cd "$task_out/default$task_level" && task_equal "off$task_level" "last-off$task_level")
done
(cd "$task_out/default0" && task_equal default0 off0)
if cmp -s "$task_out/on2/raw.s" "$task_out/off2/raw.s"; then exit 1; fi
# Verify reload_cse_regs rewrites the duplicate immediate argument to a register
# copy when ON, and retains both immediate loads when OFF.
awk '
    /^reload_cse_dup_args:/ { active=1 }
    active && /^\tli\t/ { li++ }
    active && /^\tmove\t\$7,\$6/ { mv++ }
    active && /^\t\.end\treload_cse_dup_args/ { active=0 }
    END { exit !(li == 1 && mv == 1) }
' "$task_out/on2/raw.s"
awk '
    /^reload_cse_dup_args:/ { active=1 }
    active && /^\tli\t/ { li++ }
    active && /^\tmove\t\$7,\$6/ { mv++ }
    active && /^\t\.end\treload_cse_dup_args/ { active=0 }
    END { exit !(li == 2 && mv == 0) }
' "$task_out/off2/raw.s"
# Both modes preserve the volatile accesses and real call in reload_cse_effects.
for task_mode in on off; do
    awk '
        /;; Function / { active=($3 == "reload_cse_effects") }
        active && /mem\/v:SI/ { vol++ }
        active && /^\(call_insn / { calls++ }
        END { exit !(vol == 2 && calls == 1) }
    ' "$task_out/${task_mode}2/reload_cse.c.greg"
done
rm -rf "$task_out"
