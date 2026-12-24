"""Local S1BW file validation, upload and CSV sessions. No network client or device commands."""
from __future__ import annotations
import asyncio
import binascii
from datetime import datetime, timedelta, timezone
from zoneinfo import ZoneInfo
KYIV = ZoneInfo("Europe/Kyiv")
import hashlib
import json
import logging
import os
from pathlib import Path
import re
import secrets
import struct
import time

_LOG = logging.getLogger(__name__)
DOMAIN = "atorch_s1bw"
CONTROL = "input_boolean.atorch_record"
STATUS = "sensor.atorch_s1bw_log"
RELEASE = "sensor.atorch_s1bw_release"
NAME = re.compile(r"atorch_s1bw_v((?:0|[1-9][0-9]{0,3})(?:\.(?:0|[1-9][0-9]{0,3})){2})_ota\.bin")
SIZE = 528384
HEADER = "3d00dab844bb40424d0d6b762a9f332d69d158719589214b9e0cb870a913aed7"
SHA1_0_0 = "b566eed7ddcbbb70d1349bc67d2f01f5e68d9c54b6470fc9ecf440e51137ad78"

APP_VERSION = re.compile(rb"S1BW (v(?:0|[1-9][0-9]{0,3})(?:\.(?:0|[1-9][0-9]{0,3})){2})\0")

def inspect_data(raw):
    """Check the whole image. The version is read from the app itself."""
    data = bytearray(raw)
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != SIZE or hashlib.sha256(data[:0x4000]).hexdigest() != HEADER:
        raise ValueError("Unexpected S1BW loader")
    for a in range(0x4000,0x80812,32):
        k = 0x8d07 ^ ((a-0x4000)//4)
        for j in range(a,min(a+32,0x80812)):
            data[j] ^= k&255
            k = ((k<<1) ^ (0x1021 if k&32768 else 0)) & 65535
    for a in (0x4000,0x4020,0x4040,0x7f7f2):
        h,c,o,n = struct.unpack_from("<HHII",data,a)
        start,end = (a+32,a+n) if a in (0x4000,0x7f7f2) else (0x4000+o,0x4000+o+n)
        if not (0x4000<=start<=end<=len(data)) or h!=binascii.crc_hqx(data[a+2:a+32],0) or c!=binascii.crc_hqx(data[start:end],0):
            raise ValueError("Invalid firmware CRC")
    found = set(APP_VERSION.findall(bytes(data[0x4120:0x7f524])))
    if len(found) != 1:
        raise ValueError("Version not found in app")
    version = found.pop().decode()
    if version=="v1.0.0" and digest!=SHA1_0_0:
        raise ValueError("SHA-256 mismatch for v1.0.0")
    return dict(version=version,file="atorch_s1bw_"+version+"_ota.bin",sha256=digest,size=SIZE)

def inspect_file(path):
    if not NAME.fullmatch(path.name) or path.is_symlink() or path.stat().st_size != SIZE:
        raise ValueError("Wrong model, filename or size")
    meta = inspect_data(path.read_bytes())
    if meta["file"] != path.name:
        raise ValueError("Version does not match app")
    return meta

def number(name):
    return tuple(map(int,NAME.fullmatch(name)[1].split(".")))

def store(root,raw):
    """Save a checked image. It becomes the offered one: newer files are kept as .old, which nobody looks at."""
    meta = inspect_data(raw)
    root.mkdir(parents=True,exist_ok=True)
    tmp = root/(".atorch-"+secrets.token_hex(8))
    try:
        with tmp.open("xb") as f:
            f.write(raw)
            f.flush()
            os.fsync(f.fileno())
        tmp.chmod(0o644)
        tmp.replace(root/meta["file"])
    finally:
        tmp.unlink(missing_ok=True)
    aside = []
    for f in sorted(root.glob("atorch_s1bw_v*_ota.bin")):
        if NAME.fullmatch(f.name) and number(f.name)>number(meta["file"]):
            f.replace(f.with_name(f.name+".old"))
            aside.append(f.name)
    return meta,aside

# What sensor ... MCU update status shows while the Wi-Fi module reads the file or writes it into the device
BUSY = {"Checking file SHA-256","Opening file again","Transferring","Identifying MCU","Turning relay off","Confirming OFF mode",
        "Entering loader","Erasing - wait","Transferred - waiting for app","Checking app version"}

class Catalog:
    def __init__(self,root):
        self.root=root
        self.key=None
        self.value=None

    def scan(self):
        self.root.mkdir(parents=True,exist_ok=True)
        files={number(f.name):f for f in self.root.glob("atorch_s1bw_v*_ota.bin") if NAME.fullmatch(f.name)}
        if not files:
            self.key=None
            return None
        path=files[max(files)]
        st=path.stat()
        key=(path.name,st.st_mtime_ns,st.st_size,st.st_ino)
        manifest=self.root/"atorch_latest.json"
        if self.key!=key or not manifest.exists():
            meta=inspect_file(path)
            tmp=self.root/(".atorch-"+secrets.token_hex(8))
            tmp.write_text(json.dumps(meta,indent=2)+"\n",encoding="utf-8")
            tmp.replace(manifest)
            self.value=meta
            self.key=key
        # Only the descriptor derived from the validated local file is trusted.
        return self.value

class Session:
    def __init__(self,root):
        self.root=root/"logs"
        self.path=None
        self.rows=0
        self.prev=None
        self.source=None
        self.last=None

    def start(self,stamp):
        self.root.mkdir(parents=True,exist_ok=True)
        path=self.root/("atorch_"+stamp.astimezone(KYIV).strftime("%Y%m%d_%H%M%S")+"_"+secrets.token_hex(6)+".csv")
        with path.open("x",encoding="utf-8-sig",newline="") as f:
            f.write("Дата і час (Київ);Module_ms;Interval_ms;V;A;W\r\n")
        self.path=path
        self.rows=0
        self.prev=self.source=self.last=None

    def append(self,source,stamp,packet):
        if not self.path or self.source not in (None,source):
            return False
        m=re.fullmatch(r"S1BW,([0-9]{1,10}),([0-9]{1,8}),([0-9]{1,8}),([0-9]{1,9})",packet)
        if not m:
            return False
        tick,v,a,w=map(int,m.groups())
        if tick>=2**32 or tick==self.prev:
            return False
        delta=None if self.prev is None else (tick-self.prev)&0xffffffff
        if delta is not None and delta>86400000:
            delta=None
        def val(x,n):
            return f"{x//10**n},{x%10**n:0{n}d}"
        fields=[stamp.astimezone(KYIV).strftime("%d.%m.%Y %H:%M:%S"),str(tick),str(delta) if delta is not None else "",val(v,2),val(a,3),val(w,2)]
        with self.path.open("a",encoding="utf-8",newline="") as f:
            f.write(";".join(fields)+"\r\n")
        self.rows+=1
        self.source=source
        self.last=time.monotonic()
        self.prev=tick
        return True

def upload_view(hass,root,refresh):
    from homeassistant.components.http import HomeAssistantView
    lock=asyncio.Lock()

    class Upload(HomeAssistantView):
        url="/api/atorch_s1bw/firmware"
        name="api:atorch_s1bw:firmware"

        async def post(self,request):
            user=request.get("hass_user")
            if user is None or not user.is_admin:
                return self.json_message("Потрібні права адміністратора",403)
            if request.content_length!=SIZE:
                return self.json_message("Це не файл _ota.bin для S1BW: має бути 528384 байти",400)
            raw=await request.read()
            async with lock:
                if any(s.entity_id.endswith("mcu_update_status") and s.state in BUSY for s in hass.states.async_all("sensor")):
                    return self.json_message("Зараз прилад оновлюється. Дочекайся кінця",409)
                try:
                    meta,aside=await hass.async_add_executor_job(store,root,raw)
                except ValueError as exc:
                    return self.json_message("Файл пошкоджений або не від S1BW. Нічого не змінено ("+str(exc)+")",400)
                except OSError as exc:
                    _LOG.error("Upload: %s",exc)
                    return self.json_message("Не вдалося записати файл: "+str(exc),500)
                await refresh()
            _LOG.info("Firmware %s uploaded",meta["version"])
            return self.json({"version":meta["version"],"aside":aside})
    return Upload()

async def async_setup(hass,config):
    from homeassistant.core import callback
    from homeassistant.helpers.event import async_track_time_interval
    from homeassistant.const import EVENT_STATE_CHANGED, EVENT_HOMEASSISTANT_STOP
    root=Path(hass.config.path("www","atorch"))
    cat=Catalog(root)
    session=Session(root)
    lock=asyncio.Lock()
    enabled=False
    last_report=0
    checking=False

    @callback
    def status(msg):
        hass.states.async_set(STATUS,msg,{"friendly_name":"Запис ATORCH","rows":session.rows,
            "file":session.path.name if session.path else "", "source":session.source or ""})

    async def update(now=None):
        nonlocal checking
        if checking:return
        checking=True
        try:
            meta=await hass.async_add_executor_job(cat.scan)
            attrs={"friendly_name":"Доступна прошивка ATORCH","descriptor":""}
            if meta:
                attrs.update(meta)
                attrs["descriptor"]=meta["version"]+"|"+meta["sha256"]
            hass.states.async_set(RELEASE,meta["version"] if meta else "Немає файлу",attrs)
        except (OSError,ValueError) as exc:
            hass.states.async_set(RELEASE,"Помилка файлу",{"descriptor":"","error":str(exc)})
        finally:
            checking=False
        if enabled and session.last and time.monotonic()-session.last>8:
            status("Немає нових даних")

    async def process(entity,state,stamp):
        nonlocal enabled,last_report
        async with lock:
            try:
                if entity==CONTROL:
                    if state=="on" and not enabled:
                        await hass.async_add_executor_job(session.start,stamp)
                        enabled=True
                        last_report=0
                        status("Очікую дані")
                    elif state!="on":
                        enabled=False
                        status("Зупинено")
                elif enabled:
                    ok=await hass.async_add_executor_job(session.append,entity,stamp,state)
                    if ok and time.monotonic()-last_report>=15:
                        status("Запис")
                        last_report=time.monotonic()
            except OSError as exc:
                enabled=False
                _LOG.error("CSV: %s",exc)
                status("Помилка CSV")

    @callback
    def changed(event):
        entity=event.data["entity_id"]
        if entity!=CONTROL and not (entity.startswith("sensor.") and entity.endswith("atorch_vaw")):
            return
        state=event.data.get("new_state")
        if state is not None and (entity==CONTROL or state.state.startswith("S1BW,")):
            hass.async_create_task(process(entity,state.state,event.time_fired))

    unsub=hass.bus.async_listen(EVENT_STATE_CHANGED,changed)
    timer=async_track_time_interval(hass,update,timedelta(seconds=15))
    @callback
    def stop(event):
        unsub()
        timer()
    hass.bus.async_listen_once(EVENT_HOMEASSISTANT_STOP,stop)
    status("Зупинено")
    if hass.states.is_state(CONTROL,"on"):
        await process(CONTROL,"on",datetime.now(timezone.utc))
    await update()
    hass.http.register_view(upload_view(hass,root,update))
    return True
