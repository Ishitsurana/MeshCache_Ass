# Mesh Cache

Mesh Cache is a C++17 content-addressed file cache for two or more TCP peers. Each peer keeps its own object store. A client can request an object by its SHA-256 ID, verify the received bytes, and retain a local copy for later use.

## What is included

| Capability | Behavior |
| --- | --- |
| Local storage | Store binary files by content ID and retrieve them by ID. |
| Deduplication | Repeated content uses the existing object. |
| Integrity | Check stored and received bytes against the requested SHA-256 ID. |
| TCP peers | Serve objects and fetch missing objects from a named peer. |
| Concurrency | Four server workers handle requests from a bounded queue. |
| Docker | Build and run two peers with separate persistent volumes. |
| Verification | A CTest integration test exercises storage, transfer, concurrency, and failures. |

## Quick start with Docker

Install Docker with the Compose plugin, then run these commands from the repository root.

```sh
docker compose up -d --build
docker compose exec -T peer-a sh -c 'printf "hello mesh\n" > /tmp/example.txt'
HASH=$(docker compose exec -T peer-a mesh-cache put /tmp/example.txt /data | awk '{print $NF}')
docker compose exec -T peer-b mesh-cache fetch "$HASH" /data peer-a 7000
docker compose exec -T peer-b mesh-cache get "$HASH" /data /tmp/restored.txt
docker compose exec -T peer-b cat /tmp/restored.txt
docker compose stop
```

The two named volumes retain their objects when the services stop. Run `docker compose start` to resume them. The build runs the integration test before producing the runtime image.

## Build locally

Requirements are a C++17 compiler, CMake 3.16 or newer, OpenSSL development libraries, and Python 3 for the integration test. On Ubuntu, install `build-essential cmake libssl-dev python3`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/mesh-cache --help
```

## Commands

| Command | Purpose |
| --- | --- |
| `put <file> <store>` | Store a file and print its content ID. |
| `get <sha256> <store> <output>` | Verify and restore a local object. |
| `verify <sha256> <store>` | Recompute the local object's hash. |
| `serve <store> <port>` | Serve objects from a store until interrupted. |
| `fetch <sha256> <store> <host> <port>` | Fetch a missing object and verify it before storing. |

Object IDs are 64 lowercase hexadecimal characters. Objects are limited to 64 MiB and are read into memory. The protocol uses plain TCP and is intended for a trusted development network.

## Reviewer guide

- [Architecture and design decisions](docs/architecture.md)
- [Wire protocol](docs/protocol.md)
- [Testing and failure cases](docs/testing.md)
- [Docker walkthrough](docs/docker.md)

## Project layout

```text
include/mesh/    Public interfaces for storage and networking
src/cache.cpp   Content addressing and local object storage
src/network.cpp TCP client, server, and worker pool
src/main.cpp    Command-line entry point
tests/          Integration test
docs/           Design, protocol, testing, and deployment notes
```
