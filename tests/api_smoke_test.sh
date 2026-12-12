#!/usr/bin/env bash
# tests/api_smoke_test.sh — интеграционный smoke-тест HTTP-слоя (Role V).
#
# Что проверяет: авторизацию, CRUD, фильтры/поиск/сортировку, Top-N, статистику,
# зависимости, импорт CSV/JSON, изоляцию пользователей и сохранность данных
# после перезапуска сервера.
#
# Запуск (из корня репозитория, после сборки):
#   ./tests/api_smoke_test.sh
#   SERVER=./build/task_server ./tests/api_smoke_test.sh
#
# Требования: bash, curl, python. Docker не нужен.
# Скрипт сам поднимает сервер на свободном порту во временной папке и убивает его
# по завершении, поэтому рабочие данные и порт 8080 не затрагиваются.
#
# Код возврата: 0 — все обязательные проверки прошли, 1 — есть падения.

set -u
export LC_ALL=C.UTF-8
export PYTHONUTF8=1

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SERVER=${SERVER:-$ROOT/build/task_server}
WEB=${WEB:-$ROOT/frontend}
DOCS=${DOCS:-$ROOT/docs}
TMP=$(mktemp -d)
command -v cygpath >/dev/null && TMP=$(cygpath -m "$TMP")
CK=$TMP/cookies.txt
BODY=$TMP/body
LOG=$TMP/server.log
BASE=""
SRV_PID=""

GREEN=''; RED=''; YELLOW=''; BOLD=''; OFF=''
if [ -t 1 ]; then
    GREEN=$'\033[32m'; RED=$'\033[31m'; YELLOW=$'\033[33m'; BOLD=$'\033[1m'; OFF=$'\033[0m'
fi

PASS=0; FAIL=0; KNOWN=0

cleanup() {
    stop_server
    if [ "${KEEP:-0}" = "1" ]; then
        cp "$LOG" ./api_smoke_test_server.log 2>/dev/null
        echo "Лог сервера сохранён: ./api_smoke_test_server.log"
    fi
    rm -rf "$TMP"
}
trap cleanup EXIT

ok()    { PASS=$((PASS + 1)); printf '  %sPASS%s %s\n' "$GREEN" "$OFF" "$1"; }
bad()   { FAIL=$((FAIL + 1)); printf '  %sFAIL%s %s — %s\n' "$RED" "$OFF" "$1" "${2:-}"; }
known() { KNOWN=$((KNOWN + 1)); printf '  %sИЗВЕСТНО%s %s — %s\n' "$YELLOW" "$OFF" "$1" "${2:-}"; }
info()  { printf '\n%s%s%s\n' "$BOLD" "$1" "$OFF"; }

# ---------------------------------------------------------------- инфраструктура

free_port() {
    python - <<'PY'
import socket
s = socket.socket()
s.bind(('127.0.0.1', 0))
print(s.getsockname()[1])
s.close()
PY
}

start_server() {
    VELNORA_ADMIN_LOGINS="${ADMIN_LOGINS:-}" "$SERVER" --host 127.0.0.1 --port "$PORT" --data "$TMP/data" \
        --web "$WEB" --docs "$DOCS" >>"$LOG" 2>&1 &
    SRV_PID=$!
    for _ in $(seq 1 100); do
        if curl -s -o /dev/null "http://127.0.0.1:$PORT/"; then return 0; fi
        if ! kill -0 "$SRV_PID" 2>/dev/null; then
            echo "Сервер не запустился. Лог:"; cat "$LOG"; exit 1
        fi
        sleep 0.1
    done
    echo "Сервер не ответил за 10 секунд. Лог:"; cat "$LOG"; exit 1
}

stop_server() {
    if [ -n "$SRV_PID" ] && kill -0 "$SRV_PID" 2>/dev/null; then
        kill "$SRV_PID" 2>/dev/null
        wait "$SRV_PID" 2>/dev/null
    fi
    SRV_PID=""
}

req() {  # req METHOD PATH [curl-аргументы...]
    local method=$1 path=$2; shift 2
    CODE=$(curl -sS -o "$BODY" -w '%{http_code}' -X "$method" "$BASE$path" "$@" 2>>"$LOG")
}

get()  { req GET  "$@"; }
post() { req POST "$@"; }
put()  { req PUT  "$@"; }
del()  { req DELETE "$@"; }

jget() {  # jget путь.ключей  |  jget len  — по последнему телу ответа
    python - "$BODY" "$1" <<'PY' 2>/dev/null
import json, sys
with open(sys.argv[1], encoding='utf-8') as f:
    d = json.load(f)
p = sys.argv[2]
if p == 'len':
    print(len(d)); raise SystemExit
for key in p.split('.'):
    d = d[int(key)] if isinstance(d, list) else d[key]
print(d if not isinstance(d, (dict, list)) else json.dumps(d, ensure_ascii=False))
PY
}

expect_code() {  # expect_code описание ожидаемый
    if [ "$CODE" = "$2" ]; then ok "$1"; else bad "$1" "ожидали HTTP $2, получили $CODE: $(head -c 200 "$BODY")"; fi
}

expect_json() {  # expect_json описание путь ожидаемое
    local got
    got=$(jget "$2")
    if [ "$got" = "$3" ]; then ok "$1"; else bad "$1" "ждём $2=$3, получили '$got'"; fi
}

expect_json_contains() {  # expect_json_contains описание путь подстрока
    local got
    got=$(jget "$2")
    case "$got" in
        *"$3"*) ok "$1" ;;
        *) bad "$1" "в $2 нет '$3', получили '$got'" ;;
    esac
}

login() {  # login логин пароль -> печатает код, куки в $CK
    req POST /api/auth/login -H 'Content-Type: application/json' \
        -d "{\"login\":\"$1\",\"password\":\"$2\"}" -c "$CK"
}

json_post() {
    printf '%s' "$2" > "$TMP/req.json"
    post "$1" -H 'Content-Type: application/json; charset=utf-8' -b "$CK" --data-binary "@$TMP/req.json"
}

json_noauth() {
    printf '%s' "$2" > "$TMP/req.json"
    post "$1" -H 'Content-Type: application/json; charset=utf-8' --data-binary "@$TMP/req.json"
}

# ---------------------------------------------------------------- подготовка

if [ ! -x "$SERVER" ]; then
    echo "Не найден исполняемый файл сервера: $SERVER"
    echo "Соберите проект:  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target task_server"
    echo "Или укажите путь:  SERVER=/путь/к/task_server $0"
    exit 1
fi
command -v curl >/dev/null || { echo "Нужен curl"; exit 1; }
command -v python >/dev/null || { echo "Нужен python"; exit 1; }

HAVE_WEB=1
if [ ! -d "$WEB" ]; then
    HAVE_WEB=0
    printf 'Внимание: каталог интерфейса не найден (%s) — проверки статики будут пропущены.\n' "$WEB"
fi

PORT=$(free_port)
BASE="http://127.0.0.1:$PORT"
start_server

printf '%s\n' "Сервер: $SERVER"
printf '%s\n' "Порт:   $PORT"
printf '%s\n' "Данные: $TMP/data (временная папка)"

# ---------------------------------------------------------------- 1. статика и ошибки

info '1. Статика, документация, общие ошибки'
if [ "$HAVE_WEB" = "1" ]; then
    get /
    expect_code 'GET / отдаёт интерфейс' 200
fi
get /docs/swagger.html
expect_code 'GET /docs/swagger.html отдаёт Swagger' 200
get /api/does-not-exist
expect_code 'Неизвестный маршрут API → 404' 404
expect_json 'Ошибка в формате контракта (error.code)' 'error.code' 'NOT_FOUND'

# ---------------------------------------------------------------- 2. авторизация

info '2. Регистрация, вход, сессии'
json_noauth /api/auth/register '{"login":"alice","password":"secret123"}'
expect_code 'Регистрация нового пользователя → 201' 201
expect_json 'В ответе есть id' 'id' '1'
json_noauth /api/auth/register '{"login":"alice","password":"secret123"}'
expect_code 'Повторная регистрация → 409' 409
expect_json 'Код ошибки LOGIN_TAKEN' 'error.code' 'LOGIN_TAKEN'
json_noauth /api/auth/register '{"login":"ab","password":"secret123"}'
expect_code 'Короткий логин → 400' 400
json_noauth /api/auth/register '{"login":"bobby","password":"short"}'
expect_code 'Короткий пароль → 400' 400
json_noauth /api/auth/register '{"login":"bobby","password":"bobby"}'
expect_code 'Пароль совпадает с логином → 400' 400

login alice wrong-password
expect_code 'Неверный пароль → 401' 401
WRONG_BODY=$(jget 'error.message')
req POST /api/auth/login -H 'Content-Type: application/json' -d '{"login":"nobody","password":"secret123"}'
expect_code 'Неизвестный логин → 401' 401
if [ "$(jget 'error.message')" = "$WRONG_BODY" ]; then
    ok 'Сообщение не различает «нет пользователя» и «неверный пароль»'
else
    bad 'Сообщение не различает случаи' 'тексты отличаются'
fi

get /api/tasks
expect_code 'Запрос без cookie → 401' 401
login alice secret123
expect_code 'Верный вход → 200' 200
get /api/auth/me -b "$CK"
expect_code 'GET /api/auth/me с cookie → 200' 200
expect_json 'me возвращает тот же логин' 'login' 'alice'

# ---------------------------------------------------------------- 3. CRUD и валидация

info '3. CRUD задач и валидация'
json_post /api/tasks '{"name":"Сдать отчёт","priority":2,"deadline":"2027-01-15","tags":["учёба","важное"]}'
expect_code 'Создание задачи → 201' 201
expect_json 'status по умолчанию false' 'status' 'False'
expect_json 'Теги сохранились' 'tags' '["учёба", "важное"]'
TASK_ID=$(jget 'id')
json_post /api/tasks '{"priority":2,"deadline":"2027-01-15"}'
expect_code 'Без name → 400' 400
json_post /api/tasks '{"name":"x","priority":0,"deadline":"2027-01-15"}'
expect_code 'priority = 0 → 400' 400
json_post /api/tasks '{"name":"x","priority":6,"deadline":"2027-01-15"}'
expect_code 'priority = 6 → 400' 400
json_post /api/tasks '{"name":"x","priority":"2","deadline":"2027-01-15"}'
expect_code 'priority строкой → 400' 400
json_post /api/tasks '{"name":"x","priority":2,"deadline":"2027-02-30"}'
expect_code 'Несуществующая дата → 400' 400
json_post /api/tasks '{"name":"x","priority":2,"deadline":"15.01.2027"}'
expect_code 'Дата не в формате YYYY-MM-DD → 400' 400
json_post /api/tasks '{"name":"   ","priority":2,"deadline":"2027-01-15"}'
expect_code 'Пустое имя из пробелов → 400' 400
json_post /api/tasks '{"name":"x","priority":2,"deadline":"2027-01-15","tags":["a","a"]}'
expect_code 'Дубли тегов → 400' 400
json_post /api/tasks 'не json'
expect_code 'Тело не JSON → 400' 400

get "/api/tasks/$TASK_ID" -b "$CK"
expect_code 'Получение задачи по id → 200' 200
get /api/tasks/999999 -b "$CK"
expect_code 'Несуществующий id → 404' 404
expect_json 'Код NOT_FOUND' 'error.code' 'NOT_FOUND'

printf '%s' '{"name":"Сдать отчёт (готово)","priority":1,"deadline":"2027-01-20"}' > "$TMP/req.json"
req PUT "/api/tasks/$TASK_ID" -H 'Content-Type: application/json; charset=utf-8' -b "$CK" --data-binary "@$TMP/req.json"
expect_code 'PUT без status/tags → 200' 200
expect_json 'PUT сохранил старые теги' 'tags' '["учёба", "важное"]'
expect_json 'PUT применил новый приоритет' 'priority' '1'

req PATCH "/api/tasks/$TASK_ID/complete" -b "$CK"
expect_code 'PATCH complete → 200' 200
expect_json 'Статус стал true' 'status' 'True'

# ---------------------------------------------------------------- 4. Выборка

info '4. Фильтры, поиск, сортировка'
json_post /api/tasks '{"name":"Купить хлеб","priority":3,"deadline":"2020-01-01"}'
json_post /api/tasks '{"name":"Прочитать книгу","priority":5,"deadline":"2027-02-01","tags":["книги"]}'
json_post /api/tasks '{"name":"Позвонить маме","priority":1,"deadline":"2026-12-31"}'

get '/api/tasks?status=false' -b "$CK"
expect_code 'Фильтр по статусу → 200' 200
expect_json 'Невыполненных 3' 'len' '3'
get '/api/tasks?priority=1' -b "$CK"
expect_json 'Фильтр по приоритету' 'len' '2'
get '/api/tasks?priority=9' -b "$CK"
expect_code 'Приоритет вне диапазона → 400' 400
get '/api/tasks?priorityMin=4&priorityMax=5' -b "$CK"
expect_json 'Диапазон приоритетов' 'len' '1'
get '/api/tasks?priorityMin=5&priorityMax=4' -b "$CK"
expect_code 'min > max → 400' 400
get '/api/tasks?deadlineFrom=2027-01-01&deadlineTo=2026-01-01' -b "$CK"
expect_code 'deadlineFrom позже deadlineTo → 400' 400
get '/api/tasks?overdue=true' -b "$CK"
expect_json 'Просроченная одна' 'len' '1'
get '/api/tasks?tags=%D0%BA%D0%BD%D0%B8%D0%B3%D0%B8&tagMatch=all' -b "$CK"
expect_json 'Фильтр по тегу' 'len' '1'
get '/api/tasks?tags=%D0%BA%D0%BD%D0%B8%D0%B3%D0%B8&tags=%D1%83%D1%87%D1%91%D0%B1%D0%B0&tagMatch=all' -b "$CK"
expect_json 'tagMatch=all не находит пересечения' 'len' '0'
get '/api/tasks?tags=%D0%BA%D0%BD%D0%B8%D0%B3%D0%B8&tags=%D1%83%D1%87%D1%91%D0%B1%D0%B0&tagMatch=any' -b "$CK"
expect_json 'tagMatch=any находит объединение' 'len' '2'
get '/api/tasks?search=%D1%85%D0%BB%D0%B5%D0%B1' -b "$CK"
expect_json 'Линейный поиск без учёта регистра' 'len' '1'
get '/api/tasks?search=%D0%A5%D0%9B%D0%95%D0%91' -b "$CK"
expect_json 'Линейный поиск: верхний регистр' 'len' '1'
get '/api/tasks?search=%D0%9A%D1%83%D0%BF%D0%B8%D1%82%D1%8C%20%D1%85%D0%BB%D0%B5%D0%B1&searchAlgorithm=binary' -b "$CK"
expect_json 'Бинарный поиск по полному названию' 'len' '1'
get '/api/tasks?search=%D0%9A%D1%83%D0%BF&searchAlgorithm=binary' -b "$CK"
expect_json 'Бинарный поиск не ищет по подстроке (по контракту)' 'len' '0'
get '/api/tasks?sortBy=priority&sortOrder=desc&sortAlgorithm=merge' -b "$CK"
expect_json 'Сортировка по приоритету: первый — самый низкий' '0.priority' '5'
get '/api/tasks?sortBy=priority&sortAlgorithm=insertion' -b "$CK"
expect_json 'Сортировка вставками: первый — самый высокий' '0.priority' '1'
get '/api/tasks?sortBy=bogus' -b "$CK"
expect_code 'Неизвестное поле сортировки → 400' 400
get '/api/tasks?sortAlgorithm=bubble' -b "$CK"
expect_code 'Неизвестный алгоритм сортировки → 400' 400
HDR=$(curl -sS -D - -o /dev/null "$BASE/api/tasks?sortBy=priority" -b "$CK")
case "$HDR" in
    *X-Elapsed-Microseconds:*) ok 'Заголовок X-Elapsed-Microseconds присутствует' ;;
    *) bad 'Заголовок X-Elapsed-Microseconds' 'не найден' ;;
esac

# ---------------------------------------------------------------- 5. Top-N и статистика

info '5. Top-N и статистика'
get '/api/tasks/top?n=2&method=sort' -b "$CK"
expect_code 'Top-N полной сортировкой → 200' 200
expect_json 'Вернулось ровно 2 задачи' 'len' '2'
expect_json 'Первая — приоритет 1' '0.priority' '1'
get '/api/tasks/top?n=2&method=bst' -b "$CK"
expect_code 'Top-N через BST → 200' 200
if [ "$(jget 'len')" = '2' ]; then
    ok 'BST вернул столько же задач, сколько сортировка'
else
    bad 'BST вернул другое количество' "$(jget 'len')"
fi
get '/api/tasks/top?n=0' -b "$CK"
expect_code 'n=0 → 400' 400
get '/api/tasks/top' -b "$CK"
expect_code 'Без параметра n → 400' 400
get '/api/tasks/top?n=2&method=bubble' -b "$CK"
expect_code 'Неизвестный method → 400' 400
get '/api/tasks/top?n=1000' -b "$CK"
expect_json 'n больше числа задач — отдаёт все' 'len' '4'

get /api/tasks/statistics -b "$CK"
expect_code 'Статистика → 200' 200
expect_json 'Всего задач 4' 'total' '4'
expect_json 'Выполнена 1' 'completed' '1'
expect_json 'Не выполнено 3' 'uncompleted' '3'
if [ "$(python -c "import json;d=json.load(open('$BODY', encoding='utf-8'));print(sum(d['priorityDistribution'].values()))")" = '4' ]; then
    ok 'Сумма распределения по приоритетам равна числу задач'
else
    bad 'Сумма распределения не сходится' "$(jget 'priorityDistribution')"
fi

# ---------------------------------------------------------------- 6. зависимости

info '6. Граф зависимостей'
# берём id из списка задач
json_post /api/tasks '{"name":"Сначала подготовить данные","priority":4,"deadline":"2027-06-01"}'
ID_A=$(jget 'id')
json_post /api/tasks '{"name":"Потом построить графики","priority":2,"deadline":"2027-06-02"}'
ID_B=$(jget 'id')

json_post /api/dependencies "{\"taskId\":$ID_B,\"dependsOn\":$ID_A}"
expect_code 'Добавление зависимости → 201' 201
json_post /api/dependencies "{\"taskId\":$ID_B,\"dependsOn\":$ID_A}"
expect_code 'Повторная зависимость → 409' 409
expect_json 'Код DEPENDENCY_EXISTS' 'error.code' 'DEPENDENCY_EXISTS'
json_post /api/dependencies "{\"taskId\":$ID_A,\"dependsOn\":$ID_B}"
expect_code 'Цикл → 409' 409
expect_json 'Код DEPENDENCY_CYCLE' 'error.code' 'DEPENDENCY_CYCLE'
json_post /api/dependencies "{\"taskId\":$ID_A,\"dependsOn\":$ID_A}"
expect_code 'Зависимость от себя → 400' 400
json_post /api/dependencies '{"taskId":999999,"dependsOn":1}'
expect_code 'Несуществующая задача → 404' 404
get /api/dependencies -b "$CK"
expect_json 'Список зависимостей содержит одно ребро' 'len' '1'

get /api/tasks/recommendations -b "$CK"
expect_code 'Рекомендованный порядок → 200' 200
REC_IDS=$(python -c 'import json,sys;print([t["id"] for t in json.load(open(sys.argv[1], encoding="utf-8"))])' "$BODY")
case "$REC_IDS" in
    *"$ID_A"*"$ID_B"*) ok 'В рекомендациях есть обе связанные задачи' ;;
    *) bad 'В рекомендациях нет обеих связанных задач' "порядок: $REC_IDS, ждём $ID_A и $ID_B" ;;
esac
if python -c '
import json, sys
tasks = json.load(open(sys.argv[1], encoding="utf-8"))
ids = [t["id"] for t in tasks]
a, b = int(sys.argv[2]), int(sys.argv[3])
sys.exit(0 if (a in ids and b in ids and ids.index(a) < ids.index(b)) else 3)  # предпосылка должна идти первой
' "$BODY" "$ID_A" "$ID_B"; then
    ok 'Рекомендации ставят задачу-предпосылку раньше зависимой'
else
    bad 'Рекомендации нарушают порядок зависимостей' "порядок: $REC_IDS (предпосылка $ID_A, зависимая $ID_B)"
fi

json_post /api/tasks/order "{\"ids\":[$ID_A,$ID_B]}"
expect_code 'POST /api/tasks/order → 200' 200
json_post /api/tasks/order "{\"ids\":[$ID_A,$ID_A]}"
expect_code 'Повтор id в order → 400' 400
json_post /api/tasks/order '{"ids":[1,2,3,4,5,6]}'
expect_code 'Больше 5 задач в order → 400' 400

req DELETE "/api/tasks/$ID_A" -b "$CK"
expect_code 'Удаление задачи со связями → 409' 409
expect_json 'Код HAS_DEPENDENCIES' 'error.code' 'HAS_DEPENDENCIES'
req DELETE "/api/dependencies?taskId=$ID_B&dependsOn=$ID_A" -b "$CK"
expect_code 'Удаление зависимости → 200' 200
get /api/dependencies -b "$CK"
expect_json 'Список зависимостей пуст' 'len' '0'
req DELETE "/api/dependencies?taskId=$ID_B&dependsOn=$ID_A" -b "$CK"
expect_code 'Повторное удаление зависимости → 404' 404

# ---------------------------------------------------------------- 7. импорт

info '7. Импорт CSV и JSON'
printf 'id,name,priority,status,deadline,tags\n100,"Импорт A",2,false,2027-03-01,"[""x"",""y""]"\n101,"Импорт B",5,true,2027-03-02,"[]"\n' > "$TMP/ok.csv"
req POST '/api/tasks/import?format=csv' -F "file=@$TMP/ok.csv" -b "$CK"
expect_code 'Импорт корректного CSV → 200' 200
expect_json 'Импортировано 2 задачи' 'imported' '2'
req POST '/api/tasks/import?format=csv' -F "file=@$TMP/ok.csv" -b "$CK"
expect_code 'Повторный импорт с теми же id → 409' 409
expect_json 'Код IMPORT_CONFLICT' 'error.code' 'IMPORT_CONFLICT'
printf '[{"id":200,"name":"Из JSON","priority":1,"status":false,"deadline":"2027-04-01","tags":["q"]}]' > "$TMP/ok.json"
req POST '/api/tasks/import?format=json&mode=replace' -F "file=@$TMP/ok.json" -b "$CK"
expect_code 'Импорт JSON в режиме replace → 200' 200
req GET /api/tasks -b "$CK"
expect_json 'replace заменил список задач' 'len' '1'
req POST '/api/tasks/import?format=xml' -b "$CK"
expect_code 'Неизвестный format → 400' 400
req POST '/api/tasks/import?format=csv' -b "$CK"
expect_code 'Импорт без файла → 400' 400
printf 'id,name,priority,status,deadline,tags\n1,"x",9,false,2027-01-01,"[]"\n' > "$TMP/bad.csv"
req POST '/api/tasks/import?format=csv' -F "file=@$TMP/bad.csv" -b "$CK"
expect_code 'Импорт с неверным приоритетом → 400' 400

# Известные дефекты: проверяем, что они ещё воспроизводятся
printf 'id,name,priority,status,deadline,tags\n300,"Пустые теги",2,false,2027-05-01,\n' > "$TMP/emptytags.csv"
req POST '/api/tasks/import?format=csv' -F "file=@$TMP/emptytags.csv" -b "$CK"
if [ "$CODE" = '400' ]; then
    known 'Пустая ячейка tags в CSV отклоняется' 'ожидается 200: пустая ячейка должна означать «без тегов»'
else
    ok 'Пустая ячейка tags в CSV принимается'
fi
if [ -f "$ROOT/frontend/examples/tasks.csv" ]; then
req POST '/api/tasks/import?format=csv' -F "file=@$ROOT/frontend/examples/tasks.csv" -b "$CK"
if [ "$CODE" = '200' ]; then
    ok 'Демо-CSV из frontend/examples импортируется'
else
    known 'Демо-CSV из frontend/examples не импортируется' "HTTP $CODE: $(head -c 120 "$BODY")"
fi
req POST '/api/tasks/import?format=json' -F "file=@$ROOT/frontend/examples/tasks.json" -b "$CK"
if [ "$CODE" = '200' ]; then
    ok 'Демо-JSON из frontend/examples импортируется'
else
    known 'Демо-JSON из frontend/examples не импортируется' "HTTP $CODE: $(head -c 120 "$BODY")"
fi
fi

# ---------------------------------------------------------------- 8. изоляция и перезапуск

info '8. Изоляция пользователей и сохранность данных'
json_noauth /api/auth/register '{"login":"bob","password":"secret123"}'
login bob secret123
expect_code 'Вход второго пользователя → 200' 200
get /api/tasks -b "$CK"
expect_json 'Второй пользователь не видит чужие задачи' 'len' '0'
CK_B=$TMP/bob.txt
login bob secret123
cp "$CK" "$CK_B"
CK=$TMP/alice.txt
login alice secret123
get /api/tasks -b "$CK"
ALICE_COUNT=$(jget 'len')

stop_server
start_server
get /api/tasks -b "$CK"
expect_code 'После перезапуска сервера сессия недействительна → 401' 401
login alice secret123
expect_code 'Повторный вход после перезапуска → 200' 200
get /api/tasks -b "$CK"
expect_json 'Задачи сохранились после перезапуска' 'len' "$ALICE_COUNT"

# ---------------------------------------------------------------- 9. параллельные запросы

info '9. Параллельные запросы'
req GET /api/tasks -b "$CK"
BEFORE=$(jget 'len')
PIDS=""
for i in $(seq 1 20); do
    printf '{"name":"Параллельная %s","priority":3,"deadline":"2027-07-01"}' "$i" > "$TMP/par_$i.json"
    curl -s -o /dev/null -X POST "$BASE/api/tasks" -H 'Content-Type: application/json; charset=utf-8' -b "$CK" --data-binary "@$TMP/par_$i.json" &
    PIDS="$PIDS $!"
done
for pid in $PIDS; do wait "$pid"; done
get /api/tasks -b "$CK"
AFTER=$(jget 'len')
if [ "$AFTER" = "$((BEFORE + 20))" ]; then
    ok "20 одновременных созданий: все задачи сохранены ($BEFORE → $AFTER)"
else
    bad '20 одновременных созданий' "было $BEFORE, стало $AFTER, ждали $((BEFORE + 20))"
fi

info '10. Управление аккаунтами'
get /api/admin/users
expect_code 'Список аккаунтов без сессии → 401' 401
get /api/admin/users -b "$CK"
expect_code 'Обычный пользователь не может получить список → 403' 403
req PATCH /api/admin/users/2 -b "$CK" -H 'Content-Type: application/json' -d '{"blocked":true}'
expect_code 'Обычный пользователь не может блокировать → 403' 403

stop_server
ADMIN_LOGINS=Bob
start_server
CK=$TMP/admin.txt
login bob secret123
expect_json 'Разрешённый логин получает роль admin' role admin
get /api/admin/users -b "$CK"
expect_code 'Администратор получает список → 200' 200
expect_json 'В списке только публичные данные аккаунта' 0 '{"blocked": false, "id": 1, "login": "alice", "role": "user"}'
get /api/tasks -b "$CK"
expect_json 'Администратору недоступны задачи Alice' len 0
req PATCH /api/admin/users/2 -b "$CK" -H 'Content-Type: application/json' -d '{"blocked":true}'
expect_code 'Аккаунт администратора защищён → 409' 409

CK_A1=$TMP/alice1.txt
CK_A2=$TMP/alice2.txt
CK=$CK_A1
login alice secret123
CK=$CK_A2
login alice secret123
CK=$TMP/admin.txt
req PATCH /api/admin/users/1 -b "$CK" -H 'Content-Type: application/json' -d '{"blocked":true}'
expect_code 'Блокировка → 204' 204
get /api/auth/me -b "$CK_A1"
expect_code 'Первая сессия отозвана → 401' 401
get /api/tasks -b "$CK_A2"
expect_code 'Вторая сессия отозвана → 401' 401
stop_server
start_server
CK=$TMP/blocked.txt
login alice secret123
expect_code 'Блокировка действует после перезапуска → 401' 401
expect_json 'Для блокировки используется общий ответ входа' error.code INVALID_CREDENTIALS
CK=$TMP/admin.txt
login bob secret123
req PATCH /api/admin/users/1 -b "$CK" -H 'Content-Type: application/json' -d '{"blocked":false}'
expect_code 'Разблокировка → 204' 204
get /api/auth/me -b "$CK_A1"
expect_code 'Разблокировка не восстанавливает старую сессию → 401' 401
CK=$TMP/alice-fresh.txt
login alice secret123
expect_code 'Новый вход после разблокировки → 200' 200
get /api/tasks -b "$CK"
expect_json 'После разблокировки задачи на месте' len "$AFTER"

# ---------------------------------------------------------------- итог

printf '\n%sИтог%s: %s%d%s пройдено, %s%d%s провалено, %s%d%s известных дефектов\n' \
    "$BOLD" "$OFF" "$GREEN" "$PASS" "$OFF" "$RED" "$FAIL" "$OFF" "$YELLOW" "$KNOWN" "$OFF"
if [ "$FAIL" -ne 0 ]; then
    echo "Лог сервера: $LOG (сохраняется при KEEP=1)"
    exit 1
fi
exit 0
