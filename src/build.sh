#!/bin/bash
# Сборка lib5dru.so из исходников.
# Нужна точная версия игры: 5D Chess With Multiverse Time Travel, Linux, 1.1.0f-11-16.
# Использование: GAME_BIN=/путь/к/5dchesswithmultiversetimetravel ./build.sh
set -e
cd "$(dirname "$0")"
: "${GAME_BIN:=/mnt/data/SteamLibrary/steamapps/common/5dchesswithmultiversetimetravel/5dchesswithmultiversetimetravel}"
export GAME_BIN
python3 build.py >/dev/null
gcc -shared -fPIC -nostdlib -O2 -fno-builtin -fno-stack-protector \
  -fno-tree-loop-distribute-patterns -Wl,-z,noexecstack \
  -o ../lib/lib5dru.so ru.c
echo "Собрано: ../lib/lib5dru.so"
