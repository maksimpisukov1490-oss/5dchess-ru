#!/bin/bash
# Установка русификатора 5D Chess (нативная Linux-версия 1.1.0f-11-16).
set -e

REPO="$(cd "$(dirname "$0")" && pwd)"
DEST="${XDG_DATA_HOME:-$HOME/.local/share}/5dchess-ru"

find_game_dir() {
  if [ -n "$GAME_DIR" ] && [ -x "$GAME_DIR/5dchesswithmultiversetimetravel" ]; then
    printf '%s\n' "$GAME_DIR"
    return 0
  fi
  python3 - <<'PY'
import os, re, sys
home = os.path.expanduser('~')
libs = []
for vdf in [
    os.path.join(home, '.local/share/Steam/steamapps/libraryfolders.vdf'),
    os.path.join(home, '.steam/steam/steamapps/libraryfolders.vdf'),
    os.path.join(home, '.steam/root/steamapps/libraryfolders.vdf'),
]:
    if os.path.exists(vdf):
        try:
            t = open(vdf, encoding='utf-8', errors='ignore').read()
            libs += [m.group(1).replace('\\\\', '\\') for m in re.finditer(r'"path"\s+"([^"]+)"', t)]
        except Exception:
            pass
libs += [
    os.path.join(home, '.local/share/Steam'),
    os.path.join(home, '.steam/steam'),
    '/mnt/data/SteamLibrary',
]
seen = set()
for lib in libs:
    if lib in seen:
        continue
    seen.add(lib)
    p = os.path.join(lib, 'steamapps/common/5dchesswithmultiversetimetravel')
    if os.access(os.path.join(p, '5dchesswithmultiversetimetravel'), os.X_OK):
        print(p)
        raise SystemExit(0)
raise SystemExit(1)
PY
}

GAME="$(find_game_dir || true)"
if [ -z "$GAME" ]; then
  echo "Не нашёл установленную нативную Linux-версию 5D Chess." >&2
  echo "Укажи папку игры: GAME_DIR=/путь/к/5dchesswithmultiversetimetravel $0" >&2
  exit 1
fi
if [ ! -d "$GAME/assets/fonts" ]; then
  echo "В папке игры нет assets/fonts: $GAME" >&2
  exit 1
fi

echo "Игра: $GAME"
echo "Каталог русификатора: $DEST"
mkdir -p "$DEST/fonts" "$DEST/fonts-orig"
cp "$REPO/lib/lib5dru.so" "$DEST/lib5dru.so"
cp "$REPO/fonts"/*.ttf "$DEST/fonts/"
cp "$REPO/apply.sh" "$DEST/apply.sh"
chmod +x "$DEST/apply.sh" "$DEST/lib5dru.so"

# Бэкап оригинальных шрифтов (только один раз) и установка шрифтов с кириллицей
for f in "$GAME/assets/fonts"/*.ttf; do
  b="$(basename "$f")"
  [ -e "$DEST/fonts-orig/$b" ] || cp "$f" "$DEST/fonts-orig/$b"
done
cp "$DEST/fonts"/*.ttf "$GAME/assets/fonts/"

echo
echo "Готово. Осталось прописать параметры запуска в Steam:"
echo "  5D Chess -> Свойства -> Общие -> Параметры запуска:"
echo "  env -u SDL_VIDEODRIVER LD_PRELOAD=$DEST/lib5dru.so %command%"
echo
echo "Если Steam обновит игру или проверит целостность файлов — запусти:"
echo "  $DEST/apply.sh"
