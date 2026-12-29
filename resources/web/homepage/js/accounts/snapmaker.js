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
