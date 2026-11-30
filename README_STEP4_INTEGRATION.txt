CS375 Step 4 — Secure RPC Integration (local demonstration)

Copy these files into the EXISTING GitHub Codespaces project, preserving paths:
  src/secure_rpc_server.cpp
  src/secure_rpc_client.cpp
  scripts/generate_demo_cert.sh
  scripts/test_secure_integration.sh
  CMakeLists.txt  (replace the existing root CMakeLists.txt)

KEEP your existing Step 0-4 files, including src/rpc.cpp, src/protocol.cpp,
include/security.h, src/security.cpp, tests/attacker.cpp, and the original echo/chat servers.

Build/test once:
  cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure

The suite should include 4 tests (protocol, rpc, attack_lab, secure_rpc_integration).

Optional live TLS demo:
  ./scripts/generate_demo_cert.sh
  export CS375_TLS_CERT="$PWD/certs/server.crt"
  export CS375_TLS_KEY="$PWD/certs/server.key"
  export CS375_DEMO_PASSWORD='choose-a-local-test-password'
  ./build/secure_rpc_server

In a second terminal, export CS375_TLS_CERT and CS375_DEMO_PASSWORD as above,
then run ./build/secure_rpc_client and enter:
  login alice choose-a-local-test-password
  create CS375
  join 1
  send hello
  leave
  send should-be-denied
  exit

FEATURE SCOPE AND LIMITATIONS:
- Runs a LOCAL TLS-enabled binary RPC demo server on 127.0.0.1:9443.
- Uses a local self-signed cert for development, verified by the client.
- Uses TLS exporter to derive a per-connection HMAC key (no hardcoded MAC key).
- Verifies an application MAC and increasing sequence number on incoming frames.
- Requires password-based login and a valid, unexpired session token for RPC operations.
- Grants public-group read/write permissions on successful join, and checks write
  permission before sending messages; the RPC dispatcher enforces actual membership.
- Security rate-limiting and malformed/replay tests still exist in tests/attacker.cpp.
- This is a DEVELOPMENT PROTOTYPE, not a fully production-hardened server.
- Original plaintext servers on ports 9090 and 9091 remain separate and UNSECURED;
  do not expose them to the internet or claim they use TLS.
- Does not yet meet the complete checkpoint: isolated logging, LRU+TTL cache,
  priority scheduler, mock mode integration, and full live-server attack testing
  remain to be verified together with teammate 2.
- In-memory users/session tokens disappear when the server restarts. No key files
  are included. Make sure certs/ and *.key are covered by .gitignore.
- Never use real credentials for this example and do not include passwords in screenshots.
