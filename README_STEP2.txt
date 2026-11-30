CS375 Step 2 — Binary Protocol v2

Copy these complete files into the existing Codespaces repository, preserving folder paths:
  include/protocol.h
  src/protocol.cpp
  tests/test_protocol.cpp
  CMakeLists.txt  (replace root CMakeLists.txt)

Keep your existing Step 0 and Step 1 files unchanged.

Run:
  cmake -S . -B build
  cmake --build build
  ctest --test-dir build --output-on-failure

This is a correctly-framed, bounded, field-serialized binary protocol and test harness.
It is NOT YET connected to the existing plain-text chat transport. Step 3 must integrate RPC requests through these binary frames.
The optional 32-byte MAC field is only framed, not computed or verified cryptographically. Security is Step 4.
