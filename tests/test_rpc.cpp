#include "rpc.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace rpc;
protocol::Frame req(uint32_t id,uint16_t proc,const std::string& s="") {
    protocol::Frame f;
    f.request_id=id;
    f.proc_id=proc;
    f.payload.assign(s.begin(),s.end());
    return f;
}
std::string text(const protocol::Frame& f) {return {f.payload.begin(),f.payload.end()};}
int main() {
    Dispatcher d;
    assert(d.handle(10,req(1,Login,"alice")).type==protocol::MessageType::Response);
    auto first=d.handle(10,req(2,CreateGroup,"class"));
    auto duplicate=d.handle(10,req(2,CreateGroup,"class"));
    assert(text(first)==text(duplicate));
    assert(d.execution_count(10,2)==1);
    assert(text(first)=="Created group 1");
    assert(d.handle(10,req(2,CreateGroup,"other")).type==protocol::MessageType::Error);
    assert(d.handle(10,req(3,JoinGroup,"1")).type==protocol::MessageType::Response);
    assert(d.handle(10,req(4,SendMessage,"hi")).type==protocol::MessageType::Response);
    d.handle(20,req(1,Login,"bob"));
    auto join=d.handle(20,req(2,JoinGroup,"1"));
    assert(text(join).find("alice: hi")!=std::string::npos);
    assert(d.handle(10,req(5,AskBot,"hello")).type==protocol::MessageType::Response);
    assert(d.handle(10,req(6,LeaveGroup)).type==protocol::MessageType::Response);
    assert(d.handle(10,req(7,SendMessage,"no")).type==protocol::MessageType::Error);
    std::cout<<"PASS: 7 RPC dispatch methods, duplicates, ID conflict, groups, mock bot\n";
}
