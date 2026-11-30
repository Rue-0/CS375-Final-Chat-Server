#include "security.h"
#include "protocol.h"
#include <cassert>
#include <iostream>

int main(){
    assert(security::initialize());
    security::AuthStore auth;
    assert(auth.register_user("alice","strong_password_123"));
    assert(auth.login("alice","wrong_password").empty());
    auto token=auth.login("alice","strong_password_123");
    assert(!token.empty() && auth.valid(token));
    assert(!auth.valid("forged-token"));
    auth.grant("alice",1,security::READ|security::WRITE);
    assert(auth.authorize(token,1,security::READ));
    assert(!auth.authorize(token,1,security::ADMIN));
    assert(!auth.authorize("invalid",1,security::READ));
    std::cout<<"PASS: authentication, forged tokens, ACLs\n";

    auto key=security::random_key();
    std::vector<uint8_t> payload={'m','e','s','s','a','g','e'};
    auto tag=security::sign(key,payload,1);
    assert(security::verify_mac(key,payload,1,tag));
    payload[0]='X';
    assert(!security::verify_mac(key,payload,1,tag));
    payload[0]='m';
    assert(!security::verify_mac(key,payload,2,tag));
    security::ReplayGuard guard;
    assert(guard.accept(1));
    assert(!guard.accept(1));
    assert(!guard.accept(0));
    assert(guard.accept(2));
    std::cout<<"PASS: HMAC tamper rejection and replay protection\n";

    security::RateLimiter limiter;
    for(int i=0;i<5;i++) assert(limiter.allow("attacker",0.01,5));
    assert(!limiter.allow("attacker",0.01,5));
    std::cout<<"PASS: brute-force rate limiting\n";

    protocol::Frame frame;
    frame.request_id=1;frame.proc_id=5;frame.payload={'o','k'};
    auto bytes=protocol::encode(frame);
    bytes[0]=0; // break magic
    bool rejected=false;
    try { protocol::decode(bytes); }
    catch(const std::exception&) { rejected=true; }
    assert(rejected);
    std::cout<<"PASS: malformed packet rejection\n";
}
