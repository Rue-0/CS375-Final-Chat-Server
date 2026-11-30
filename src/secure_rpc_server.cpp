#include "rpc.h"
#include <algorithm>
#include "security.h"
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <arpa/inet.h>
#include <atomic>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace {
using namespace protocol;
using namespace security;
using namespace rpc;
std::vector<uint8_t> payload_bytes(const std::string& s){return {s.begin(),s.end()};}
std::string str(const std::vector<uint8_t>& p){return {p.begin(),p.end()};}
std::vector<uint8_t> signed_bytes(Frame f){ f.flags=0; f.mac.clear(); return encode(f); }
void attach_mac(Frame& f,const Key& key){auto bytes=signed_bytes(f);auto tag=sign(key,bytes,f.seq_num);f.flags=FLAG_HAS_MAC;f.mac.assign(tag.begin(),tag.end());}
bool valid_mac(const Frame& f,const Key& key){if(!(f.flags&FLAG_HAS_MAC)||f.mac.size()!=32)return false;std::array<unsigned char,32> tag{};std::copy(f.mac.begin(),f.mac.end(),tag.begin());return verify_mac(key,signed_bytes(f),f.seq_num,tag);}
bool ssl_write_all(SSL* ssl,const std::vector<uint8_t>& b){size_t n=0;while(n<b.size()){int k=SSL_write(ssl,b.data()+n,static_cast<int>(b.size()-n));if(k<=0)return false;n+=k;}return true;}
Frame error_for(const Frame& f,const std::string& s){Frame r;r.type=MessageType::Error;r.request_id=f.request_id;r.proc_id=f.proc_id;r.seq_num=f.seq_num;r.payload=payload_bytes(s);return r;}
struct Shared { Dispatcher rpc; AuthStore auth; std::atomic<uint64_t> next{1}; };
void connection(int fd,SSL_CTX* ctx,Shared& shared){
    timeval tv{8,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
    SSL* ssl=SSL_new(ctx);if(!ssl){close(fd);return;}SSL_set_fd(ssl,fd);
    if(SSL_accept(ssl)!=1){SSL_free(ssl);close(fd);return;}
    Key key{};
    if(SSL_export_keying_material(ssl,key.data(),key.size(),"CS375-RPC-MAC-v1",16,nullptr,0,0)!=1){SSL_shutdown(ssl);SSL_free(ssl);close(fd);return;}
    uint64_t session=shared.next++;
    ReplayGuard replay;FrameDecoder decoder;std::string token, username; int joined_group=0;
    unsigned char buf[4096];bool active=true;
    while(active){
        int n=SSL_read(ssl,buf,sizeof(buf));if(n<=0)break;
        try{
            for(const auto& req:decoder.feed(buf,static_cast<size_t>(n))){
                Frame response;
                if(!valid_mac(req,key) || !replay.accept(req.seq_num))response=error_for(req,"MAC or sequence rejected");
                else if(req.type!=MessageType::Request)response=error_for(req,"Not an RPC request");
                else if(req.proc_id==Login){
                    auto credentials=str(req.payload);auto p=credentials.find('\n');
                    if(p==std::string::npos)response=error_for(req,"Expected username and password");
                    else {
                        auto name=credentials.substr(0,p);auto pass=credentials.substr(p+1);
                        token=shared.auth.login(name,pass);
                        if(token.empty()) response=error_for(req,"Authentication failed");
                        else { username=name; Frame internal=req;internal.payload=payload_bytes(name);shared.rpc.handle(session,internal);
                            response=req;response.type=MessageType::Response;response.payload=payload_bytes(token); }
                    }
                } else {
                    std::string payload=str(req.payload);auto sep=payload.find('\n');
                    auto supplied=sep==std::string::npos?"":payload.substr(0,sep);
                    auto arg=sep==std::string::npos?"":payload.substr(sep+1);
                    if(token.empty() || supplied!=token || !shared.auth.valid(supplied))response=error_for(req,"Invalid session token");
                    else {
                        Frame internal=req;internal.payload=payload_bytes(arg);
                        if(req.proc_id==SendMessage && !shared.auth.authorize(token,joined_group,WRITE)) {
                            // Dispatcher validates membership for the actual group as well.
                            // The joined group is tracked below via the request-specific state.
                            response=error_for(req,"Write permission denied");
                        } else {
                            response=shared.rpc.handle(session,internal);
                            if(response.type==MessageType::Response && req.proc_id==LeaveGroup) joined_group=0;
                            if(response.type==MessageType::Response && req.proc_id==JoinGroup){
                                try{int group=std::stoi(arg);shared.auth.grant(username,group,READ|WRITE); joined_group=group;}catch(...){}
                            }
                        }
                    }
                }
                attach_mac(response,key);
                if(!ssl_write_all(ssl,encode(response))){active=false;break;}
            }
        }catch(const std::exception&){break;}
    }
    SSL_shutdown(ssl);SSL_free(ssl);close(fd);
}
}
int main(){
    if(!security::initialize())return 1;
    const char* cert=std::getenv("CS375_TLS_CERT");const char* key=std::getenv("CS375_TLS_KEY");const char* pass=std::getenv("CS375_DEMO_PASSWORD");
    if(!cert||!key||!pass){std::cerr<<"Set CS375_TLS_CERT, CS375_TLS_KEY, CS375_DEMO_PASSWORD\n";return 1;}
    SSL_CTX* ctx=SSL_CTX_new(TLS_server_method());if(!ctx)return 1;
    SSL_CTX_set_min_proto_version(ctx,TLS1_2_VERSION);
    if(SSL_CTX_use_certificate_file(ctx,cert,SSL_FILETYPE_PEM)!=1||SSL_CTX_use_PrivateKey_file(ctx,key,SSL_FILETYPE_PEM)!=1){ERR_print_errors_fp(stderr);SSL_CTX_free(ctx);return 1;}
    Shared shared;if(!shared.auth.register_user("alice",pass)){SSL_CTX_free(ctx);return 1;}
    std::signal(SIGPIPE,SIG_IGN);
    int listener=socket(AF_INET,SOCK_STREAM,0);if(listener<0)return 1;
    int opt=1;setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&opt,sizeof(opt));
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=htons(9443);
    if(bind(listener,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0||listen(listener,16)<0){perror("listen");return 1;}
    std::cout<<"Secure RPC demo on 127.0.0.1:9443\n"<<std::flush;
    while(true){int fd=accept(listener,nullptr,nullptr);if(fd<0)continue;
        std::thread([fd,ctx,&shared]{connection(fd,ctx,shared);}).detach();}
}
