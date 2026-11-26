#!/bin/bash
# Використання:
#   ./run.sh                 — зібрати образ і прогнати тести Мавки (перевірка, що все працює)
#   ./run.sh examples/x.м    — виконати ваш файл .м
set -e
cd "$(dirname "$0")"
command -v docker >/dev/null || { echo "Потрібен Docker Desktop: https://www.docker.com/products/docker-desktop"; exit 1; }
if ! docker info >/dev/null 2>&1; then
  echo "Docker встановлено, але не запущено. Запускаю Docker Desktop..."
  open -a Docker 2>/dev/null || true
  for i in $(seq 1 60); do docker info >/dev/null 2>&1 && break; sleep 2; done
  docker info >/dev/null 2>&1 || { echo "Docker не стартував. Запустіть Docker Desktop вручну й повторіть."; exit 1; }
fi
docker build --platform linux/amd64 -t mavkaui .
if [ "$1" = "dev" ]; then
  # ./run.sh dev examples/файл.м — інтерактивний перегляд у браузері (http://localhost:8765)
  docker rm -f mavkaui-dev >/dev/null 2>&1 || true
  docker run -d --rm --name mavkaui-dev --platform linux/amd64 -v "$PWD:/work" --entrypoint sleep mavkaui infinity >/dev/null
  trap 'docker rm -f mavkaui-dev >/dev/null 2>&1' EXIT
  python3 tools/dev_server.py "${2:-examples/лічильник.м}"
elif [ "$1" = "ios-export" ]; then
  # ./run.sh ios-export — згенерувати C-джерела Мавки для Xcode в ios/MavkaCore
  docker run --rm --platform linux/amd64 --entrypoint bash -v "$PWD:/work" mavkaui /work/scripts/export-ios-sources.sh
elif [ -z "$1" ]; then
  docker run --rm --platform linux/amd64 --entrypoint bash mavkaui -c "cd /opt/mavka && bash scripts/test.sh /usr/local/bin/мавка 2>&1 | tail -15"
else
  docker run --rm -i --platform linux/amd64 -v "$PWD:/work" mavkaui "$@"
fi
