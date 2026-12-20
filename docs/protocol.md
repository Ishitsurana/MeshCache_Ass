# TCP protocol

## Framing

Each connection carries one request and one response. Headers are ASCII lines ending in a newline. The response body, when present, contains exactly the number of raw bytes declared in the header.

| Direction | Message | Meaning |
| --- | --- | --- |
| Client to server | `GET <sha256>\n` | Request a lowercase 64-character content ID. |
| Server to client | `OK <size>\n` | Followed immediately by `size` bytes. |
| Server to client | `ERR bad-request\n` | The request header is invalid. |
| Server to client | `ERR unavailable\n` | The object could not be read or verified. |

The receiver limits headers to 128 bytes and objects to 64 MiB. A zero-length object is valid. Connections close after the response.

## Example exchange

```text
Client  GET <64 lowercase hex characters>\n
Server  OK 11\n
Server  hello mesh\n
```

The newline in the example body is part of the 11-byte payload. Binary bodies may contain any byte values. The length, rather than a delimiter in the body, determines where the object ends.

## Failure behavior

Socket operations use ten-second send and receive timeouts. The client reports an error if the connection closes early, the declared length is invalid, or the downloaded hash differs from the requested ID. A failed fetch does not insert the received bytes into the local store.

The protocol has no authentication or encryption. Use it on a trusted network for the project demonstration.
