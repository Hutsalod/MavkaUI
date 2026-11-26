# Збирає Мавку 1.2.0 (linux-x86_64) у контейнері. Ціль працює лише на GNU/Linux x86_64.
FROM --platform=linux/amd64 ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    clang lld llvm git curl xz-utils ca-certificates make \
 && rm -rf /var/lib/apt/lists/*

ARG TSIL_URL="https://github.com/tsil-ukr/files/raw/main/%D0%B2%D0%B8%D0%BF%D1%83%D1%81%D0%BA%D0%B8-%D1%86%D1%96%D0%BB%D1%96/0.86.0/%D1%86%D1%96%D0%BB%D1%8C-0.86.0-%D0%BB%D1%96%D0%BD%D1%83%D0%BA%D1%81-%D1%96%D0%BA%D1%8186_64.tar.xz"
RUN mkdir -p /opt/tsil && curl -fsSL "$TSIL_URL" | tar -xJ -C /opt/tsil \
 && ln -s /opt/tsil/ціль-0.86.0-лінукс-ікс86_64/програми/ціль /usr/local/bin/ціль

RUN git clone https://github.com/mavka-ukr/mavka.git /opt/mavka \
 && git -C /opt/mavka checkout c9b8ba224a7967c9caa1328bae2ed1e7c68fa5cc
WORKDIR /opt/mavka
RUN bash scripts/build.sh release linux-x86_64 \
 && ln -s /opt/mavka/будування/1.2.0/лінукс-ікс86_64/випуск/готове/мавка /usr/local/bin/мавка

WORKDIR /work
ENTRYPOINT ["мавка"]
