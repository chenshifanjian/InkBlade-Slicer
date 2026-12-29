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
