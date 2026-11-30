#include "protocol.h"
#include <cassert>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <vector>

bool rejects(const std::function<void()>& fn) {
    try { fn(); } catch (const std::exception&) { return true; }
    return false;
}

int main() {
    using namespace protocol;
    Frame original;
    original.type = MessageType::Request;
    original.request_id = 0x12345678;
    original.proc_id = 5;
    original.seq_num = 42;
    original.payload = {'H', 'e', 'l', 'l', 'o'};
    auto bytes = encode(original);
    assert(bytes.size() == HEADER_SIZE + 5);
    assert(bytes[0] == 0xC4 && bytes[1] == 0xA7);
    assert(bytes[4] == 0x12 && bytes[5] == 0x34 && bytes[6] == 0x56 && bytes[7] == 0x78);
    auto parsed = decode(bytes);
    assert(parsed.request_id == original.request_id);
    assert(parsed.proc_id == 5 && parsed.seq_num == 42);
    assert(parsed.payload == original.payload);
    std::cout << "PASS: encode/decode + network byte order\n";

    FrameDecoder decoder;
    auto a = decoder.feed(bytes.data(), 3);
    assert(a.empty());
    a = decoder.feed(bytes.data() + 3, bytes.size() - 3);
    assert(a.size() == 1 && a[0].payload == original.payload);
    std::cout << "PASS: fragmented TCP frame\n";

    std::vector<uint8_t> combined = bytes;
    combined.insert(combined.end(), bytes.begin(), bytes.end());
    a = decoder.feed(combined.data(), combined.size());
    assert(a.size() == 2);
    std::cout << "PASS: coalesced TCP frames\n";

    auto corrupted = bytes;
    corrupted[0] = 0;
    assert(rejects([&] { decode(corrupted); }));
    corrupted = bytes;
    corrupted[2] = 99;
    assert(rejects([&] { decode(corrupted); }));
    corrupted = bytes;
    corrupted[16] = 0xff;
    assert(rejects([&] { decode(corrupted); }));
    assert(rejects([&] { decode(std::vector<uint8_t>(bytes.begin(), bytes.end() - 1)); }));
    std::cout << "PASS: invalid magic/version/length/truncated frame\n";

    original.flags = FLAG_HAS_MAC;
    original.mac.assign(MAC_SIZE, 0xAB);
    parsed = decode(encode(original));
    assert(parsed.mac == original.mac);
    std::cout << "PASS: optional MAC field framing (not cryptographic verification)\n";
    std::cout << "All Step 2 protocol tests passed!\n";
}
