# Mesh Cache

Mesh Cache is a small file cache written in C++17. Two peers can exchange files over TCP using the SHA-256 hash of the file as its ID. Each peer has its own local store.

For example, if peer A already has a file, peer B can fetch it using its hash. Peer B checks the received bytes and saves them locally. The next fetch of the same file uses that local copy.

## How it works

When a file is added with `put`, the program calculates its SHA-256 hash using OpenSSL. The hash becomes the object ID. The first two characters select a directory and the rest become the filename.

```text
input file -> SHA-256 -> cache/ab/cdef...
```

Two files with identical contents get the same ID, even if their filenames differ. If the object is already in the store, `put` checks it and reports a cache hit.

For a remote fetch, the steps are as follows.

1. Check the local store for the requested ID.
2. If it is missing, connect to the peer and send the ID.
3. The peer reads the object and sends its size followed by its bytes.
4. The receiving peer checks the hash and stores the object locally.

The server has four worker threads. Incoming connections wait in a bounded queue, with a mutex protecting the queue and a condition variable waking the workers.

## Build locally

You need a C++17 compiler, CMake 3.16 or newer, and the OpenSSL development libraries. Python 3 is used for the integration test. On Ubuntu, the packages are `build-essential cmake libssl-dev python3`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/mesh-cache --help
```

## Try it with Docker

Docker Compose starts two peers on the same network. Each has a separate volume for its files.

```sh
docker compose up -d --build
docker compose exec -T peer-a sh -c 'printf "hello mesh\n" > /tmp/example.txt'
HASH=$(docker compose exec -T peer-a mesh-cache put /tmp/example.txt /data | awk '{print $NF}')
docker compose exec -T peer-b mesh-cache fetch "$HASH" /data peer-a 7000
docker compose exec -T peer-b mesh-cache get "$HASH" /data /tmp/restored.txt
docker compose exec -T peer-b cat /tmp/restored.txt
```

The last command should print `hello mesh`. Run the fetch again to see the local cache hit.

```sh
docker compose exec -T peer-b mesh-cache fetch "$HASH" /data peer-a 7000
docker compose stop
```

The volumes keep the stored objects when the services stop. Use `docker compose start` to resume them. The Docker build compiles the project and runs the integration test in its build stage.

## Commands

| Command | What it does |
| --- | --- |
| `put <file> <store>` | Add a file and print its content ID. |
| `get <sha256> <store> <output>` | Check a local object and write it to a file. |
| `verify <sha256> <store>` | Check that the stored bytes match the ID. |
| `serve <store> <port>` | Serve objects from a local store. |
| `fetch <sha256> <store> <host> <port>` | Get an object from a peer if it is missing locally. |

To run without Docker, start `./build/mesh-cache serve ./cache-a 7000` in one terminal. Add a file to `./cache-a` with `put`, then use its printed hash with `fetch` from another terminal. The host can be `127.0.0.1` when both commands run on the same machine.

## TCP messages

One connection handles one request. The client sends `GET <sha256>\n`. The server replies with `OK <size>\n` followed by exactly that many bytes. It replies with `ERR bad-request\n` for an invalid request or `ERR unavailable\n` when it cannot return the object.

The client checks the size and hash before saving the response. Socket send and receive operations have a ten-second timeout. Objects are limited to 64 MiB and are currently read into memory.

## Project files

```text
include/mesh/    Storage and network interfaces
src/cache.cpp   Hashing and local object storage
src/network.cpp TCP client, server and worker threads
src/main.cpp    Command-line interface
tests/          Integration test
Dockerfile      Build and runtime images
compose.yaml    Two local peers
```

## Testing

The integration test stores binary data, checks duplicate storage, retrieves the original bytes, and fetches the object over TCP. It also runs concurrent clients and checks missing objects, invalid IDs, and modified stored content.

The project uses plain TCP for a trusted development network. It does not currently include peer discovery, automatic eviction, or streaming for large files. SHA-256 is the supported hash algorithm.
