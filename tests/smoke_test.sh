
#!/usr/bin/env bash
set -euo pipefail

# Move to project root
cd "$(dirname "$0")/.."

# Make sure programs exist
if [[ ! -x build/server || ! -x build/client ]]; then
    echo "ERROR: Build the project first."
    exit 1
fi

# Start the echo server
./build/server > /tmp/cs375_echo_server.log 2>&1 &
SERVER_PID=$!

# Stop the server when testing finishes
cleanup() {
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
}
trap cleanup EXIT

# Give the server time to start
sleep 1

# Test client 1
OUTPUT1=$(printf "Hello from test client 1\nexit\n" | ./build/client)

if [[ "$OUTPUT1" != *"Server echoed: Hello from test client 1"* ]]; then
    echo "FAIL: Client 1"
    exit 1
fi

echo "PASS: Client 1 echo"

# Test client 2
OUTPUT2=$(printf "Hello from test client 2\nexit\n" | ./build/client)

if [[ "$OUTPUT2" != *"Server echoed: Hello from test client 2"* ]]; then
    echo "FAIL: Client 2"
    exit 1
fi

echo "PASS: Client 2 echo"

echo "All echo smoke tests passed!"
