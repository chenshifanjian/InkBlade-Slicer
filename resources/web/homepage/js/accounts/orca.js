RegisterAccount("orca", {
  key: "orca", label: "Orca Cloud",
  row: "#OrcaAccount",  name: "#UserName",      avatar: "#UserAvatarIcon",  dot: null,
  loginCmd: "homepage_orca_login_or_register",  logoutCmd: "homepage_orca_logout",
  messages: {
    orca_userlogin: function (data) { SetOrcaLoginInfo(data.avatar, data.name, data.account); },
    orca_useroffline: function () { SetOrcaUserOffline(); }
  }
});

function SetOrcaLoginInfo(strAvatar, strName, strAccount) { SetAccountSignedIn("orca", strAvatar, strName, strAccount); }
function SetOrcaUserOffline() { SetAccountSignedOut("orca"); }
function SendMsg_GetOrcaLoginInfo() { SendSimpleCommand("get_orca_login_info"); }
