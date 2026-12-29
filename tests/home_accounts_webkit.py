"""Run with xvfb-run -a /usr/bin/python3 tests/home_accounts_webkit.py APP_ROOT."""
import sys
from pathlib import Path
import gi

gi.require_version('Gtk', '3.0')
gi.require_version('WebKit2', '4.1')
from gi.repository import Gtk, GLib, WebKit2

CHECK = """(() => {
  const commands = [];
  window.SendWXMessage = s => commands.push(JSON.parse(s).command);
  SetAccountProviders(['orca','bbl','flashforge','snapmaker']);
  SetBambuSectionExpanded(true,false);
  SetOrcaLoginInfo('', 'O', 'o'); SetBambuLoginInfo('', 'B');
  SetFlashforgeLoginInfo(true, '', 'F', 'f'); SetSnapmakerLoginInfo(true, '', 'S', 's');
  if ($('.AccountRow.SignedIn:visible').length !== 4) return 'missing rows';
  for (const name of ['Orca','Bambu','Flashforge','Snapmaker']) {
    if(name==='Bambu') {
      document.getElementById('BambuUserName').click();
      if(commands.pop()!=='homepage_open_makerworld') return 'nickname';
      document.querySelector('#BambuAccount .AccountChevron').dispatchEvent(new MouseEvent('click',{bubbles:true}));
    } else document.getElementById(name+'Account').click();
    if (!$('#AccountMenu').hasClass('Open')) return name;
    document.getElementById('AccountMenuLogout').click();
  }
  return commands.join(',');
})()"""
results = []


def done(view, result, *_):
    try:
        results.append(view.evaluate_javascript_finish(result).to_string())
    finally:
        Gtk.main_quit()


def loaded(view, stage):
    if stage == WebKit2.LoadEvent.FINISHED:
        view.evaluate_javascript(CHECK, -1, None, None, None, done, None)


if __name__ == '__main__':
    win = Gtk.Window()
    win.set_default_size(1200, 900)
    view = WebKit2.WebView.new_with_context(WebKit2.WebContext.new_ephemeral())
    win.add(view)
    win.show_all()
    view.connect('load-changed', loaded)
    view.load_uri((Path(sys.argv[1]).resolve() / 'resources/web/homepage/index.html').as_uri())
    GLib.timeout_add_seconds(15, Gtk.main_quit)
    Gtk.main()
    assert results == ['homepage_orca_logout,homepage_bambu_logout,multicloud_flash_logout,multicloud_snap_logout'], results
    print('PASS: WebKitGTK four account callbacks and logout destinations')
