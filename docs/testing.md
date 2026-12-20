# Testing

## Run the integration test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

CTest registers `mesh-integration` when Python 3 is available. The test uses a temporary directory and a local TCP port, starts a server process, and removes its temporary files when finished.

## Coverage

| Scenario | Expected result |
| --- | --- |
| Store binary content twice | First store succeeds and the second reports a duplicate. |
| Retrieve a local object | Restored bytes match the source. |
| Fetch from a peer | The receiving store contains the verified object. |
| Fetch again | The client uses its local copy. |
| Concurrent fetches | Sixteen clients complete against the server worker pool. |
| Missing object | The client reports failure. |
| Modified object | Verification and remote retrieval reject the object. |
| Invalid ID or missing input | The command exits with an error. |

The test checks process exit codes and compares bytes. Docker builds also run this test in the Linux build stage.

## Interpreting results

A passing integration test demonstrates the listed paths on the current machine. It does not establish throughput, long-running stability, or behavior across every operating system and network condition.
