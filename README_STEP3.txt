STEP 3 — Binary RPC demo (C++17)

Upload folders include/, src/, tests/ into your repository, and replace root CMakeLists.txt.
Keep all previous Step 0/1/2 files (the zip adds only RPC-related files).

Commands:
  cmake -S . -B build
  cmake --build build
  ctest --test-dir build --output-on-failure

Live demo in terminal 1:
  ./build/rpc_server
In terminal 2:
  ./build/rpc_client
Then enter:
  login alice
  create CS375
  join 1
  send Hello
  groups
  bot hello
  leave
  exit

IMPORTANT LIMITATIONS:
- Runs on a separate local TCP port 9091; existing text chat runs on 9090.
- Demo login accepts usernames, NOT secure authentication (Step 4).
- Mock bot, NOT Vertex AI (later step).
- At-most-once deduplication is limited to 1024 recent request IDs per live session;
  it does not persist across disconnects/restarts. Retries reuse request IDs.
- This is a separate RPC proof-of-concept; live group push/broadcast and merging
  the binary transport with the existing text-chat server are still outstanding.
- Uses detached threads in the demo server; hardening/shutdown are still required.
