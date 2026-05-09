# ── Stage 1 : build ───────────────────────────────────────────────────────────
FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    cmake build-essential git ca-certificates \
    libcurl4-openssl-dev libssl-dev nlohmann-json3-dev \
    && rm -rf /var/lib/apt/lists/*

# Paho MQTT C
RUN git clone --depth=1 --branch v1.3.13 \
        https://github.com/eclipse/paho.mqtt.c.git /src/paho.mqtt.c \
    && cmake -S /src/paho.mqtt.c -B /src/paho.mqtt.c/build \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/opt/paho \
        -DPAHO_WITH_SSL=ON \
        -DPAHO_BUILD_STATIC=OFF \
        -DPAHO_BUILD_SHARED=ON \
        -DPAHO_ENABLE_TESTING=OFF \
        -DPAHO_BUILD_SAMPLES=OFF \
    && cmake --build /src/paho.mqtt.c/build --parallel \
    && cmake --install /src/paho.mqtt.c/build \
    && rm -rf /src/paho.mqtt.c

# Paho MQTT C++
RUN git clone --depth=1 --branch v1.4.0 \
        https://github.com/eclipse/paho.mqtt.cpp.git /src/paho.mqtt.cpp \
    && cmake -S /src/paho.mqtt.cpp -B /src/paho.mqtt.cpp/build \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/opt/paho \
        -DCMAKE_PREFIX_PATH=/opt/paho \
        -DPAHO_WITH_SSL=ON \
        -DPAHO_BUILD_STATIC=OFF \
        -DPAHO_BUILD_SHARED=ON \
        -DPAHOMQTTPP3_BUILD_SAMPLES=OFF \
        -DPAHO_BUILD_DOCUMENTATION=OFF \
    && cmake --build /src/paho.mqtt.cpp/build --parallel \
    && cmake --install /src/paho.mqtt.cpp/build \
    && rm -rf /src/paho.mqtt.cpp

WORKDIR /app
COPY CMakeLists.txt .
COPY src/ ./src/

RUN cmake -S . -B build \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_PREFIX_PATH=/opt/paho \
        -DCMAKE_INSTALL_PREFIX=/app/dist \
    && cmake --build build --parallel \
    && cmake --install build

# ── Stage 2 : runtime ─────────────────────────────────────────────────────────
FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    libcurl4 libssl3 ca-certificates \
    && rm -rf /var/lib/apt/lists/*

COPY --from=builder /opt/paho/lib/libpaho*.so* /usr/local/lib/
COPY --from=builder /app/dist/bin/idfm-connector /usr/local/bin/idfm-connector

RUN ldconfig

VOLUME ["/config"]
VOLUME ["/certs"]

ENTRYPOINT ["/usr/local/bin/idfm-connector", "/config/config.json"]
