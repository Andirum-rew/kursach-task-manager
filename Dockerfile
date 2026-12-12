# ---------- Этап 1: сборка ----------
FROM ubuntu:24.04 AS build

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        libsqlite3-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .

# Release-сборка: именно такие бинарники используются для замеров производительности.
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j"$(nproc)"

# Тесты выполняются на этапе сборки: если они падают, образ не собирается.
RUN ctest --test-dir build --output-on-failure

# ---------- Этап 2: запуск ----------
# Тот же базовый образ, что и при сборке: бинарники собраны с его версиями glibc и libstdc++.
FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends libsqlite3-0 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Скомпилированные бинарники (сервер, тесты и бенчмарк)
COPY --from=build /src/build /app/bin

# Тестовые данные нужны data_files_test: путь к ним зашит на этапе сборки.
COPY --from=build /src/tests/data /src/tests/data

# Веб-интерфейс и документация (Swagger: http://localhost:8080/docs/swagger.html)
COPY frontend /app/web
COPY docs /app/web/docs

COPY docker/entrypoint.sh /usr/local/bin/entrypoint.sh
RUN sed -i 's/\r$//' /usr/local/bin/entrypoint.sh && chmod +x /usr/local/bin/entrypoint.sh

# Пользователи и задачи хранятся здесь; том сохраняет данные между запусками.
ENV DATA_DIR=/data
VOLUME ["/data"]

EXPOSE 8080

ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
CMD ["serve"]
