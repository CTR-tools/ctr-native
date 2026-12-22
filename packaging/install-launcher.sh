#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "$0")"
game_dir="$(pwd -P)"
applications="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
launcher="$applications/ctr-expanded.desktop"

if [[ ! -x ./crash_team_racing_expanded || ! -f resources/ctr-expanded.png ]]; then
    echo "Missing game executable or icon. Extract the full release archive first." >&2
    exit 1
fi

# Exec has a second layer of quoting and treats percent signs as field codes.
path=${game_dir//\\/\\\\}
exec_path=${path//\\/\\\\}
exec_path=${exec_path//\"/\\\\\"}
exec_path=${exec_path//\$/\\\\\$}
exec_path=${exec_path//\`/\\\\\`}
exec_path=${exec_path//%/%%}

mkdir -p "$applications"
while IFS= read -r line; do
    case "$line" in
        Exec=*) printf 'Exec=env "%s/crash_team_racing_expanded"\n' "$exec_path" ;;
        Icon=*) printf 'Icon=%s/resources/ctr-expanded.png\n' "$path" ;;
        *) printf '%s\n' "$line" ;;
    esac
done < ctr-expanded.desktop > "$launcher"
echo "Installed $launcher"
