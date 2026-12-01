# Pinned build, check and emulation environment for the FreeRTOS book.
#   docker build -t freertos-book freertos/tools/docker
#   docker run --rm -v "$PWD/freertos":/book freertos-book sh tools/check-all.sh
FROM debian:trixie-slim@sha256:a72b4433de1cf7d6bae0c4cee74d0547f58601a643b3375f070c51600d63b6b2

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      gcc-arm-none-eabi=15:14.2.rel1-1 \
      libnewlib-arm-none-eabi=4.5.0.20241231-1 \
      make=4.4.1-2 git ca-certificates curl python3 \
      libicu76 \
 && rm -rf /var/lib/apt/lists/*

# Renode 1.17.1 (MIT), the emulator every lab runs on. The portable
# package carries its own .NET runtime.
ARG RENODE_VERSION=1.17.1
ARG RENODE_SHA256=ac94177678f0ad8f76f0a95bb1b8ad666b448d9a71545b1a06c80b3a847f8d9c
RUN curl -fsSL -o /tmp/renode.tar.gz \
      https://github.com/renode/renode/releases/download/v${RENODE_VERSION}/renode-${RENODE_VERSION}.linux-portable.tar.gz \
 && echo "${RENODE_SHA256}  /tmp/renode.tar.gz" | sha256sum -c - \
 && mkdir -p /opt/renode \
 && tar xzf /tmp/renode.tar.gz -C /opt/renode --strip-components=1 \
 && rm /tmp/renode.tar.gz \
 && ln -s /opt/renode/renode /usr/local/bin/renode

WORKDIR /book
