"""HTTP side of the FlashForge cloud: OAuth login and read-only device endpoints. Stdlib only.

Credentials (first match wins):
  FFCLOUD_ACCESS_TOKEN (used as-is, no refresh), FFCLOUD_REFRESH_TOKEN, or FFCLOUD_EMAIL + FFCLOUD_PASSWORD (env), or
  ~/.config/ffcloud/credentials.json  {"email": ..., "password": ...} or {"refresh_token": ...}
After the first password login only the refresh token is kept in that file (mode 0600).
"""
import json
import os
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid

AUTH = "https://auth.voxelshare.com/oauth/token"
API = "https://api.voxelshare.com/api/v2/external/truck/device"
# Public OAuth client id of FlashForge's own slicer (Flash Studio / Orca-Flashforge). It is not a secret:
# every slicer install ships it inside resources/data/FLASHNETWORK*.DAT. Override if FlashForge rotates it.
CLIENT_ID = os.environ.get("FFCLOUD_CLIENT_ID", "9157eef8-14fe-4791-8b70-3bef0d4e0070")
UA = "FlashNetwork/3.0.0"
CONF = os.environ.get("FFCLOUD_CONFIG", os.path.expanduser("~/.config/ffcloud/credentials.json"))
CACHE = os.path.join(os.environ.get("XDG_RUNTIME_DIR") or os.path.expanduser("~/.cache"), "ffcloud-access.json")


class CloudError(Exception):
    pass


def _http(url, method="GET", headers=None):
    req = urllib.request.Request(url, method=method, headers=headers or {})
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, json.loads(r.read() or b"{}")
    except urllib.error.HTTPError as e:
        try:
            return e.code, json.loads(e.read() or b"{}")
        except ValueError:
            return e.code, {}
    except (urllib.error.URLError, TimeoutError, OSError) as e:
        raise CloudError(f"network: {e}")


def _write_private(path, obj):
    os.makedirs(os.path.dirname(path), mode=0o700, exist_ok=True)
    tmp = path + ".tmp"
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w") as f:
        json.dump(obj, f)
    os.replace(tmp, path)


def parse_tokens(body):
    """Accepts snake_case or camelCase, with or without a {"data": {...}} envelope."""
    d = body.get("data") if isinstance(body.get("data"), dict) else body
    return (d.get("access_token") or d.get("accessToken"), d.get("refresh_token") or d.get("refreshToken"),
            int(d.get("expires_in") or d.get("expiresIn") or 3600))


class Cloud:
    def __init__(self, client_suffix="ffcloud"):
        # clientId only needs to be stable per install; the slicer uses pc_<machine-id>_<uuid>
        self.client_id = "pc_" + uuid.uuid5(uuid.NAMESPACE_DNS, client_suffix + str(uuid.getnode())).hex

    # --- auth -------------------------------------------------------------
    def _creds(self):
        e = os.environ
        if e.get("FFCLOUD_REFRESH_TOKEN"):
            return {"refresh_token": e["FFCLOUD_REFRESH_TOKEN"]}
        if e.get("FFCLOUD_EMAIL") and e.get("FFCLOUD_PASSWORD"):
            return {"email": e["FFCLOUD_EMAIL"], "password": e["FFCLOUD_PASSWORD"]}
        try:
            c = json.load(open(CONF))
        except (OSError, ValueError):
            c = {}
        if c.get("refresh_token") or (c.get("email") and c.get("password")):
            return c
        raise CloudError(f"no credentials: set FFCLOUD_EMAIL/FFCLOUD_PASSWORD or write {CONF}")

    def access_token(self):
        if os.environ.get("FFCLOUD_ACCESS_TOKEN"):
            return os.environ["FFCLOUD_ACCESS_TOKEN"]
        try:
            c = json.load(open(CACHE))
            if c["exp"] > time.time() + 60:
                return c["t"]
        except (OSError, ValueError, KeyError):
            pass
        cr = self._creds()
        if cr.get("refresh_token"):
            q = {"grant_type": "refresh_token", "refresh_token": cr["refresh_token"], "scope": "*", "client_id": CLIENT_ID}
        else:  # the official client sends the password in the query string; we mirror it, never log it
            q = {"grant_type": "password", "scope": "*", "password_type": "password", "client_id": CLIENT_ID,
                 "username": cr["email"], "password": cr["password"]}
        st, body = _http(AUTH + "?" + urllib.parse.urlencode(q), "POST",
                         {"Accept": "application/json", "Accept-Language": "en", "User-Agent": UA})
        a, r, exp = parse_tokens(body)
        if st != 200 or not a:
            raise CloudError("login rejected (bad e-mail/password or expired refresh token)" if st in (400, 401)
                             else f"login failed (HTTP {st})")
        if r and not os.environ.get("FFCLOUD_REFRESH_TOKEN"):
            _write_private(CONF, {"refresh_token": r})  # password is dropped once we have a refresh token
        _write_private(CACHE, {"t": a, "exp": time.time() + exp})
        return a

    # --- read endpoints -----------------------------------------------------
    def headers(self, token):
        return {"Accept": "application/json", "clientType": "pc", "clientId": self.client_id,
                "token": token, "User-Agent": UA}

    def get(self, route):
        st, body = _http(API + route, headers=self.headers(self.access_token()))
        if st == 401:  # cached token died: drop it and retry once
            try:
                os.remove(CACHE)
            except OSError:
                pass
            st, body = _http(API + route, headers=self.headers(self.access_token()))
        if st != 200:
            raise CloudError(f"API HTTP {st}: {body.get('msg', '')}")
        return body.get("data", body)

    @staticmethod
    def _unwrap(d, *keys):
        if isinstance(d, list):
            return d
        for k in keys:
            if d.get(k) is not None:
                return d[k]
        return d

    def devices(self):
        return self._unwrap(self.get("/list?currentPage=1&pageSize=100&appId=31&platform=14"), "detail", "list") or []

    def detail(self, dev_id):
        return self._unwrap(self.get("/details?" + urllib.parse.urlencode({"id": dev_id})), "detail")

    def files(self, dev_id):
        return self._unwrap(self.get("/local_files?" + urllib.parse.urlencode({"id": dev_id})), "detail", "list") or []

    def printer(self, index=0, allow_offline=False):
        """(list entry, detail) of one printer; raises if it is offline (unless allow_offline, e.g. dry-runs)."""
        devs = self.devices()
        if not devs:
            raise CloudError("no printer bound to this account")
        dev = devs[index]
        if not allow_offline and dev.get("lastMqttStatus") not in (None, "online"):
            raise CloudError(f"printer offline (cloud says '{dev.get('lastMqttStatus')}')")
        return dev, self.detail(dev.get("deviceID"))
