// Classic scripts: the native file:// WebView calls the public functions by name.
var AccountRows = Object.create(null);
var accountMessages = Object.create(null);
var panelVisible = true;
var hasProviders = true;

function RegisterAccount(id, config) {
  AccountRows[id] = config;
  Object.assign(accountMessages, config.messages);
}

function HandleAccountMessage(message) {
  var handler = accountMessages[message.command];
  if (!handler) return false;
  handler(message.data || {}, message);
  return true;
}

function SetLoginPanelVisibility(visible) {
  panelVisible = !!visible;
  if (!panelVisible || !hasProviders) CloseAccountMenu();
  $('#LeftBoard').toggle(panelVisible && hasProviders);
}

function SetAccountProviders(providers) {
  if (!Array.isArray(providers)) return;
  hasProviders = false;
  Object.keys(AccountRows).forEach(function (id) {
    var account = AccountRows[id];
    account.enabled = providers.includes(account.key);
    $(account.section || account.row).toggle(account.enabled);
    if (!account.enabled) SetAccountSignedOut(id);
    hasProviders = hasProviders || account.enabled;
  });
  SetLoginPanelVisibility(panelVisible);
}

var m_OpenAccountMenu = null;

function SetAccountAvatar(selector, strAvatar, strName, strFallback) {
  var avatar = (strAvatar != null) ? String(strAvatar).trim() : '';
  if (avatar !== '' && avatar.indexOf('avatar_default') < 0) {
    if ($(selector).attr("src") !== avatar) $(selector).attr("src", avatar);
    return;
  }
  /*----no usable avatar from the vendor (or none supplied): multi-cloud rows use
    a neutral silhouette; never the nickname-derived studio badge----*/
  if (strFallback === 'silhouette') {
    var generic = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">'
      + '<rect width="64" height="64" rx="32" fill="#e5e7eb"/>'
      + '<circle cx="32" cy="24" r="11" fill="#9ca3af"/>'
      + '<path d="M12 56c0-11 9-18 20-18s20 7 20 18" fill="#9ca3af"/>'
      + '</svg>';
    var gsrc = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(generic);
    if ($(selector).attr("src") !== gsrc) $(selector).attr("src", gsrc);
    return;
  }
  var label = (strName || '').trim();
  if (label === '') {
    $(selector).removeAttr("src");
    return;
  }
  var ch = Array.from(label)[0].toUpperCase()
    .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
  var svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">'
    + '<rect width="64" height="64" rx="32" fill="#16745f"/>'
    + '<text x="32" y="43" text-anchor="middle" font-family="sans-serif" font-size="30" font-weight="600" fill="#fff">'
    + ch + '</text></svg>';
  var src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svg);
  if ($(selector).attr("src") !== src) $(selector).attr("src", src);
}

function OnAvatarLoadError(img) {
  img.removeAttribute("src");  // fall back to the placeholder glyph
}

function SetAccountSignedIn(strProvider, strAvatar, strName, strHandle) {
  var account = AccountRows[strProvider];

  if (!account || account.enabled === false) return;
  strName = String(strName || '').trim() || account.label;
  strHandle = strHandle || null;
  $(account.name).text(strName).attr("title", strName);  /*----long names are ellipsized----*/
  SetAccountAvatar(account.avatar, strAvatar, strName, account.fallback);
  /*----the handle is the one thing the row does not already show----*/
  $(account.row).addClass("SignedIn").data("handle", strHandle !== strName ? strHandle : null);
  $(account.dot).addClass("Online");

  if (m_OpenAccountMenu === strProvider) OpenAccountMenu(strProvider);
}

function SetAccountSignedOut(strProvider) {
  var account = AccountRows[strProvider];

  if (account.onOffline) account.onOffline();
  if (m_OpenAccountMenu === strProvider) CloseAccountMenu();
  $(account.name).text('').removeAttr("title");
  SetAccountAvatar(account.avatar, null);
  $(account.row).removeClass("SignedIn").removeData("handle");
  $(account.dot).removeClass("Online");
}

function OnAccountRowClick(strProvider) {
  var account = AccountRows[strProvider];
  if (!account || account.enabled === false || !panelVisible) return;
  var row = $(account.row);
  if (row.hasClass("Disabled")) return;

  if (!row.hasClass("SignedIn")) {
    CloseAccountMenu();
    SendSimpleCommand(account.loginCmd);
  } else if (m_OpenAccountMenu === strProvider) {
    CloseAccountMenu();
  } else {
    OpenAccountMenu(strProvider);
  }
}

function OpenAccountMenu(strProvider) {
  var account = AccountRows[strProvider];
  var row = $(account.row);
  var top = row[0].offsetTop + row[0].offsetHeight + 6;  /*----read the geometry before writing----*/
  var strHandle = row.data("handle") || "";

  $("#AccountMenuHandle").text(strHandle).css("display", strHandle === "" ? "none" : "block");
  $("#AccountMenu").css("top", top + "px").addClass("Open");
  $(".AccountRow").removeClass("MenuOpen").attr("aria-expanded", "false");
  row.addClass("MenuOpen").attr("aria-expanded", "true");
  m_OpenAccountMenu = strProvider;
}

function CloseAccountMenu() {
  $("#AccountMenuHandle").text("");
  $("#AccountMenu").removeClass("Open");
  $(".AccountRow").removeClass("MenuOpen").attr("aria-expanded", "false");
  m_OpenAccountMenu = null;
}

function OnAccountMenuLogout() {
  var account = AccountRows[m_OpenAccountMenu];
  CloseAccountMenu();
  if (account) SendSimpleCommand(account.logoutCmd);
}

function Set_AccountMenu_Event() {
  Object.values(AccountRows).forEach(function (account) {
    if (account.init) account.init();
  });

  $(document).mousedown(function (e) {
    if (m_OpenAccountMenu === null) return;
    if ($(e.target).closest("#AccountMenu, .AccountRow").length === 0) CloseAccountMenu();
  });

  $(document).keydown(function (e) {
    if (m_OpenAccountMenu !== null && e.key === "Escape") CloseAccountMenu();
  });

  /*----Enter and Space activate the div-based buttons of this panel----*/
  $(document).on("keydown", "#LoginArea [role=button], #LoginArea [role=menuitem]", function (e) {
    if (e.key !== "Enter" && e.key !== " " && e.key !== "Spacebar") return;
    e.preventDefault();
    this.click();
  });
}
