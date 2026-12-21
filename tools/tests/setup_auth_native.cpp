#include <atomic>
#include <cassert>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include "WebSetupSession.h"
#define F(s) s
#define WEB_AUTH_ENABLE 1
#define MASTER_DEFAULT_PASSWORD "extractor123"
enum {HTTP_GET, HTTP_POST, BASIC_AUTH};
class String : public std::string {
public:
  using std::string::string;
  String(const std::string& value):std::string(value) {}
  bool startsWith(const char* prefix) const {return rfind(prefix,0)==0;}
  void toCharArray(char* out,size_t size) const {assert(length()<size);memcpy(out,c_str(),length()+1);}
};
static uint32_t clock_ms=1000, random_counter=1;
static uint32_t millis() {return clock_ms;}
static uint32_t esp_random() {return random_counter++;}
static bool captive_active=true,web_password_change_required=true,busy=false,german=true;
static char web_auth_user[33]="admin",web_auth_password[65]=MASTER_DEFAULT_PASSWORD;
struct Client {uint32_t remote=0x0104A8C0;uint32_t remoteIP() const {return remote;}};
struct Web {
  String path,body,type;
  int verb=HTTP_GET,status=0,challenges=0;
  bool authenticated=false;
  std::map<std::string,String> headers,args,response;
  Client peer;
  int method() const {return verb;}
  String uri() const {return path;}
  String header(const char* name) {return headers[name];}
  String arg(const char* name) {return args[name];}
  Client client() const {return peer;}
  bool authenticate(const char*,const char*) const {return authenticated;}
  void sendHeader(const char* name,const String& value,bool=false) {response[name]=value;}
  void send(int code,const char* content_type,const String& content) {status=code;type=content_type;body=content;}
  void requestAuthentication(int,const char*) {++challenges;status=401;response["WWW-Authenticate"]="Basic";}
} web;
static bool hosted_c6_busy() {return busy;}
static bool hosted_c6_radio_owned() {return false;}
static void web_redirect_config() {web.sendHeader("Location","/config");web.send(302,"text/plain","");}
static void web_handle_setup_login_page(bool invalid);
#include "WebSecurity.inc.h"
static const char* web_text(const char* de,const char* en) {return german?de:en;}
static void web_shell_begin(String& html,const char*,const char*,const char*) {
  html="<!doctype html><meta name='viewport' content='width=device-width,initial-scale=1'><style>body{font-family:Arial;background:#202428;color:#eee;margin:24px}section{max-width:640px}label,input{display:block;margin-top:12px}input{box-sizing:border-box;width:100%;height:40px}button{padding:10px 24px}.msg{color:#ffb677}</style>";
}
static void web_shell_end(String& html) {html+="<footer>OFE fixture</footer>";}
struct MasterSettingsStore {static constexpr const char* NS_NET="net",*KEY_WEB_USER="user",*KEY_WEB_PASS="pass";};
static bool fail_open=false,fail_write=false;
struct Preferences {
  bool begin(const char*,bool) {return !fail_open;}
  size_t putString(const char*,const String& value) {return fail_write?0:value.length();}
  void end() {}
};
#include "setup_config.inc.h"
static void request(const char* path,int verb=HTTP_GET,const std::string& cookie="") {
  web=Web{};web.path=path;web.verb=verb;web.headers["Host"]="192.168.4.1";
  web.headers["Cookie"]=cookie;web.args["csrf"]=web_csrf_token;
}
static std::string cookie_value() {auto value=web.response["Set-Cookie"];return value.substr(0,value.find(';'));}
static void write(const std::string& directory,const char* name,const std::string& value) {
  std::ofstream out(directory+"/"+name,std::ios::binary);out<<value;assert(out.good());
}
int main(int argc,char** argv) {
  assert(argc==2);const std::string output=argv[1];web_csrf_init();
  for(bool de:{true,false}) {
    german=de;request("/config");web_handle_setup_login_page(false);
    write(output,de?"login-de.html":"login-en.html",web.body);
    web_handle_setup_login_page(true);
    write(output,de?"invalid-de.html":"invalid-en.html",web.body);
  }
  write(output,"csrf.txt",web_csrf_token);
  request("/config/password",HTTP_POST);web.args["web_pass"]="Fixture-Password-42";web.args["web_pass_confirm"]="Fixture-Password-42";
  assert(web_require_config_auth());fail_open=true;web_handle_config_password();
  assert(web.status==303&&web.response["Location"]=="/config?password_error=storage"&&!web.response.count("Set-Cookie"));
  fail_open=false;web_handle_config_password();
  assert(web.status==303&&web.response["Location"]=="/config"&&!web_password_change_required);
  assert(std::string(web_auth_password)=="Fixture-Password-42");
  assert(web.response["Set-Cookie"].find("HttpOnly; SameSite=Strict")!=std::string::npos);
  assert(web.response["Set-Cookie"].find("Path=/config; Max-Age=600")!=std::string::npos);
#if OFE_WEB_HTTPS_ENABLE
  assert(web.response["Set-Cookie"].find("; Secure")!=std::string::npos);
#else
  assert(web.response["Set-Cookie"].find("; Secure")==std::string::npos);
  write(output,"cookie.txt",web.response["Set-Cookie"]);
#endif
  const std::string cookie=cookie_value();
  assert(cookie.find(web_auth_password)==std::string::npos);
  request("/config",HTTP_GET,cookie);assert(web_require_config_auth()&&web.challenges==0);
  request("/config/save",HTTP_POST,cookie);assert(web_require_config_auth());
  web.headers["Origin"]="http://other.test";assert(!web_require_config_auth()&&web.status==403);
  web.headers.erase("Origin");web.args["csrf"]="bad";assert(!web_require_config_auth()&&web.status==403);
  request("/config",HTTP_GET,cookie);++web.peer.remote;assert(!web_require_config_auth()&&web.status==200&&web.challenges==0);
  request("/config",HTTP_GET,cookie);clock_ms+=ofe_web_security::SETUP_SESSION_MS;
  assert(!web_require_config_auth()&&web.status==200&&web.challenges==0);
  request("/config/setup-login",HTTP_POST);web.args["web_user"]="admin";web.args["web_pass"]="wrong";
  web_handle_setup_login();assert(web.status==200&&!web.response.count("Set-Cookie"));
  web.args["web_pass"]="Fixture-Password-42";web.args["csrf"]="bad";
  web_handle_setup_login();assert(web.status==403&&!web.response.count("Set-Cookie"));
  web.args["csrf"]=web_csrf_token;web_handle_setup_login();assert(web.status==303&&web.response.count("Set-Cookie"));
  const std::string renewed=cookie_value();assert(renewed!=cookie);
  request("/config",HTTP_GET,renewed);assert(web_require_config_auth());
  web_setup_session_invalidate();assert(!web_require_config_auth());
  web.authenticated=true;assert(web_require_config_auth());
  web.authenticated=false;captive_active=false;assert(!web_require_config_auth()&&web.status==401&&web.challenges==1);
  request("/config/setup-login",HTTP_POST);web_handle_setup_login();assert(web.status==303&&!web.response.count("Set-Cookie"));
  request("/state",HTTP_GET,renewed);assert(!web_require_auth(false)&&web.status==401);
  captive_active=true;request("/state",HTTP_GET,renewed);assert(!web_require_auth(false)&&web.status==302);

  ofe_web_security::SetupSession session;
  const char* token="0123456789abcdef0123456789abcdef";
  session.begin(token,42,UINT32_MAX-100);
  const std::string value=std::string("ofe_setup=")+token;
  assert(session.accepts(value.data(),value.size(),42,99));
  assert(!session.accepts(value.data(),value.size(),43,99));
  const std::string duplicate=value+"; "+value;
  assert(!session.accepts(duplicate.data(),duplicate.size(),42,99));
  const std::string prefixed="not_"+value;
  assert(!session.accepts(prefixed.data(),prefixed.size(),42,99));
  const std::string long_value=value+"0";
  assert(!session.accepts(long_value.data(),long_value.size(),42,99));
  assert(!session.accepts(value.data(),value.size(),42,uint32_t(UINT32_MAX-100+ofe_web_security::SETUP_SESSION_MS)));
  session.clear();assert(!session.accepts(value.data(),value.size(),42,99));
  std::puts("PASS: production setup auth, password persistence failure, cookie/CSRF/origin/peer/expiry/credential invalidation, Basic LAN/API separation and wrap");
}
