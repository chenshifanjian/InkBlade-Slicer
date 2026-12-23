// SPDX-License-Identifier: AGPL-3.0-only
#include "MultiCloudPrinterAgentBase.hpp"

namespace Slic3r {

void MultiCloudPrinterAgentBase::set_cloud_agent(std::shared_ptr<ICloudServiceAgent> cloud) 
{
}

int MultiCloudPrinterAgentBase::send_message(std::string dev_id, std::string json_str, int qos, int flag) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::connect_printer(const PrinterConnectionParams& params) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::disconnect_printer() 
{
    return -1;
}

int MultiCloudPrinterAgentBase::send_message_to_printer(std::string dev_id, std::string json_str, int qos, int flag) 
{
    return -1;
}

bool MultiCloudPrinterAgentBase::start_discovery(bool start, bool sending) 
{
    return false;
}

int MultiCloudPrinterAgentBase::bind_detect(std::string dev_ip, std::string sec_link, detectResult& detect) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_server_callback(OnServerErrFn fn) 
{
    return -1;
}

std::string MultiCloudPrinterAgentBase::get_user_selected_machine() 
{
    return {};
}

int MultiCloudPrinterAgentBase::set_user_selected_machine(std::string dev_id) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::start_print(PrintParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn, OnWaitFn wait_fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::start_local_print_with_record(PrintParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn, OnWaitFn wait_fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::start_send_gcode_to_sdcard(PrintParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn, OnWaitFn wait_fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::start_local_print(PrintParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::start_sdcard_print(PrintParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_on_ssdp_msg_fn(OnMsgArrivedFn fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_on_printer_connected_fn(OnPrinterConnectedFn fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_on_subscribe_failure_fn(GetSubscribeFailureFn fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_on_message_fn(OnMessageFn fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_on_user_message_fn(OnMessageFn fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_on_local_connect_fn(OnLocalConnectedFn fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_on_local_message_fn(OnMessageFn fn) 
{
    return -1;
}

int MultiCloudPrinterAgentBase::set_queue_on_main_fn(QueueOnMainFn fn) 
{
    return -1;
}

AgentInfo MultiCloudPrinterAgentBase::get_agent_info() 
{
    return get_agent_info_static();
}

} // namespace Slic3r
