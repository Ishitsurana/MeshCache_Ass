# Mesh Cache

An early C++17 milestone for a two-peer content-addressable file cache. The current implementation provides a local SHA-256 object store with deduplication and integrity verification.

## Current scope

- `put` hashes a file and stores it by its content ID. Repeated content reuses the stored object.
- `get` checks the stored content against the requested hash before restoring it.
- `verify` checks an existing object and reports a failure if its contents changed.
- TCP peers, concurrent requests, and BLAKE3 support are still to be implemented.

## Build

Requirements: a C++17 compiler, CMake 3.16 or newer, and OpenSSL development libraries.

```sh
cmake -S . -B build
cmake --build build
./build/mesh-cache --help
```

On Ubuntu, install the dependencies with `apt install build-essential cmake libssl-dev`.

## Try the local cache

```sh
printf 'hello mesh\n' > example.txt
./build/mesh-cache put example.txt ./cache
./build/mesh-cache put example.txt ./cache
```

The first command prints a SHA-256 ID. The second reports that the content is already cached. Substitute that ID in the following commands:

```sh
./build/mesh-cache verify <sha256> ./cache
./build/mesh-cache get <sha256> ./cache restored.txt
```

Objects are stored under `cache/<first-two-hash-characters>/<remaining-hash-characters>`. The program currently reads each file into memory, so large file streaming is a future improvement.
