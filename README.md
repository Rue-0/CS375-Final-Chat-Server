
# CS375 Final Project
## Secure Multi-Group Chat Server with RPC, Scheduling, and an AI Assistant

### Project Overview
This project develops a concurrent chat server using C++17,
POSIX sockets, multithreading, and synchronization.

The final system will support multiple chat groups, a custom
binary RPC protocol, security controls, priority scheduling,
message caching, logging, and an AI assistant.

### Development Environment
- Language: C++17
- Operating System: Linux
- Version Control: GitHub
- Build System: CMake
- Networking: POSIX TCP sockets
- Concurrency: std::thread, std::mutex, condition variables
- Security Libraries: OpenSSL and libsodium
- AI Integration: Google Vertex AI (planned)

### Current Implementation — Step 0
- Private GitHub repository
- CMake build configuration
- Basic TCP echo server
- Worker thread pool
- TCP client
- Automated echo smoke tests

### Building the Project
From the repository root, run:

```bash
cmake -S . -B build
cmake --build build
```

### Running the Server
Open Terminal 1:

```bash
./build/server
```

The echo server listens on TCP port 8080.

### Running a Client
Open Terminal 2:

```bash
./build/client
```

Type a message and press Enter.
The server echoes the message back.

Type `exit` to disconnect.

### Running Automated Tests
Stop any existing server on port 8080.

Run:

```bash
./tests/smoke_test.sh
```

Expected result:

```text
PASS: Client 1 echo
PASS: Client 2 echo
All echo smoke tests passed!
```

### Project Roadmap
- Step 0: Environment and repository setup
- Step 1: Concurrent multi-group chat server
- Step 2: Binary Protocol v2 with framing
- Step 3: Custom RPC framework
- Step 4: Security layer
- Step 5: Caching, logging, and file I/O
- Step 6: Priority scheduling
- Step 7: Vertex AI assistant
- Step 8: Testing and fault injection
- Step 9: Performance benchmarking
- Step 10: Final demonstration

### Security Notes
Credentials, private keys, certificates, and build artifacts
must not be committed to GitHub.

### AI Assistance Disclosure
Generative AI was used to assist with initial code examples,
development instructions, and documentation. All generated
code must be reviewed, compiled, and tested by the team.
```
