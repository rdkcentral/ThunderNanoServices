# Private COM-RPC QA Test Plugins

## 1. Overview

Two plugins let the Python QA framework test Thunder's Private COM-RPC feature without implementing a COM-RPC client itself.

| Plugin                | Purpose                                                                                                                         |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------- |
| `PrivateComRPCTest`   | Server. A thin plugin shell that launches `PrivateComRPCTestImplementation` out-of-process and exposes `IPrivateComRPC` on its own private COM-RPC endpoint. |
| `PrivateComRPCClient` | Client. Exposes a JSON-RPC API for QA and calls the server by connecting **directly to the server's private endpoint**.         |

```text
Python QA Framework
        |  HTTP / JSON-RPC
        v
PrivateComRPCClient   (in Thunder)
        |  COM-RPC over the private endpoint (default /tmp/privatecomrpctest)
        v
PrivateComRPCTest     (shell in Thunder)
        |  hands out the proxy to the implementation
        v
PrivateComRPCTestImplementation   (separate ThunderPlugin process)
        v
ProcessLargeData()
```

Why the server is split in two:

- The shell (`PrivateComRPCTest`) calls `Root<IPrivateComRPC>()`, so the implementation runs in its own `ThunderPlugin` process. Without that call the plugin would run inside the Thunder daemon and no COM-RPC marshalling would happen.
- The shell refuses to activate if the implementation would run in-process (`_connectionId == 0`).
- The client connects to the private endpoint. It does not use the plugin-shell lookup by callsign, and it has no fallback. If the endpoint is not reachable, the call fails.

---

# Part 1: QA Usage

## 2. Build and Install

```bash
cmake -S ThunderNanoServices -B build/ThunderNanoServices -DPLUGIN_PRIVATECOMRPCTEST=ON
cmake --build build/ThunderNanoServices --target install
```

Check that both libraries are installed:

```bash
ls install/lib/thunder/plugins/ | grep PrivateComRPC
```

```text
libThunderPrivateComRPCClient.so
libThunderPrivateComRPCTest.so
```

Optional: `-DPRIVATECOMRPCTEST_TESTS=ON` also builds the GTest suite (see section 9).

### CMake options

| Option                                    | Default                | Meaning                                                                  |
| ----------------------------------------- | ---------------------- | ------------------------------------------------------------------------ |
| `PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR`   | `/tmp/privatecomrpctest` | Private endpoint opened by the server plugin                           |
| `PLUGIN_PRIVATECOMRPCCLIENT_ENDPOINT`     | same as the server value | Endpoint the client connects to. Must match the server's endpoint      |
| `PLUGIN_PRIVATECOMRPCCLIENT_SERVER_CALLSIGN` | `PrivateComRPCTest` | Class/callsign name the client passes when it opens the interface        |
| `PLUGIN_PRIVATECOMRPCTEST_STARTMODE` / `PLUGIN_PRIVATECOMRPCCLIENT_STARTMODE` | server: see CMake, client: `Deactivated` | Start mode of each plugin |

If you change the server endpoint, rebuild so the client picks up the same value, or set both options explicitly.

## 3. Configuration

Server (`PrivateComRPCTest.conf.in`):

```text
communicator = "@PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR@"

configuration = JSON()
root = JSON()
root.add("mode", "Local")
configuration.add("root", root)
```

- `communicator` opens the private endpoint when the plugin activates.
- `configuration.root.mode = Local` is read by `Root<>()` and makes the implementation run in a separate process. It is not the top-level `root` field.

Client (`PrivateComRPCClient.conf.in`):

```text
configuration = JSON()
configuration.add("callsign", "@PLUGIN_PRIVATECOMRPCCLIENT_SERVER_CALLSIGN@")
configuration.add("endpoint", "@PLUGIN_PRIVATECOMRPCCLIENT_ENDPOINT@")
```

- `endpoint` is required. If it is empty the client fails to initialize with `The "endpoint" of the private COM-RPC communicator must be configured`.
- If `callsign` is missing or empty the client uses `PrivateComRPCTest`.

The JSON-RPC HTTP port comes from the Thunder deployment, not from these plugins. The examples assume `http://127.0.0.1:55555/jsonrpc`.

Docker note: if Thunder runs in a container, set `"binding": "0.0.0.0"` in Thunder's `config.json` and publish the port (`-p 55555:55555`). With `127.0.0.1` binding, `curl` from the host gets "connection reset".

## 4. Activate the Plugins

The client's default start mode is `Deactivated`, so activate both. Server first, then the client:

```bash
curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":1,"method":"Controller.activate","params":{"callsign":"PrivateComRPCTest"}}'
curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":2,"method":"Controller.activate","params":{"callsign":"PrivateComRPCClient"}}'
```

Both return `"result": null`. Before the client is active, every call returns `-31002 "The service is not active."`.

After activating the server, a `ThunderPlugin ... -c PrivateComRPCTestImplementation` process exists and `/tmp/privatecomrpctest` is present (inside the Thunder host or container):

```bash
ps -eo pid,ppid,args | grep "[P]rivateComRPCTestImplementation"
ls -l /tmp/privatecomrpctest
```

---

# Part 2: Test Cases

The QA method is `PrivateComRPCClient.processLargeData`.

| Request parameter | Type    | Description                                               |
| ----------------- | ------- | --------------------------------------------------------- |
| `payload`         | string  | Data sent to the server (max 65535 bytes)                 |
| `delayMs`         | uint32  | Server-side delay in milliseconds, default `0`            |
| `echo`            | boolean | Whether the server returns the payload, default `true`    |

| Response parameter | Type   | Description                |
| ------------------ | ------ | -------------------------- |
| `response`         | string | Response from the server   |

Results below were observed on a Debug build with the client and server active.

## TC-01: Small payload, echo on

```bash
curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":1,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"Hello Private COMRPC","delayMs":0,"echo":true}}'
```

Expected: `{"jsonrpc":"2.0","id":1,"result":{"response":"Hello Private COMRPC"}}`

## TC-02: Empty payload

```bash
curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":2,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"","delayMs":0,"echo":true}}'
```

Expected: error `-31030 "ERROR_BAD_REQUEST"`. The server implementation rejects an empty payload.

## TC-03: Echo disabled

```bash
curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":3,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"Echo should be disabled","delayMs":0,"echo":false}}'
```

Expected: success with `"response": ""`.

## TC-04: Delayed processing

```bash
time curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":4,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"Delayed Private COMRPC","delayMs":1000,"echo":true}}'
```

Expected: the payload is echoed after about 1 second.

## TC-05: 32 KB payload

```bash
PAYLOAD=$(head -c 32768 /dev/zero | tr '\0' 'A'); curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d "$(printf '{"jsonrpc":"2.0","id":5,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"%s","delayMs":0,"echo":true}}' "$PAYLOAD")"
```

Expected: success, the same 32768 bytes come back.

## TC-06: Maximum payload (65535 bytes)

```bash
PAYLOAD=$(head -c 65535 /dev/zero | tr '\0' 'B'); curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d "$(printf '{"jsonrpc":"2.0","id":6,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"%s","delayMs":0,"echo":true}}' "$PAYLOAD")"
```

Expected: success, all 65535 bytes come back. This is the largest size the 16-bit text length can carry.

## TC-07: Payload above the 16-bit limit (65536 bytes)

COM-RPC text uses a 16-bit length. In a Debug build, 65535 bytes is the largest size a call can carry. Both plugins therefore return `ERROR_BAD_REQUEST` for larger payloads before they reach COM-RPC.

```bash
PAYLOAD=$(head -c 65536 /dev/zero | tr '\0' 'C'); curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d "$(printf '{"jsonrpc":"2.0","id":7,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"%s","delayMs":0,"echo":true}}' "$PAYLOAD")"
```

Expected: error `-31030 "ERROR_BAD_REQUEST"`, Thunder stays up. This checks the guard, not COM-RPC behaviour at that size.

## TC-08: Large payload, echo off

```bash
PAYLOAD=$(head -c 32768 /dev/zero | tr '\0' 'E'); curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d "$(printf '{"jsonrpc":"2.0","id":8,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"%s","delayMs":0,"echo":false}}' "$PAYLOAD")"
```

Expected: success with `"response": ""`.

## TC-09: Large payload with delay

```bash
PAYLOAD=$(head -c 32768 /dev/zero | tr '\0' 'F'); time curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d "$(printf '{"jsonrpc":"2.0","id":9,"method":"PrivateComRPCClient.processLargeData","params":{"payload":"%s","delayMs":1000,"echo":true}}' "$PAYLOAD")"
```

Expected: the payload is echoed after about 1 second.

## TC-10 / TC-11: Plugin status

```bash
curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":10,"method":"Controller.status","params":{"callsign":"PrivateComRPCTest"}}'
curl -s http://127.0.0.1:55555/jsonrpc -H 'Content-Type: application/json' -d '{"jsonrpc":"2.0","id":11,"method":"Controller.status","params":{"callsign":"PrivateComRPCClient"}}'
```

Expected: `"state": "Activated"` for both.

## TC-12: Check that the private endpoint is really used

Run inside the Thunder host or container (the Thunder container has `grep` and `awk` but no `ss` or `netstat`):

```bash
grep -c privatecomrpctest /proc/net/unix          # socket lines
awk '$6=="03"' /proc/net/unix | wc -l             # connected sockets
```

Compare the numbers at idle and while a slow call is running (send TC-04 with `delayMs` 3000 and run the commands after one second).

Observed: idle 1 line and 2 connected, during a call 2 lines and 4 connected. The extra pair is the client's connection to the private endpoint. The client opens a new connection for every request and closes it afterwards.

## TC-13: Lifecycle

1. Deactivate the server: `Controller.deactivate` with `callsign` `PrivateComRPCTest`.
2. Call `PrivateComRPCClient.processLargeData`. Observed: error `-31002 "The service is not active."`.
3. `/tmp/privatecomrpctest` no longer exists.
4. Activate the server again. The socket is back and TC-01 passes.

---

# Part 3: QA Reference

## 6. Testing flow

```text
1. Start Thunder
2. Activate PrivateComRPCTest   (opens the endpoint, starts the implementation process)
3. Activate PrivateComRPCClient
4. Python QA sends PrivateComRPCClient.processLargeData
5. The client connects to the private endpoint and opens IPrivateComRPC
6. The implementation runs ProcessLargeData in its own process
7. The response returns through the client as JSON-RPC
```

## 7. Payload sizes

Recommended sizes: 0, small, 32 KB, 65535, 65536 bytes. 65536 is rejected by the guard (TC-07).

## 8. QA automation

Python only calls `PrivateComRPCClient.processLargeData` over JSON-RPC. It does not create a communicator, generate proxies or manage interface lifetimes.

## 9. GTest suite

With `-DPRIVATECOMRPCTEST_TESTS=ON` the binary is built at:

```text
build/ThunderNanoServices/tests/PrivateComRPC/PrivateComRPCTestPlugin/tests/PrivateComRPCTestIntegrationTests
```

The fixture sets `configuration.root.mode = Local` (implementation runs out-of-process) and an explicit private endpoint, `/tmp/privatecomrpctest-gtest`. Each test connects to that endpoint with `RPC::CommunicatorClient`, the same way the client plugin does.

| Test | What it checks |
| ---- | -------------- |
| `InterfaceIsAvailableThroughPrivateEndpoint` | `IPrivateComRPC` can be opened on the private endpoint |
| `OutOfProcessInterfaceIsAvailableByCallsign` | The regular callsign lookup also works (master communicator, not the endpoint) |
| `SmallPayloadIsProcessedThroughPrivateEndpoint` | Small echo round trip |
| `LargePayloadIsProcessed` | 60 KB echo |
| `DelayedLargePayloadIsProcessed` | 60 KB with a 2 s delay |
| `PayloadCanBeProcessedWithoutEcho` | Echo off returns an empty response |
| `EndpointIsClosedAfterDeactivateAndReopenedAfterActivate` | After deactivation a new connection fails; after reactivation it works again (runs last) |

Because the implementation runs in a `ThunderPlugin` child process, `ctest` needs `ThunderPlugin` on `PATH` and the QA proxystubs available. The test `ENVIRONMENT` sets both, and the proxystub path is also passed to the runtime.

---

# Part 4: Plugin Implementation

## PrivateComRPCTest (server shell)

- Implements `IPlugin` and `JSONRPC`. It does not implement `IPrivateComRPC` itself.
- `Initialize` calls `Root<IPrivateComRPC>(_connectionId, 2000, "PrivateComRPCTestImplementation")`, registers a remote-connection notification, and fails if the implementation is null or `_connectionId == 0`.
- The interface map uses `INTERFACE_AGGREGATE(IPrivateComRPC, _implementation)`. The private endpoint hands out this proxy.
- `Deinitialize` unregisters, releases the implementation, and terminates the remote connection. If the implementation process dies, the shell schedules its own deactivation.
- The direct JSON-RPC method `processLargeData` is kept. It forwards to the implementation and rejects a missing payload or a payload over 65535 bytes.

## PrivateComRPCTestImplementation

Runs in the `ThunderPlugin` child process and implements:

```cpp
virtual Core::hresult ProcessLargeData(
    const string& payload,
    const uint32_t delayMs,
    const bool echo,
    /* @out */ string& response) = 0;
```

An empty payload returns `ERROR_BAD_REQUEST`. It sleeps for `delayMs` if greater than 0, and returns the payload only when `echo` is true.

## PrivateComRPCClient

- Exposes `PrivateComRPCClient.processLargeData`.
- Rejects payloads over 65535 bytes with `ERROR_BAD_REQUEST`.
- Creates an `RPC::CommunicatorClient` for the configured `endpoint`, opens `IPrivateComRPC` for the configured callsign (2 s timeout), calls `ProcessLargeData`, releases the interface and closes the connection.
- The result defaults to `ERROR_UNAVAILABLE`. There is no fallback to the normal plugin lookup.

## Files

```text
tests/PrivateComRPC/
├── CMakeLists.txt                 (shared endpoint option; adds both plugins)
├── README.md                      (this file)
├── PrivateComRPCTestPlugin/
│   ├── CMakeLists.txt
│   ├── Module.cpp / Module.h
│   ├── PrivateComRPCTest.cpp / .h             (shell)
│   ├── PrivateComRPCTestImplementation.cpp    (out-of-process implementation)
│   ├── PrivateComRPCTest.conf.in
│   └── tests/                                 (GTests, optional)
└── PrivateComRPCClient/
    ├── CMakeLists.txt
    ├── Module.cpp / Module.h
    ├── PrivateComRPCClient.cpp / .h
    └── PrivateComRPCClient.conf.in
```

Both plugins use the standard Thunder module declaration (`MODULE_NAME_DECLARATION(BUILD_REFERENCE)`); module names are `Plugin_PrivateComRPCTest` and `Plugin_PrivateComRPCClient`.

## Notes

- Payloads can be up to 65535 bytes (16-bit text length of COM-RPC).
- The client opens one connection per request.
- The GTests cover the server through the private endpoint. The client plugin and JSON-RPC are covered by the curl cases above.
