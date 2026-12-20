import concurrent.futures
import hashlib
import pathlib
import socket
import subprocess
import sys
import tempfile
import time


def main():
    executable = sys.argv[1]

    def run(*args, success=True):
        result = subprocess.run([executable, *map(str, args)], capture_output=True, text=True, timeout=20)
        if (result.returncode == 0) != success:
            raise AssertionError(f"{args}: exit {result.returncode}\n{result.stdout}\n{result.stderr}")
        return result.stdout

    with tempfile.TemporaryDirectory(prefix="mesh-test-") as directory:
        root = pathlib.Path(directory)
        source, peer_a, peer_b = root / "source.bin", root / "a", root / "b"
        content = bytes(range(256)) * 100
        source.write_bytes(content)
        digest = hashlib.sha256(content).hexdigest()
        assert "Stored:" in run("put", source, peer_a)
        assert "deduplicated" in run("put", source, peer_a)
        assert "Integrity OK" in run("verify", digest, peer_a)
        restored = root / "restored.bin"
        run("get", digest, peer_a, restored)
        assert restored.read_bytes() == content
        run("verify", "../invalid", peer_a, success=False)
        run("put", root / "missing", peer_a, success=False)

        with socket.socket() as reservation:
            reservation.bind(("127.0.0.1", 0))
            port = reservation.getsockname()[1]
        server = subprocess.Popen([executable, "serve", str(peer_a), str(port)],
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            for _ in range(100):
                if server.poll() is not None:
                    raise AssertionError(f"server exited: {server.communicate()}")
                try:
                    with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                        break
                except OSError:
                    time.sleep(0.05)
            else:
                raise AssertionError("server did not start")

            assert "Fetched and verified" in run("fetch", digest, peer_b, "127.0.0.1", port)
            assert "Already cached" in run("fetch", digest, peer_b, "127.0.0.1", port)
            run("get", digest, peer_b, restored)
            assert restored.read_bytes() == content
            run("fetch", "0" * 64, peer_b, "127.0.0.1", port, success=False)

            def concurrent_fetch(index):
                run("fetch", digest, root / f"client-{index}", "127.0.0.1", port)

            with concurrent.futures.ThreadPoolExecutor(max_workers=8) as executor:
                list(executor.map(concurrent_fetch, range(16)))

            object_file = peer_a / digest[:2] / digest[2:]
            object_file.write_bytes(b"changed")
            run("verify", digest, peer_a, success=False)
            run("fetch", digest, root / "corrupt-client", "127.0.0.1", port, success=False)
        finally:
            server.terminate()
            try:
                server.communicate(timeout=15)
            except subprocess.TimeoutExpired:
                server.kill()
                server.communicate()
    print("Local storage, TCP transfer, concurrent clients and failure cases passed.")


if __name__ == "__main__":
    main()
