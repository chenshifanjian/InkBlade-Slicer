// SPDX-License-Identifier: AGPL-3.0-only
#include "MultiCloudCloudAgentBase.hpp"

namespace Slic3r {

int MultiCloudCloudAgentBase::init_log() 
{
    return -1;
}

int MultiCloudCloudAgentBase::set_config_dir(std::string config_dir) 
{
    return -1;
}

int MultiCloudCloudAgentBase::set_cert_file(std::string folder, std::string filename) 
{
    return -1;
}

int MultiCloudCloudAgentBase::set_country_code(std::string country_code) 
{
    return -1;
}

std::string MultiCloudCloudAgentBase::get_id() const
{
    return {};
}

int MultiCloudCloudAgentBase::start() 
{
    return -1;
}

int MultiCloudCloudAgentBase::change_user(std::string user_info) 
{
    return -1;
}

bool MultiCloudCloudAgentBase::is_user_login() 
{
    return false;
}

int MultiCloudCloudAgentBase::user_logout(bool request) 
{
    return -1;
}

std::string MultiCloudCloudAgentBase::get_user_id() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::get_user_name() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::get_user_avatar() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::get_user_nickname() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::build_login_cmd() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::build_logout_cmd() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::build_login_info() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::get_access_token() const
{
    return {};
}

std::string MultiCloudCloudAgentBase::get_refresh_token() const
{
    return {};
}

bool MultiCloudCloudAgentBase::ensure_token_fresh(const std::string& reason) 
{
    return false;
}

std::string MultiCloudCloudAgentBase::get_cloud_service_host() 
{
    return {};
}

std::string MultiCloudCloudAgentBase::get_cloud_login_url(const std::string& language) 
{
    return {};
}

int MultiCloudCloudAgentBase::connect_server() 
{
    return -1;
}

bool MultiCloudCloudAgentBase::is_server_connected() 
{
    return false;
}

int MultiCloudCloudAgentBase::refresh_connection() 
{
    return -1;
}

int MultiCloudCloudAgentBase::start_subscribe(std::string module) 
{
    return -1;
}

int MultiCloudCloudAgentBase::stop_subscribe(std::string module) 
{
    return -1;
}

int MultiCloudCloudAgentBase::add_subscribe(std::vector<std::string> dev_list) 
{
    return -1;
}

int MultiCloudCloudAgentBase::del_subscribe(std::vector<std::string> dev_list) 
{
    return -1;
}

void MultiCloudCloudAgentBase::enable_multi_machine(bool enable) 
{
}

int MultiCloudCloudAgentBase::get_user_presets(std::map<std::string, std::map<std::string, std::string>>* user_presets) 
{
    return -1;
}

std::string MultiCloudCloudAgentBase::request_setting_id(std::string name, std::map<std::string, std::string>* values_map, unsigned int* http_code) 
{
    return {};
}

int MultiCloudCloudAgentBase::put_setting(std::string setting_id, std::string name, std::map<std::string, std::string>* values_map, unsigned int* http_code, bool force) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_setting_list(std::string bundle_version, ProgressFn pro_fn, WasCancelledFn cancel_fn) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_setting_list2(std::string bundle_version, CheckFn chk_fn, ProgressFn pro_fn, WasCancelledFn cancel_fn) 
{
    return -1;
}

int MultiCloudCloudAgentBase::delete_setting(std::string setting_id) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_my_message(int type, int after, int limit, unsigned int* http_code, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::check_user_task_report(int* task_id, bool* printable) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_user_print_info(unsigned int* http_code, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_user_tasks(TaskQueryParams params, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_printer_firmware(std::string dev_id, unsigned* http_code, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_task_plate_index(std::string task_id, int* plate_index) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_user_info(int* identifier) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_subtask_info(std::string subtask_id, std::string* task_json, unsigned int* http_code, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_slice_info(std::string project_id, std::string profile_id, int plate_index, std::string* slice_json) 
{
    return -1;
}

int MultiCloudCloudAgentBase::query_bind_status(std::vector<std::string> query_list, unsigned int* http_code, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::modify_printer_name(std::string dev_id, std::string dev_name) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_camera_url(std::string dev_id, std::function<void(std::string)> callback) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_design_staffpick(int offset, int limit, std::function<void(std::string)> callback) 
{
    return -1;
}

int MultiCloudCloudAgentBase::start_publish(PublishParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn, std::string* out) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_model_publish_url(std::string* url) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_subtask(BBLModelTask* task, OnGetSubTaskFn getsub_fn) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_model_mall_home_url(std::string* url) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_model_mall_detail_url(std::string* url, std::string id) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_my_profile(std::string token, unsigned int* http_code, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_my_token(std::string ticket, unsigned int* http_code, std::string* http_body) 
{
    return -1;
}

int MultiCloudCloudAgentBase::track_enable(bool enable) 
{
    return -1;
}

int MultiCloudCloudAgentBase::track_remove_files() 
{
    return -1;
}

int MultiCloudCloudAgentBase::track_event(std::string evt_key, std::string content) 
{
    return -1;
}

int MultiCloudCloudAgentBase::track_header(std::string header) 
{
    return -1;
}

int MultiCloudCloudAgentBase::track_update_property(std::string name, std::string value, std::string type) 
{
    return -1;
}

int MultiCloudCloudAgentBase::track_get_property(std::string name, std::string& value, std::string type) 
{
    return -1;
}

bool MultiCloudCloudAgentBase::get_track_enable() 
{
    return false;
}

int MultiCloudCloudAgentBase::put_model_mall_rating(int design_id, int score, std::string content, std::vector<std::string> images, unsigned int& http_code, std::string& http_error) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_oss_config(std::string& config, std::string country_code, unsigned int& http_code, std::string& http_error) 
{
    return -1;
}

int MultiCloudCloudAgentBase::put_rating_picture_oss(std::string& config, std::string& pic_oss_path, std::string model_id, int profile_id, unsigned int& http_code, std::string& http_error) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_model_mall_rating_result(int job_id, std::string& rating_result, unsigned int& http_code, std::string& http_error) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_mw_user_preference(std::function<void(std::string)> callback) 
{
    return -1;
}

int MultiCloudCloudAgentBase::get_mw_user_4ulist(int seed, int limit, std::function<void(std::string)> callback) 
{
    return -1;
}

std::string MultiCloudCloudAgentBase::get_version() 
{
    return {};
}

int MultiCloudCloudAgentBase::set_on_server_connected_fn(AppOnServerConnectedFn fn) 
{
    return -1;
}

int MultiCloudCloudAgentBase::set_on_http_error_fn(AppOnHttpErrorFn fn) 
{
    return -1;
}

int MultiCloudCloudAgentBase::set_get_country_code_fn(GetCountryCodeFn fn) 
{
    return -1;
}

int MultiCloudCloudAgentBase::set_queue_on_main_fn(QueueOnMainFn fn) 
{
    return -1;
}

} // namespace Slic3r
