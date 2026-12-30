RegisterAccount("snapmaker", {
  key: "snapmaker", label: "Snapmaker Cloud",
  section: "#SnapmakerCloudSection",
  row: "#SnapmakerAccount", name: "#SnapmakerUserName", avatar: "#SnapmakerAvatarIcon", dot: "#SnapmakerStatusDot",
  fallback: "silhouette",
  loginCmd: "multicloud_snap_account", logoutCmd: "multicloud_snap_logout",
  messages: {
    studio_snapmaker_userlogin: function (data) { SetSnapmakerLoginInfo(true, data.avatar, data.name, data.account); },
    studio_snapmaker_useroffline: function () { SetSnapmakerLoginInfo(false); }
  }
});

function SetSnapmakerLoginInfo(strSignedIn, strAvatar, strName, strHandle) {
  if (strSignedIn) SetAccountSignedIn("snapmaker", strAvatar || null, strName || "快造云", strHandle || null);
  else SetAccountSignedOut("snapmaker");
}

/*----Signed in: the row itself is the entry point into 快造工坊 (the vendor model library).
      Unauthenticated, or the chevron, keeps the normal login / account menu behaviour----*/
function OnSnapmakerEntry(event) {
  const row = $('#SnapmakerAccount');
  if (!panelVisible || AccountRows.snapmaker.enabled === false || row.hasClass('Disabled')) return;
  if (!row.hasClass('SignedIn') || $(event.target).closest('.AccountChevron').length) {
    OnAccountRowClick('snapmaker');
    return;
  }
  CloseAccountMenu();
  if (m_LibraryMode === 'snapmaker') { CloseLibrary(); return; }
  SendSimpleCommand('homepage_open_snapmaker_models');
}

/*----The library pane replaces the right-hand content, so mirror the MakerWorld state----*/
function SetSnapLibraryMode() {
  SetCloudMode(true);
  m_LibraryMode = 'snapmaker';
  $('.BtnItem').removeClass('BtnItemSelected');
  $('#SnapmakerAccount').addClass('MakerActive');
}
