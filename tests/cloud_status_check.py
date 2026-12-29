from pathlib import Path
root = Path(__file__).resolve().parents[1] / 'src/slic3r/GUI'
source = (root/'Monitor.cpp').read_text()
assert '_L("Cloud Device")' not in source
assert 'AddPage(statusHost, _L("Status")' in source
assert 'm_status_info_panel->Show(true)' in source
assert 'm_select_machine.active_cloud_name' in source
print('PASS: existing Status host, native return and selector')
assert 'snap-status.js' in (root/'PrinterWebView.cpp').read_text()
assert 'device.name' in (root.parent/'Cloud/Providers/Snapmaker/SnapmakerCloudModule.hpp').read_text()
