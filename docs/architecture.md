# Architecture

## Overview

Each process can serve its local store and act as a client when the `fetch` command is invoked. The content ID is the SHA-256 digest of the file bytes. Original filenames do not participate in addressing.

```text
Peer A store                 Peer B store
     |                            ^
     v                            |
 TCP server <--- GET hash --- fetch client
            --- object bytes --->
                              verify SHA-256
```

## Components

| Component | Responsibility |
| --- | --- |
| `cache.cpp` | Read and write objects, calculate SHA-256, validate IDs, and verify stored bytes. |
| `network.cpp` | Resolve peers, exchange framed messages, and dispatch requests to workers. |
| `main.cpp` | Parse commands and turn exceptions into messages and exit codes. |
| `mesh_core` | CMake library shared by the executable and its implementation. |

## Storage layout

The first two characters of the hash select a directory and the remaining 62 characters form the filename. This spreads objects across up to 256 directories. A repeated `put` verifies the existing object and returns a deduplication result.

New objects are written to a temporary file in the destination directory and then renamed. Readers therefore see the completed object after the rename. Separate processes use their process IDs in temporary filenames.

## Transfer lifecycle

1. The client checks its own store for the requested ID.
2. If the object is present, the client verifies it and finishes locally.
3. Otherwise, the client connects to the requested peer and sends the ID.
4. The server reads and verifies the object before returning its bytes.
5. The client hashes the received bytes and stores them only when the ID matches.

## Concurrency

The server accepts connections into a queue of at most 64 pending sockets. Four workers take requests from the queue. A mutex protects the queue, and a condition variable wakes workers when work arrives. Each worker owns its socket until the request ends. When the queue is full, new connections are closed.

## Tradeoffs

The 64 MiB limit keeps memory use bounded per object. Each worker may hold an object in memory, so total memory use grows with active transfers. The current design has no eviction policy, discovery, replication scheduler, or streaming for large files. Peers are supplied explicitly on the command line. SHA-256 is the supported content ID algorithm.
