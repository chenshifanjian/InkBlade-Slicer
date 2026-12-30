from pathlib import Path
root = Path(__file__).resolve().parents[1]
pane = (root / "src/slic3r/Cloud/Providers/Bambu/UI/MakerPane.hpp").read_text()
assert '"/zh/studio/webview"' in pane, 'missing embedded model catalog'
assert '"/zh/makerlab"' in pane and 'from=bambustudio' not in pane
assert 'AddScriptMessageHandler' not in pane
home = (root / "src/slic3r/GUI/WebViewDialog.cpp").read_text()
assert 'm_browser->Bind(wxEVT_WEBVIEW_SCRIPT_MESSAGE_RECEIVED' in home
assert 'source == m_browser' in home and 'm_home_url.BeforeFirst' in home

assert 'webkit_web_view_download_uri' in pane, 'no native download for cross-site 3MF links'
assert 'webkit_user_content_manager_register_script_message_handler_in_world' in pane
assert 'issueTicket()' in pane and 'Maker::sign_in(' in pane and 'accountCurrent()' in pane, 'ticket is never used by pane'
assert 'installRelay(native)' in pane
assert 'Maker::profilePath(dataDir, accountId, cn)' in pane and 'config.SetDataPath(' in pane
assert 'webkit_cookie_manager_set_persistent_storage' in pane and 'webkit_web_view_is_ephemeral(native)' in pane
assert 'request_bind_ticket' in home and 'get_user_id(BBL_CLOUD_PROVIDER)' in home, 'missing Bambu authorization'
assert 'handle_web_request' not in pane and 'get_my_token' not in pane
delivery = home.split('new MakerPane(', 1)[1].split('}, stillCurrent,', 1)[0]
assert 'is_background_process_slicing()' in delivery and 'is_loading_project()' in delivery, 'busy plater not guarded'
assert 'can_load_project()' in delivery and '"<loadall>"' in delivery, 'explicit profile must load the whole project'
assert 'request_open_project(path)' in delivery, 'normal imports must keep existing preferences'
assert 'importFile(file,true)' not in pane, 'selected profile still requires redundant confirmation'
print('PASS: private channel, separate profile project route and ordinary import, regional login wiring')