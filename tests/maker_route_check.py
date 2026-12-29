from pathlib import Path
root = Path(__file__).resolve().parents[1]
pane = (root / "src/slic3r/Cloud/Providers/Bambu/UI/MakerPane.hpp").read_text()
assert '"/zh/studio/webview"' in pane, 'missing embedded model catalog'
assert '"/zh/makerlab"' in pane and 'from=bambustudio' not in pane
assert 'AddScriptMessageHandler' not in pane
home = (root / "src/slic3r/GUI/WebViewDialog.cpp").read_text()
assert 'm_browser->Bind(wxEVT_WEBVIEW_SCRIPT_MESSAGE_RECEIVED' in home
assert 'source == m_browser' in home and 'm_home_url.BeforeFirst' in home
print('PASS: dedicated catalog, MakerLab, local-only binding')
