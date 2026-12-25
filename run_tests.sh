#!/usr/bin/env bash

# завершение скрипта при ошибке команды
set -e

# переходим в папку, где находится скрипт
cd "$(dirname "$0")"

# собираем программу в режиме Release
# /dev/null скрывает обычный вывод
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build > /dev/null

# запускаем программу для каждого PHP-файла из tests
for f in tests/*.php; do

    # сохраняем результат в папку examples
    ./build/php2json "$f" -o "examples/$(basename "$f" .php).json"

    echo "ok   $f"
done

# проверяем структуру полученных JSON-файлов
python3 tools/check_schema.py examples/*.json

# если установлен PHP, выполняем дополнительные проверки
if command -v php > /dev/null; then

    # проверяем синтаксис тестовых PHP-файлов
    for f in tests/*.php; do php -l "$f" > /dev/null; done && echo "php -l: all tests are valid PHP"

    # сравниваем определенные парсером типы с реальными типами
    python3 tools/check_types.py tests/*.php
fi
