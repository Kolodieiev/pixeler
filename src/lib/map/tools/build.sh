#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -ne 2 ]; then
    printf 'Використання: bash build.sh ВХІД.osm.pbf ВИХІД.pmtiles\n' >&2
    exit 1
fi

input=$1
output=$2
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)

if [ ! -f "$input" ] || [ ! -r "$input" ]; then
    printf 'Помилка: вхідний файл недоступний: %s\n' "$input" >&2
    exit 1
fi
if [[ "$output" != *.pmtiles ]]; then
    printf 'Помилка: вихідний файл повинен мати розширення .pmtiles\n' >&2
    exit 1
fi
if [ -e "$output" ] || [ -L "$output" ]; then
    printf 'Помилка: вихідний файл вже існує: %s\n' "$output" >&2
    exit 1
fi
for tool in tilemaker pmtiles; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        printf 'Помилка: не знайдено %s. Див. README.md.\n' "$tool" >&2
        exit 1
    fi
done

output_dir=$(cd -- "$(dirname -- "$output")" && pwd -P)
output_path="$output_dir/$(basename -- "$output")"
work_dir=$(mktemp -d "$output_dir/pixeler-map-XXXXXXXX")
printf 'Робочий каталог: %s\n' "$work_dir"
printf 'Проміжні файли будуть збережені навіть у разі помилки.\n'
mkdir -- "$work_dir/store"

tilemaker --input "$input" --output "$work_dir/map.mbtiles" \
    --config "$script_dir/config.json" --process "$script_dir/process.lua" \
    --store "$work_dir/store"
pmtiles convert "$work_dir/map.mbtiles" "$work_dir/map.pmtiles" --tmpdir "$work_dir"
pmtiles verify "$work_dir/map.pmtiles"
pmtiles show "$work_dir/map.pmtiles"

if ! ln -- "$work_dir/map.pmtiles" "$output_path"; then
    printf 'Помилка: не вдалося створити вихідний файл без перезапису: %s\n' "$output_path" >&2
    exit 1
fi
printf 'Готово: %s\n' "$output_path"
ls -lh -- "$output_path"
printf 'Проміжні дані залишено в %s\n' "$work_dir"
