"""Write path: FlashForge's own closed libFlashNetwork (shipped with Flash Studio for Linux), driven via ctypes.

The cloud takes printer commands over MQTT; the broker credentials are negotiated inside the library
(fnet_getMqttConfig), so we reuse it instead of re-implementing that handshake. This project does NOT ship
the library: point FFCLOUD_LIB_DIR at a directory holding `libFlashNetwork.so` and `FLASHNETWORK9.DAT`
taken from your own Flash Studio install (see docs/CAPTURE.md). Linux x86-64 only.

Connection is short-lived: connect, publish, disconnect. No sync-login and no subscriptions, so other
clients (phone app, slicer) are not told about a new login.
"""
import ctypes as C
import os
import time

from .cloud import CloudError

LIB_DIR = os.environ.get("FFCLOUD_LIB_DIR", os.path.expanduser("~/.local/share/ffcloud"))

# fnet_conn_write_data_type_t (FlashNetwork.h, Flash Studio 1.7.9)
START_JOB, TEMP, LIGHT, AIR_FILTER, PRINTER, JOB = 2, 4, 5, 6, 13, 14


class S_light(C.Structure):
    _fields_ = [("lightStatus", C.c_char_p)]


class S_temp(C.Structure):
    _fields_ = [("platformTemp", C.c_double), ("rightTemp", C.c_double), ("leftTemp", C.c_double),
                ("chamberTemp", C.c_double), ("nozzlesTemp", C.POINTER(C.c_double)), ("nozzlesCnt", C.c_int)]


class S_air(C.Structure):
    _fields_ = [("internalFanStatus", C.c_char_p), ("externalFanStatus", C.c_char_p)]


class S_printer(C.Structure):
    _fields_ = [(k, C.c_double) for k in ("zAxisCompensation", "printSpeedAdjust", "coolingFanSpeed",
                                          "coolingFanLeftSpeed", "chamberFanSpeed")]


class S_job(C.Structure):
    _fields_ = [("jobId", C.c_char_p), ("action", C.c_char_p)]


class S_map(C.Structure):
    _fields_ = [("toolId", C.c_int), ("slotId", C.c_int), ("materialName", C.c_char_p),
                ("toolMaterialColor", C.c_char_p), ("slotMaterialColor", C.c_char_p)]


class S_local_job(C.Structure):
    _fields_ = [("jobId", C.c_char_p), ("thumbUrl", C.c_char_p), ("fileName", C.c_char_p)] + \
        [(k, C.c_int) for k in ("printNow", "levelingBeforePrint", "flowCalibration", "firstLayerInspection",
                                "timeLapseVideo", "useMatlStation", "gcodeToolCnt")] + \
        [("materialMappings", C.POINTER(S_map))]


class S_job_result(C.Structure):
    _fields_ = [("jobId", C.c_char_p), ("thumbUrl", C.c_char_p)]


class S_write(C.Structure):
    _fields_ = [("type", C.c_int), ("data", C.c_void_p), ("topic", C.c_char_p), ("qos", C.c_int)]


class S_log(C.Structure):
    _fields_ = [("fileDir", C.c_char_p), ("expireHours", C.c_int), ("level", C.c_int)]


class S_mqtt_cfg(C.Structure):
    _fields_ = [("userTopic", C.c_char_p), ("commonTopics", C.c_void_p), ("commonTopicCnt", C.c_int)]


CB_STATUS = C.CFUNCTYPE(None, C.c_int, C.c_void_p)
CB_UPDATE = C.CFUNCTYPE(C.c_int, C.POINTER(C.c_void_p), C.c_void_p)
CB_READ = C.CFUNCTYPE(None, C.c_void_p, C.c_void_p)


class S_conn_settings(C.Structure):
    _fields_ = [("clientId", C.c_char_p), ("st", CB_STATUS), ("std", C.c_void_p), ("up", CB_UPDATE),
                ("upd", C.c_void_p), ("rd", CB_READ), ("rdd", C.c_void_p)]


# fnet::ConnDataProc::writeData2Str(const fnet_conn_write_data*) -> std::string (exported, Itanium ABI)
_WRITE2STR = "_ZN4fnet12ConnDataProc13writeData2StrB5cxx11EPK20fnet_conn_write_data"


class NetLib:
    """with NetLib(cloud) as n: n.payload(...) (offline) / n.connect(); n.send(...)"""

    def __init__(self, cloud):
        self.cloud, self.conn = cloud, None

    def __enter__(self):
        so = os.path.join(LIB_DIR, "libFlashNetwork.so")
        if not os.path.exists(so):
            raise CloudError(f"{so} not found: commands need FlashForge's libFlashNetwork (see docs/CAPTURE.md)")
        L = self.L = C.CDLL(so)
        L.fnet_allocString.restype = C.c_void_p
        self._log = S_log(os.path.join(LIB_DIR).encode(), 1, 0)  # log level OFF
        if L.fnet_initlize(os.path.join(LIB_DIR, "FLASHNETWORK9.DAT").encode(), C.byref(self._log)) != 0:
            raise CloudError("libFlashNetwork failed to initialise (missing/mismatched FLASHNETWORK9.DAT?)")
        return self

    def __exit__(self, *exc):
        if self.conn:
            self.L.fnet_connectionStop(self.conn)
            self.L.fnet_freeConnection(self.conn)
        self.L.fnet_uninitlize()

    def payload(self, kind, data, topic):
        """Exact JSON the library would publish, without touching the network."""
        f = getattr(self.L, _WRITE2STR)
        f.restype, f.argtypes = None, [C.c_void_p, C.c_void_p]
        w = S_write(kind, C.cast(C.byref(data), C.c_void_p), topic.encode(), 1)
        out = (C.c_char * 32)()  # std::string returned through a hidden pointer
        f(C.addressof(out), C.byref(w))
        return C.string_at(C.c_void_p.from_buffer(out, 0).value, C.c_size_t.from_buffer(out, 8).value).decode()

    def connect(self, wait_s=10):
        L, cid = self.L, self.cloud.client_id
        cfg = C.POINTER(S_mqtt_cfg)()
        r = L.fnet_getMqttConfig(cid.encode(), self.cloud.access_token().encode(), C.byref(cfg), 15000)
        if r != 0:
            raise CloudError(f"cloud refused the MQTT config (fnet error {r})")
        L.fnet_freeMqttConfig(cfg)
        self._ok = False

        def on_status(status, _):
            self._ok = status == 0

        def on_update(out, _):
            out[0] = L.fnet_allocString(cid.encode(), len(cid))
            return 0

        self._cbs = (CB_STATUS(on_status), CB_UPDATE(on_update), CB_READ(lambda d, _: None))  # keep refs alive
        self._settings = S_conn_settings(cid.encode(), self._cbs[0], None, self._cbs[1], None, self._cbs[2], None)
        conn = C.c_void_p()
        if L.fnet_createConnection(C.byref(conn), C.byref(self._settings)) != 0:
            raise CloudError("MQTT connection failed")
        self.conn = conn
        end = time.time() + wait_s
        while not self._ok and time.time() < end:
            time.sleep(0.1)

    def send(self, kind, data, topic):
        w = S_write(kind, C.cast(C.byref(data), C.c_void_p), topic.encode(), 1)
        r = self.L.fnet_connectionSend(self.conn, C.byref(w))
        if r != 0:
            raise CloudError(f"command rejected by the library (fnet error {r})")

    def add_job(self, dev_id, job):
        """HTTP POST /device/localJob: registers a print job in the cloud and returns (jobId, thumbUrl)."""
        res = C.POINTER(S_job_result)()
        r = self.L.fnet_wanDevAddJob(self.cloud.client_id.encode(), self.cloud.access_token().encode(),
                                     str(dev_id).encode(), C.byref(job), C.byref(res), 15000)
        if r != 0:
            raise CloudError(f"cloud refused to create the job (fnet error {r})")
        return res.contents.jobId, res.contents.thumbUrl
