FROM ubuntu:24.04 AS build
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    build-essential cmake libssl-dev python3 && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY CMakeLists.txt ./
COPY include ./include
COPY src ./src
COPY tests ./tests
RUN cmake -S . -B build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release && \
    cmake --build build -j && ctest --test-dir build --output-on-failure

FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    libssl3t64 libstdc++6 && rm -rf /var/lib/apt/lists/*
COPY --from=build /app/build/mesh-cache /usr/local/bin/mesh-cache
WORKDIR /data
ENTRYPOINT ["/usr/local/bin/mesh-cache"]
CMD ["--help"]
