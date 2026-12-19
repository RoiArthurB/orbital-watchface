import argparse
import base64
import json
import struct
import uuid
import datetime
import os
import sys
import time

import png
from libpebble2.exceptions import TimeoutError as PebbleTimeout
from libpebble2.protocol.logs import AppLogMessage, AppLogShippingControl
from libpebble2.services.appmessage import AppMessageService, ByteArray, Int8, Int16, Int32, Uint8, Uint16, Uint32
from pebble_tool.commands.install import ToolAppInstaller
from pebble_tool.commands.screenshot import ScreenshotCommand
from pebble_tool.sdk import sdk_manager

out = sys.argv[1]
jobs = [a.split("=") for a in sys.argv[2:]]

cmd = ScreenshotCommand()
cmd._verbosity = 0
args = argparse.Namespace(no_correction=True, scale=1, v=0)
cmd.pebble = cmd._connect_emulator("basalt", sdk_manager.get_current_sdk())
cmd.pebble.register_endpoint(AppLogMessage, lambda m: print("watch log:", m.filename, m.line_number, m.message))
cmd.pebble.send_packet(AppLogShippingControl(enable=True))

APP = uuid.UUID("93292f64-f96f-48ea-9a24-daff6e53c61a")
appmsg = AppMessageService(cmd.pebble)
seen = {"ack": 0, "nack": 0}
appmsg.register_handler("ack", lambda tid, u: seen.__setitem__("ack", seen["ack"] + 1))
appmsg.register_handler("nack", lambda tid, u: seen.__setitem__("nack", seen["nack"] + 1))
TYPES = {("int", 1): Int8, ("int", 2): Int16, ("int", 4): Int32, ("uint", 1): Uint8, ("uint", 2): Uint16, ("uint", 4): Uint32}


def sample(day):
    def at(h, m, d=0):
        return int((day + datetime.timedelta(days=d)).replace(hour=h, minute=m).timestamp())

    def ev(start, mins, cal, flags, title):
        t = title.encode()
        return struct.pack("<iHBBB", start, mins, cal, flags, len(t)) + t

    midnight = int(day.replace(hour=0, minute=0).timestamp())
    events = b"".join([
        ev(midnight, 1440, 1, 2, "Office closed"),
        ev(at(9, 30), 60, 0, 0, "Budget review - draft v3"),
        ev(at(11, 0), 30, 0, 1, "Weekly sync with the whole team about the roadmap"),
        ev(at(15, 0), 60, 1, 0, "Café break"),
        ev(at(9, 0, 1), 60, 1, 0, "Dentist"),
    ])
    cals = bytes([0xF8, 0, 4]) + b"WORK" + bytes([0xDF, 1, 5]) + b"PERSO"
    b64 = lambda b: base64.b64encode(b).decode()
    return [
        {"key": 10001, "type": "bytes", "length": len(cals), "value": b64(cals)},
        {"key": 10000, "type": "bytes", "length": len(events), "value": b64(events)},
        {"key": 10002, "type": "int", "length": 1, "value": 2},
        {"key": 10003, "type": "int", "length": 1, "value": 0},
        {"key": 10004, "type": "int", "length": 1, "value": 0},
        {"key": 10005, "type": "int", "length": 4, "value": 7000},
        {"key": 10006, "type": "int", "length": 2, "value": 365},
        {"key": 10007, "type": "int", "length": 2, "value": 1060},
    ]


def send(msg):
    d = {}
    for t in msg:
        if t["type"] == "bytes":
            d[t["key"]] = ByteArray(base64.b64decode(t["value"]))
        else:
            d[t["key"]] = TYPES[t["type"], t["length"]](int(t["value"]))
    before = seen["ack"]
    appmsg.send_message(APP, d)
    for _ in range(50):
        if seen["ack"] > before:
            print("watch acked message")
            return
        time.sleep(0.2)
    raise SystemExit("watch did not ack the message (nacks: %d)" % seen["nack"])


def lit(name, box):
    import png as _png
    w, h, rows, _ = _png.Reader(filename=os.path.join(out, name + ".png")).asRGBA8()
    x0, y0, x1, y1 = box
    n = 0
    for y, row in enumerate(rows):
        if y0 <= y < y1:
            n += sum(1 for x in range(x0, x1) if row[4 * x] > 200 and row[4 * x + 1] > 200 and row[4 * x + 2] > 200)
    return n


def grab(name):
    for attempt in range(6):
        try:
            image = cmd._grab_processed_image(args, show_progress=False)
            png.from_array(image, mode="RGBA;8").save(os.path.join(out, name + ".png"))
            print("saved", name)
            return
        except PebbleTimeout:
            print("screenshot timed out, retrying", name, attempt)
            time.sleep(5)
    raise SystemExit("watch stopped answering at " + name)


time.sleep(5)
grab("00-before-install")

installed = None
for job in jobs:
    pbw, hm, name = job[:3]
    h, m = (int(x) for x in hm.split(":"))
    target = datetime.datetime.now().replace(hour=h, minute=m, second=0, microsecond=0)
    cmd._set_time(cmd.pebble, target)
    if pbw != installed:
        ToolAppInstaller(cmd.pebble, pbw).install()
        installed = pbw
        time.sleep(4)
    cmd._set_time(cmd.pebble, target)
    time.sleep(2)
    if len(job) > 3:
        send(sample(target) if job[3] == "sample" else json.load(open(job[3])))
        time.sleep(2)
        grab(name)
        if lit(name, (9, 50, 137, 82)) < 40:
            raise SystemExit("no event title drawn after the message")
        print("event title drawn")
    else:
        grab(name)
