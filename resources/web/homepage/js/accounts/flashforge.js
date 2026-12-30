RegisterAccount("flashforge", {
  key: "flashforge", label: "Flashforge Cloud",
  section: "#FlashforgeCloudSection",
  row: "#FlashforgeAccount", name: "#FlashforgeUserName", avatar: "#FlashforgeAvatarIcon", dot: "#FlashforgeStatusDot",
  fallback: "silhouette",
  loginCmd: "multicloud_flash_account", logoutCmd: "multicloud_flash_logout",
  messages: {
    studio_flashforge_userlogin: function (data) { SetFlashforgeLoginInfo(true, data.avatar, data.name, data.account); },
    studio_flashforge_useroffline: function () { SetFlashforgeLoginInfo(false); }
  }
});

function SetFlashforgeLoginInfo(strSignedIn, strAvatar, strName, strHandle) {
  if (strSignedIn) SetAccountSignedIn("flashforge", strAvatar || null, strName || "闪铸云", strHandle || null);
  else SetAccountSignedOut("flashforge");
}

/*----Signed in: the row itself is the entry point into 闪铸工坊 (the vendor model library).
      Unauthenticated, or the chevron, keeps the normal login / account menu behaviour----*/
function OnFlashforgeEntry(event) {
  const row = $('#FlashforgeAccount');
  if (!panelVisible || AccountRows.flashforge.enabled === false || row.hasClass('Disabled')) return;
  if (!row.hasClass('SignedIn') || $(event.target).closest('.AccountChevron').length) {
    OnAccountRowClick('flashforge');
    return;
  }
  CloseAccountMenu();
  if (m_LibraryMode === 'flashforge') { CloseLibrary(); return; }
  SendSimpleCommand('homepage_open_flashforge_models');
}

/*----The library pane replaces the right-hand content, so mirror the MakerWorld state----*/
function SetFlashLibraryMode() {
  SetCloudMode(true);
  m_LibraryMode = 'flashforge';
  $('.BtnItem').removeClass('BtnItemSelected');
  $('#FlashforgeAccount').addClass('MakerActive');
}
