# ---------- Этап 1: сборка ----------
FROM ubuntu:24.04 AS build

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .

# Release-сборка: именно такие бинарники используются для замеров производительности.
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j"$(nproc)"

# Тесты выполняются на этапе сборки: если они падают, образ не собирается.
RUN ctest --test-dir build --output-on-failure

# ---------- Этап 2: запуск ----------
FROM debian:bookworm-slim

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install -y --no-install-recommends python3 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Скомпилированные бинарники (тесты и бенчмарк)
COPY --from=build /src/build /app/bin

# Тестовые данные нужны data_files_test: путь к ним зашит на этапе сборки.
COPY --from=build /src/tests/data /src/tests/data

# Веб-интерфейс и документация
COPY frontend /app/web
COPY docs /app/web/docs

COPY docker/entrypoint.sh /usr/local/bin/entrypoint.sh
RUN chmod +x /usr/local/bin/entrypoint.sh

EXPOSE 8080

ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
CMD ["serve"]
