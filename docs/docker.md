# Docker walkthrough

## Services and data

Compose builds the same image for `peer-a` and `peer-b`. Each service listens on port 7000 inside the Compose network and has its own named volume mounted at `/data`. Compose resolves the service names inside that network.

## Demonstrate a transfer

Run the quick start in the [README](../README.md). To inspect each step separately, start the services and create an example file.

```sh
docker compose up -d --build
docker compose exec -T peer-a sh -c 'printf "hello mesh\n" > /tmp/example.txt'
docker compose exec -T peer-a mesh-cache put /tmp/example.txt /data
```

Copy the printed hash into the shell variable below.

```sh
HASH=replace_with_printed_hash
docker compose exec -T peer-b mesh-cache fetch "$HASH" /data peer-a 7000
docker compose exec -T peer-b mesh-cache verify "$HASH" /data
docker compose exec -T peer-b mesh-cache get "$HASH" /data /tmp/restored.txt
docker compose exec -T peer-b cat /tmp/restored.txt
```

Run the fetch again to see the local cache hit. Run `docker compose logs` to inspect the servers and `docker compose stop` to stop them. The named volumes remain available for the next run.

## Image build

The Dockerfile uses a build stage with the compiler, CMake, OpenSSL development files, and Python. It compiles the program and runs CTest. The runtime stage contains the executable and OpenSSL runtime library.
