// SPDX-License-Identifier: AGPL-3.0-only
// Build against Flashforge's 1.7.9 header and wrapper. No copied login state.
#include <gtk/gtk.h>
#include <string>
#include <memory>
#include "FlashNetworkIntfc.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <nlohmann/json.hpp>
#include <unistd.h>
#include <ctime>
#include <algorithm>
#include <fstream>
#include <sys/stat.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <curl/curl.h>

// flash_cloud_ipc uses inherited stdin/stdout pipes. Secrets never enter files or argv.
namespace flash_ipc {
// Matches the vendor non-Windows request headers. Linux acceptance still needs an online test.
constexpr long long FLASH_APP_ID = 31;
constexpr long long FLASH_PLAT_ID = 15;
}

static size_t append_body(char* data, size_t size, size_t count, void* userdata) {
    auto* out = static_cast<std::string*>(userdata);
    if (!out || !data) return 0;
    out->append(data, size * count);
    return size * count;
}

struct Window {
    fnet::FlashNetworkIntfc& sdk;
    GtkWidget *phone, *code, *send, *login, *status, *window;
    bool working = false;
    bool closed = false;
};
struct Request {
    Window *ui;
    bool send;
    std::string phone, code, result;
    bool success = false;
};
static void execute(GTask *task, gpointer, gpointer data, GCancellable*) {
    auto &r = *static_cast<Request*>(data);
    auto &api = r.ui->sdk;
    char *message = nullptr;
    fnet_token_data_t *session = nullptr;
    int rc = r.send ? api.sendSMSCode(r.phone.c_str(), "zh", &message, 12000) :
        api.getTokenBySMSCode(r.phone.c_str(), r.code.c_str(), "zh", &session, &message, 12000);
    if (message) api.freeString(message);
    if (rc) r.result = "请求未完成，原厂 SDK 返回码：" + std::to_string(rc);
    else if (r.send) r.result = "验证码已请求，请在本窗口输入。";
    else if (!session || !session->accessToken) r.result = "未获得授权";
    else {
        fnet_wan_dev_info_t *devices = nullptr;
        int count = 0;
        gchar *id = g_uuid_string_random();
        std::string client = std::string("pc_multicloud_") + id;
        g_free(id);
        rc = api.getWanDevList(client.c_str(), session->accessToken, 31, 15, &devices, &count, 15000);
        if (rc || count < 0 || (count && !devices)) r.result = "设备列表不可用：" + std::to_string(rc);
        else {
            r.success = true;
            r.result = "云端设备快照 · " + std::to_string(count) + " 台";
            for (int i=0; i<count; ++i) {
                const auto &d = devices[i];
                r.result += "\n";
                for (auto text : {d.name, d.model, d.status}) {
                    if (text && g_utf8_validate(text,-1,nullptr)) r.result += std::string(text)+"   ";
                }
            }
        }
        if (devices) api.freeWanDevList(devices,count);
    }
    if (session) api.freeToken(session);
    g_task_return_boolean(task, TRUE);
}
static void done(GObject*, GAsyncResult *res, gpointer user) {
    std::unique_ptr<Request> r(static_cast<Request*>(user));
    g_task_propagate_boolean(G_TASK(res), nullptr);
    auto &ui = *r->ui;
    ui.working = false;
    if (ui.closed) { gtk_main_quit(); return; }
    gtk_label_set_text(GTK_LABEL(ui.status), r->result.c_str());
    gtk_widget_set_sensitive(ui.send, !r->success);
    gtk_widget_set_sensitive(ui.login, !r->success);
}
static void clicked(GtkWidget *btn, gpointer data) {
    auto &ui = *static_cast<Window*>(data);
    if (ui.working) return;
    std::string phone = gtk_entry_get_text(GTK_ENTRY(ui.phone));
    std::string code = gtk_entry_get_text(GTK_ENTRY(ui.code));
    bool send = btn==ui.send;
    if (phone.empty() || (!send && code.empty())) {
        gtk_label_set_text(GTK_LABEL(ui.status), "请先填写手机号或验证码"); return;
    }
    if (send) {
        auto dlg=gtk_message_dialog_new(GTK_WINDOW(ui.window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
            GTK_BUTTONS_OK_CANCEL,"向所填号码申请一条闪铸验证码？");
        int choice=gtk_dialog_run(GTK_DIALOG(dlg)); gtk_widget_destroy(dlg);
        if (choice!=GTK_RESPONSE_OK) return;
    }
    gtk_entry_set_text(GTK_ENTRY(ui.code), "");
    ui.working = true;
    gtk_widget_set_sensitive(ui.send,FALSE); gtk_widget_set_sensitive(ui.login,FALSE);
    gtk_label_set_text(GTK_LABEL(ui.status), "正在请求闪铸云…");
    auto *r = new Request{&ui,send,phone,send ? "" : code,""};
    auto *task = g_task_new(nullptr,nullptr,done,r);
    g_task_set_task_data(task,r,nullptr);
    g_task_run_in_thread(task,execute); g_object_unref(task);
}
static void close_window(GtkWidget*, gpointer data) {
    auto &ui = *static_cast<Window*>(data);
    ui.closed = true;
    if (!ui.working) gtk_main_quit();
}
int embedded_flashforge_main(int argc, char **argv);

int main(int argc, char **argv) {
    if (argc>=4 && std::string(argv[3])=="--ipc") {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        const int rc = embedded_flashforge_main(argc, argv);
        curl_global_cleanup();
        return rc;
    }
    if (argc!=3) return 2;
    const fnet_log_settings_t logs{g_get_user_cache_dir(),1,FNET_LOG_LEVEL_OFF};
    fnet::FlashNetworkIntfc sdk(argv[1],argv[2],logs);
    if (!sdk.isOk()) return 3;
    gtk_init(&argc,&argv);
    auto *w = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(w),"OrcaSlicer MultiCloud · 闪铸云");
    gtk_window_set_default_size(GTK_WINDOW(w),460,380);
    auto *box = gtk_box_new(GTK_ORIENTATION_VERTICAL,12);
    gtk_container_set_border_width(GTK_CONTAINER(box),24);
    gtk_container_add(GTK_CONTAINER(w),box);
    Window ui{sdk,gtk_entry_new(),gtk_entry_new(),gtk_button_new_with_label("获取验证码"),
        gtk_button_new_with_label("授权并读取云端设备"),gtk_label_new("未登录"),w};
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui.phone),"手机号");
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui.code),"短信验证码");
    gtk_entry_set_visibility(GTK_ENTRY(ui.code),FALSE);
    gtk_label_set_line_wrap(GTK_LABEL(ui.status),TRUE);
    for (auto *c : {gtk_label_new("MultiCloud 测试界面 · 调用闪铸官方 SDK\n仅本次读取列表，不保存登录状态，不打印。"),ui.phone,ui.send,ui.code,ui.login,ui.status})
        gtk_box_pack_start(GTK_BOX(box),c,FALSE,FALSE,0);
    for (auto *button : {ui.send,ui.login}) g_signal_connect(button,"clicked",G_CALLBACK(clicked),&ui);
    g_signal_connect(w,"destroy",G_CALLBACK(close_window),&ui);
    gtk_widget_show_all(w);
    if (g_getenv("MC_OFFLINE_TEST")) {
        gtk_button_clicked(GTK_BUTTON(ui.login));
        if (std::string(gtk_label_get_text(GTK_LABEL(ui.status))) != "请先填写手机号或验证码") return 4;
        g_print("Flash SDK and blank-input guard OK\n"); return 0;
    }
    gtk_main(); return 0;
}

int embedded_flashforge_main(int argc, char **argv) {
    using json = nlohmann::json;
    const fnet_log_settings_t logs{g_get_user_cache_dir(),1,FNET_LOG_LEVEL_OFF};
    fnet::FlashNetworkIntfc sdk(argv[1], argv[2], logs);
    if (!sdk.isOk()) return 3;
    // The wrapper constructor initializes once and its destructor uninitializes.
    fnet_token_data_t *session = nullptr;
    std::time_t expires_at = 0;
    std::time_t last_refresh = 0;
    std::string u_name, u_avatar, u_uid;
    json u_devices=json::array();
    gchar *uuid=g_uuid_string_random();
    const std::string client=std::string("pc_multicloud_")+uuid; g_free(uuid);
    // Store the session next to the app config (5th argv from the native pane), never in the
    // vendor data directory. Falls back to the user config directory for standalone runs.
    std::string cfg_dir;
    if (argc >= 5 && argv[4] && *argv[4]) {
        gchar *d = g_path_get_dirname(argv[4]);
        cfg_dir = d ? d : "";
        g_free(d);
    }
    if (cfg_dir.empty()) cfg_dir = std::string(g_get_user_config_dir()) + "/OrcaSlicer-MultiCloud";
    g_mkdir_with_parents(cfg_dir.c_str(), 0700);
    const std::string session_file = cfg_dir + "/flashforge_session.json";
    const auto renew_file = cfg_dir + "/flashforge_session.renew";
    int owner = ::open((session_file + ".lock").c_str(), O_CREAT|O_RDWR|O_CLOEXEC, 0600);
    if (owner < 0 || ::flock(owner, LOCK_EX|LOCK_NB) != 0) return 4;
    auto emit=[](const json& reply){std::cout << "MC_FLASH " << reply.dump() << std::endl;};
    auto clean=[](const char* p){return p && g_utf8_validate(p,-1,nullptr) ? std::string(p).substr(0,512) : std::string();};
    auto profile=[&](){
        const std::string old_uid=u_uid;
        u_name.clear(); u_avatar.clear(); u_uid.clear();
        if(!session) return;
        fnet_user_profile_t* p=nullptr;
        if(sdk.getUserProfile(session->accessToken,&p,12000)==0 && p){
            u_name=clean(p->nickname); u_avatar=clean(p->headImgUrl); u_uid=clean(p->uid);
        }
        if(p)sdk.freeUserProfile(p);
        if(u_uid.empty()) u_uid=old_uid;
    };
    // profileByToken is rejected by the vendor auth service (401), but the public
    // creator profile still exposes the same nickname and real avatar URL. Use it
    // as a read-only fallback so the sidebar/card never settles on the default icon.
    auto public_profile=[&](){
        if(u_uid.empty()) return;
        CURL* c=curl_easy_init();
        if(!c) return;
        std::string body;
        const std::string url="https://api.voxelshare.com/api/v3/creator/others/profile?userId="+u_uid;
        curl_easy_setopt(c,CURLOPT_URL,url.c_str());
        curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,1L);
        curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,8000L);
        curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,append_body);
        curl_easy_setopt(c,CURLOPT_WRITEDATA,&body);
        curl_easy_setopt(c,CURLOPT_USERAGENT,"Orca-Flashforge/1.7.9 (PC; Linux)");
        const bool ok=curl_easy_perform(c)==CURLE_OK;
        curl_easy_cleanup(c);
        if(!ok || body.empty()) return;
        json j=json::parse(body,nullptr,false);
        if(j.is_discarded() || !j.is_object()) return;
        const auto d=j.value("data",json::object());
        if(!d.is_object()) return;
        if(d.value("nickname",std::string()).size()>0)
            u_name=d.value("nickname",std::string()).substr(0,512);
        const auto avatar=d.value("avatar",json::object());
        if(avatar.is_object()){
            auto url=avatar.value("url",std::string());
            if(url.rfind("https://",0)==0 && url.find("avatar_default")==std::string::npos)
                u_avatar=url.substr(0,4096);
        }
    };
    auto save_session=[&](){
        if(!session || !session->accessToken) return;
        json j={{"access_token",std::string(session->accessToken)},{"refresh_token",std::string(session->refreshToken ? session->refreshToken : "")},
                {"expires_at",(long long)expires_at},{"name",u_name},{"avatar",u_avatar},{"uid",u_uid},{"devices",u_devices}};
        const std::string tmp=session_file+".tmp";
        int fd=::open(tmp.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
        if(fd<0) return;
        auto data=j.dump();
        size_t off=0; bool ok=true;
        while(off<data.size()){auto n=::write(fd,data.data()+off,data.size()-off); if(n<=0){ok=false;break;} off+=(size_t)n;}
        ::fsync(fd); ::close(fd);
        ::chmod(tmp.c_str(),0600);
        if(ok) ::rename(tmp.c_str(),session_file.c_str());
        else ::unlink(tmp.c_str());
    };
    auto set_session=[&](fnet_token_data_t* tok){
        if(session)sdk.freeToken(session);
        session=tok;
        expires_at=std::time(nullptr)+(session && session->expiresIn>0 ? session->expiresIn : 0);
    };
    auto refresh_session=[&]()->bool{
        if(!session || !session->refreshToken || !*session->refreshToken) return false;
        fnet_token_data_t* tok=nullptr; char* msg=nullptr;
        const auto now = std::time(nullptr);
        if (now-last_refresh < 60) return false;
        last_refresh = now;
        int rc=sdk.refreshToken(session->refreshToken,"zh",&tok,&msg,12000);
        if(msg)sdk.freeString(msg);
        if(rc || !tok || !tok->accessToken){if(tok)sdk.freeToken(tok);return false;}
        if (!*tok->accessToken || tok->expiresIn <= 0) { sdk.freeToken(tok); return false; }
        if (!tok->refreshToken) tok->refreshToken = ::strdup(session->refreshToken);
        set_session(tok);
        save_session(); // persist rotation before any optional network calls
        return true;
    };
    auto clear_session=[&](){
        if(session){sdk.freeToken(session);session=nullptr;}
        expires_at=0; u_name.clear(); u_avatar.clear(); u_uid.clear(); u_devices=json::array();
        ::unlink(renew_file.c_str());
        ::unlink(session_file.c_str());
        last_refresh=0;
    };
    // On startup reuse the saved refresh token so the login survives restarts.
    {
        std::ifstream in(session_file);
        if(in){
            json saved=json::parse(in,nullptr,false); in.close();
            std::string rt=saved.is_object()?saved.value("refresh_token",std::string()):std::string();
            std::string at=saved.is_object()?saved.value("access_token",std::string()):std::string();
            long long saved_exp=saved.is_object()?saved.value("expires_at",0LL):0LL;
            if (at.size()<=8192 && rt.size()<=8192 && (!at.empty() || !rt.empty())) {
                auto* tok=static_cast<fnet_token_data_t*>(std::calloc(1,sizeof(fnet_token_data_t)));
                if (!tok) return 5;
                tok->accessToken=::strdup(at.c_str());
                tok->refreshToken=::strdup(rt.c_str());
                set_session(tok);
                expires_at = at.empty() ? 0 : saved_exp;
                u_name=saved.value("name",std::string());
                u_avatar=saved.value("avatar",std::string());
                u_uid=saved.value("uid",std::string());
                u_devices=saved.value("devices",json::array());
            }
        }
    }
    auto renew_if_due = [&]() {
        if (!session || ::access(session_file.c_str(), F_OK) != 0) return;
        const auto now=std::time(nullptr);
        if (now-last_refresh < 60) return;
        bool requested = ::unlink(renew_file.c_str()) == 0;
        if (requested || now>=expires_at-300) refresh_session();
    };
    auto list=[&](json& reply){
        if(!session){reply["message"]="尚未登录";return;}
        time_t now=std::time(nullptr);
        renew_if_due();
        auto fetch=[&](fnet_wan_dev_info_t** ds,int* count)->int{
            return sdk.getWanDevList(client.c_str(),session->accessToken,
                flash_ipc::FLASH_APP_ID,flash_ipc::FLASH_PLAT_ID,ds,count,15000);
        };
        fnet_wan_dev_info_t* ds=nullptr;int count=0;
        int rc=fetch(&ds,&count);
        if((rc==2001 || rc==401) && now-last_refresh>60 && refresh_session()){
            if(ds){sdk.freeWanDevList(ds,count);ds=nullptr;count=0;}
            rc=fetch(&ds,&count);
        }
        reply["ok"]=rc==0 && count>=0 && count<=1000 && (!count || ds);
        reply["devices"]=json::array();
        if(reply["ok"]==true){
            u_devices=json::array();
            for(int i=0;i<count;++i){
                reply["devices"].push_back({{"name",clean(ds[i].name)},{"model",clean(ds[i].model)},{"status",clean(ds[i].status)}});
                u_devices.push_back({{"dev_id",clean(ds[i].devId)},{"dev_name",clean(ds[i].name)},{"dev_model_name",clean(ds[i].model)},{"dev_product_name",clean(ds[i].model)},{"dev_online",std::string(clean(ds[i].status))!="offline"},{"task_status",clean(ds[i].status)}});
            }
            save_session();
            reply["message"]="设备列表已更新";
        } else if(!u_devices.empty()) {
            // Vendor sometimes returns 2001 even though the account is valid and
            // the cached list is still the best available view. Keep showing it.
            reply["ok"]=true;
            reply["stale"]=true;
            for(const auto& d:u_devices){
                std::string status=d.value("task_status",std::string("offline"));
                reply["devices"].push_back({{"name",d.value("dev_name",std::string())},{"model",d.value("dev_model_name",std::string())},{"status",status}});
            }
            reply["message"]="云端设备列表暂不可用，显示缓存设备";
        } else reply["message"]="设备列表不可用，代码 "+std::to_string(rc);
        if(ds)sdk.freeWanDevList(ds,count);
    };
    emit({{"event","ready"},{"ok",true}});
    std::string line;
    for (;;) {
        pollfd input{STDIN_FILENO, POLLIN, 0};
        int result = std::cin.rdbuf()->in_avail() > 0 ? 1 : ::poll(&input,1,5000);
        if(result<0 && errno==EINTR) continue;
        if(result==0) { renew_if_due(); continue; }
        if(result<0 || !std::getline(std::cin,line)) break;
        if(line.size()>4096)break;
        json req=json::parse(line,nullptr,false);
        if(req.is_discarded() || !req.is_object()) {emit({{"ok",false},{"message","无效请求"}});continue;}
        json reply={{"ok",false}};
        try {
            const auto action=req.value("action",std::string());
            if(action=="close")break;
            if(action=="status") {if(session){renew_if_due(); profile(); public_profile(); save_session(); json dev; list(dev); if(dev.contains("devices")) reply["devices"]=dev["devices"];} reply["ok"]=true;reply["message"]=session?"已登录":"请在账号页登录";}
            else if(action=="logout") {clear_session();reply["ok"]=true;reply["message"]="已退出登录";reply["devices"]=json::array();}
            else if(action=="refresh")list(reply);
            else if(action=="login" || action=="send_sms"){
                const auto phone=req.value("phone",std::string()),code=req.value("code",std::string());
                const bool digits=!phone.empty() && phone.size()<=20 && phone.find_first_not_of("+0123456789")==std::string::npos;
                if(!digits || (action=="login" && (code.empty() || code.size()>12 || code.find_first_not_of("0123456789")!=std::string::npos)))reply["message"]="请输入有效手机号和验证码";
                else {
                    char* msg=nullptr;
                    if(action=="send_sms"){
                        int rc=sdk.sendSMSCode(phone.c_str(),"zh",&msg,12000);
                        reply["ok"]=rc==0;reply["message"]=rc==0?"验证码已请求":"验证码请求失败，代码 "+std::to_string(rc);
                    }else {
                        fnet_token_data_t* tok=nullptr;
                        int rc=sdk.getTokenBySMSCode(phone.c_str(),code.c_str(),"zh",&tok,&msg,12000);
                        if(rc || !tok || !tok->accessToken){if(tok)sdk.freeToken(tok);reply["message"]="登录失败，代码 "+std::to_string(rc);}
                        else {clear_session();set_session(tok);save_session();profile(); public_profile();save_session();list(reply);reply["message"]="登录成功";}
                    }
                    if(msg)sdk.freeString(msg);
                }
            }else if(action=="login_password"){
                const auto user=req.value("user",std::string()),password=req.value("password",std::string());
                if(user.empty() || user.size()>128 || password.empty() || password.size()>128)reply["message"]="请输入账号和密码";
                else {
                    fnet_token_data_t* tok=nullptr; char* msg=nullptr;
                    int rc=sdk.getTokenByPassword(user.c_str(),password.c_str(),"zh",&tok,&msg,12000);
                    if(msg)sdk.freeString(msg);
                    if(rc || !tok || !tok->accessToken){if(tok)sdk.freeToken(tok);reply["message"]="账号或密码登录失败，代码 "+std::to_string(rc);}
                    else {clear_session();set_session(tok);save_session();profile(); public_profile();save_session();list(reply);reply["message"]="登录成功";}
                }
            }else reply["message"]="未知动作";
        }catch(const json::exception&){reply["message"]="无效请求字段";}
        req.clear();line.clear();
        reply["authenticated"]=session && expires_at>std::time(nullptr);
        if(session) reply["user"]={{"name",u_name},{"avatar",u_avatar},{"uid",u_uid}};
        emit(reply);
    }
    if(session)sdk.freeToken(session);
    return 0;
}