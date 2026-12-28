#!/bin/bash
# Повторно применяет русификатор после обновления/проверки файлов Steam.
set -e

DEST="${XDG_DATA_HOME:-$HOME/.local/share}/5dchess-ru"

find_game_dir() {
  if [ -n "$GAME_DIR" ] && [ -x "$GAME_DIR/5dchesswithmultiversetimetravel" ]; then
    printf '%s\n' "$GAME_DIR"
    return 0
  fi
  python3 - <<'PY'
import os, re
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
for lib in libs:
    p = os.path.join(lib, 'steamapps/common/5dchesswithmultiversetimetravel')
    if os.access(os.path.join(p, '5dchesswithmultiversetimetravel'), os.X_OK):
        print(p)
        raise SystemExit(0)
raise SystemExit(1)
PY
}

GAME="$(find_game_dir || true)"
if [ -z "$GAME" ]; then
  echo "Не нашёл папку игры. Задай GAME_DIR=/путь/к/5dchesswithmultiversetimetravel" >&2
  exit 1
fi
if [ ! -d "$DEST/fonts" ] || [ ! -f "$DEST/lib5dru.so" ]; then
  echo "Русификатор не установлен: нет $DEST/lib5dru.so или $DEST/fonts" >&2
  exit 1
fi

for f in "$GAME/assets/fonts"/*.ttf; do
  b="$(basename "$f")"
  [ -e "$DEST/fonts-orig/$b" ] || cp "$f" "$DEST/fonts-orig/$b"
done
cp "$DEST/fonts"/*.ttf "$GAME/assets/fonts/"
echo "Шрифты с кириллицей снова установлены в $GAME/assets/fonts"
echo "Проверь, что в параметрах запуска Steam всё ещё есть:"
echo "  env -u SDL_VIDEODRIVER LD_PRELOAD=$DEST/lib5dru.so %command%"
