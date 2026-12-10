#!/bin/sh
# Точка входа контейнера.
#   serve  (по умолчанию) — запустить HTTP-сервер с интерфейсом и документацией
#   tests                 — запустить все тесты проекта
#   bench                 — запустить бенчмарк
set -e

case "${1:-serve}" in
    serve)
        exec /app/bin/task_server \
            --host 0.0.0.0 \
            --port "${PORT:-8080}" \
            --data "${DATA_DIR:-/data}" \
            --web /app/web \
            --docs /app/web/docs
        ;;
    tests)
        # Запускаем тестовые программы напрямую: ctest хранит абсолютные пути этапа сборки.
        failed=0
        for t in /app/bin/*_test; do
            echo "== $(basename "$t")"
            "$t" || failed=1
        done
        exit $failed
        ;;
    bench)
        # Бенчмарк пишет результаты в bench/results относительно текущей папки.
        cd /app
        exec /app/bin/benchmark
        ;;
    *)
        echo "Неизвестная команда: $1 (доступно: serve, tests, bench)" >&2
        exit 2
        ;;
esac
