"""Offline account bridge regression. Optional argument: installed application root."""
import shutil
import sys
from pathlib import Path
from playwright.sync_api import sync_playwright

ROOT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
HOME = ROOT.resolve() / 'resources/web/homepage'
CASES = {
    'orca': ('Orca', 'orca', 'homepage_orca_login_or_register', 'homepage_orca_logout'),
    'bbl': ('Bambu', 'studio_bambu', 'homepage_bambu_login_or_register', 'homepage_bambu_logout'),
    'flashforge': ('Flashforge', 'studio_flashforge', 'multicloud_flash_account', 'multicloud_flash_logout'),
    'snapmaker': ('Snapmaker', 'studio_snapmaker', 'multicloud_snap_account', 'multicloud_snap_logout'),
}
# Signed-in provider rows whose avatar/name opens a vendor library instead of the account menu.
LIBRARY = {
    'Bambu': 'homepage_open_makerworld',
    'Snapmaker': 'homepage_open_snapmaker_models',
    'Flashforge': 'homepage_open_flashforge_models',
}
# Each library row remembers which pane the native side opened, so the second click folds it.
LIBRARY_MODE = {'Bambu': 'SetMakerMode()', 'Snapmaker': 'SetSnapLibraryMode()',
                'Flashforge': 'SetFlashLibraryMode()'}


def check(page):
    page.set_default_timeout(2500)
    page.goto((HOME / 'index.html').as_uri() + '?lang=zh_CN')
    page.evaluate("window.sent=[];window.SendWXMessage=s=>sent.push(JSON.parse(s).command);true")

    def enable(keys):
        page.evaluate("providers=>HandleStudio({command:'cloud_providers_info',data:{providers}})", list(keys))

    def status(prefix, online):
        page.evaluate('msg=>HandleStudio(msg)', {'command': prefix + ('_userlogin' if online else '_useroffline'),
                                               'data': {'name': prefix, 'account': 'test-' + prefix}})

    assert page.locator('.AccountRow[aria-haspopup=true]').count() == 4
    enable(['flashforge'])
    assert page.locator('#FlashforgeAccount').is_visible(), 'vendor hidden without Orca'
    assert not page.locator('#OrcaAccount').is_visible()
    enable(CASES)
    page.evaluate('SetBambuSectionExpanded(true,false)')
    for mask in range(16):
        active = [key for i,key in enumerate(CASES) if mask & (1 << i)]
        enable(active)
        for key,(name,*_) in CASES.items():
            assert page.locator('#'+name+'Account').is_visible() == (key in active), (mask,key)
    for name,prefix,login,logout in CASES.values():
        row = page.locator('#'+name+'Account')
        row.click()
        assert page.evaluate('sent.splice(0)') == [login]
        status(prefix, True)
        assert row.locator('.AccountName').inner_text() == prefix
        if name in LIBRARY:
            mode_fn = LIBRARY_MODE[name]
            for element in ['.AccountAvatar', '.AccountName']:
                row.locator(element).click()
                assert page.evaluate('sent.splice(0)') == [LIBRARY[name]], name
                assert not page.locator('#AccountMenuLogout').is_visible()
                # The native side marks the pane open, so the next click folds it away again.
                page.evaluate(mode_fn)
                row.locator(element).click()
                assert page.evaluate('sent.splice(0)') == ['homepage_close_cloud'], (name, element)
                assert not page.locator('#AccountMenuLogout').is_visible()
            row.locator('.AccountChevron').click()
        else:
            row.click()
        assert page.locator('#AccountMenuLogout').is_visible()
        page.locator('#AccountMenuLogout').click()
        assert page.evaluate('sent.splice(0)') == [logout]
        status(prefix, False)
        assert 'SignedIn' not in row.get_attribute('class')
        status(prefix, True)
    page.evaluate("SetOrcaLoginInfo('', 'O', 'o'); SetBambuLoginInfo('', 'B'); SetFlashforgeLoginInfo(true,'','F','f'); SetSnapmakerLoginInfo(true,'','S','s')")
    assert page.locator('.AccountRow.SignedIn').count() == 4
    # Enter on a signed-in row is the same entry as the pointer: it opens 闪铸工坊.
    page.locator('#FlashforgeAccount').press('Enter')
    assert page.evaluate('sent.splice(0)') == ['homepage_open_flashforge_models']
    page.evaluate('SetFlashLibraryMode()')
    assert 'MakerActive' in page.locator('#FlashforgeAccount').get_attribute('class')
    page.locator('#FlashforgeAccount .AccountChevron').click()
    assert page.evaluate('sent.splice(0)') == []
    assert page.locator('#AccountMenuLogout').is_visible()
    page.evaluate('CloseAccountMenu()')
    page.evaluate('SetSnapmakerLoginInfo(false)')
    assert page.locator('#FlashforgeAccount').get_attribute('aria-expanded') == 'false'
    # The Snapmaker row keeps the normal menu when opened via the chevron, and opens 快造工坊 on the row itself.
    page.evaluate('CloseAccountMenu()')
    page.evaluate('SetSnapmakerLoginInfo(true, "", "S", "s")')
    page.locator('#SnapmakerAccount .AccountChevron').click()
    assert page.locator('#AccountMenuLogout').is_visible()
    page.evaluate('CloseAccountMenu()')
    assert page.locator('.AccountRow.SignedIn').count() == 4
    enable(['orca','bbl','snapmaker'])
    assert not page.locator('#AccountMenuLogout').is_visible()
    page.evaluate("SetFlashforgeLoginInfo(true, '', 'late', 'late')")
    assert page.locator('#FlashforgeUserName').text_content() == ''
    page.evaluate('SetLoginPanelVisibility(false)')
    assert not page.locator('#LeftBoard').is_visible()
    page.evaluate('SetLoginPanelVisibility(true); HandleStudio({command:"network_plugin_installtip",show:1})')
    page.locator('#BambuAccount').evaluate('el=>el.click()')
    assert page.evaluate('sent') == []
    print('PASS: 16 visibility combinations, four login/logout routes, library rows, menu isolation, global hide, plugin guard')


if __name__ == '__main__':
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=shutil.which('chromium'))
        check(browser.new_page(offline=True))
        browser.close()
