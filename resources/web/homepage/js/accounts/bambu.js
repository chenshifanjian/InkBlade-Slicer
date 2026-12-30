RegisterAccount("bambu", {
  key: "bbl", label: "Bambu Cloud",
  section: "#BambuCloudSection",
  row: "#BambuAccount", name: "#BambuUserName", avatar: "#BambuAvatarIcon", dot: "#BambuStatusDot",
  loginCmd: "homepage_bambu_login_or_register", logoutCmd: "homepage_bambu_logout",
  onOffline: function () {
    if ($('#BambuAccount').hasClass('MakerActive')) GotoMenu('recent');
  },
  init: function () {
    $('#BambuAccount').on('keydown', function(e) {
      if (e.key === 'ArrowDown' && $(this).hasClass('SignedIn')) {
        e.preventDefault(); OnAccountRowClick('bambu');
      }
    });
    var bExpanded = false;
    try { bExpanded = localStorage.getItem(BAMBU_FOLD_KEY) === "1"; } catch (e) {}
    SetBambuSectionExpanded(bExpanded, false);
    SendMsg_GetBambuLoginInfo();
  },
  messages: {
    studio_bambu_userlogin: function (data) { SetBambuLoginInfo(data.avatar, data.name); },
    studio_bambu_useroffline: function () { SetBambuUserOffline(); },
    network_plugin_installtip: function (_, pVal) {
      // Bambu Cloud is unreachable without the network plugin, so its row only carries the tip.
      let bMissing = pVal["show"] * 1 == 1;

      $("#NoPluginTip").css("display", bMissing ? "block" : "none");
      $("#BambuAccount").toggleClass("Disabled", bMissing).attr("aria-disabled", bMissing ? "true" : null);
      if (bMissing) SetBambuSectionExpanded(true, false);
      if (bMissing && m_OpenAccountMenu === "bambu") CloseAccountMenu();
    }
  }
});

function OnBambuEntry(event) {
  const row = $('#BambuAccount');
  if (!panelVisible || AccountRows.bambu.enabled === false || row.hasClass('Disabled')) return;
  if (!row.hasClass('SignedIn') || $(event.target).closest('.AccountChevron').length) {
    OnAccountRowClick('bambu');
    return;
  }
  CloseAccountMenu();
  if (m_LibraryMode === 'bambu') { CloseLibrary(); return; }
  SendSimpleCommand('homepage_open_makerworld');
}

function SetMakerMode() {
  SetCloudMode(true);
  m_LibraryMode = 'bambu';
  $('.BtnItem').removeClass('BtnItemSelected');
  $('#BambuAccount').addClass('MakerActive');
}

function SetBambuLoginInfo(strAvatar, strName) { SetAccountSignedIn("bambu", strAvatar, strName, null); }
function SetBambuUserOffline() { SetAccountSignedOut("bambu"); }

function SendMsg_GetBambuLoginInfo() { SendSimpleCommand("get_bambu_login_info"); }
var BAMBU_FOLD_KEY = "OrcaHome_BambuCloudExpanded";

/*----Bambu Cloud is secondary, so its account folds away under the main one----*/
function SetBambuSectionExpanded(bExpanded, bPersist) {
  $("#BambuCloudBody").toggleClass("Expanded", bExpanded);
  $("#BambuAccount").attr("tabindex", bExpanded ? "0" : "-1");  /*----keep the folded row out of the tab order----*/
  $("#BambuCloudHeader").toggleClass("Expanded", bExpanded).attr("aria-expanded", bExpanded ? "true" : "false");
  if (!bExpanded && m_OpenAccountMenu === "bambu") CloseAccountMenu();
  // Best effort: the fold is a per-machine convenience, not a synced preference.
  if (bPersist) { try { localStorage.setItem(BAMBU_FOLD_KEY, bExpanded ? "1" : "0"); } catch (e) {} }
}

function ToggleBambuSection() {
  SetBambuSectionExpanded(!$("#BambuCloudBody").hasClass("Expanded"), true);
}
