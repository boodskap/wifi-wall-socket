#!/usr/bin/env python3
"""Sets up a Shelly Gen3 relay module as our Wi-Fi switch. Needs Python 3.8 or later and nothing else.

    python3 tools/setup.py 192.168.1.50 --product bulb --name "Porch lamp"

It sets the limits, reads them back, loads the script and asks for a password.
Run it again at any time to change something: timers stay as they are.
"""
import argparse
import getpass
import hashlib
import json
import os
import re
import secrets
import sys
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
FIRMWARE = os.path.join(HERE, "..", "firmware")
SCRIPT_NAME = "wifi-switch"
CHUNK = 1024

# What differs between the products. start: what it does when the power comes (back).
# push_button: a push switch between L and the module's SW terminal, which switches on and off.
PRODUCTS = {
    "bulb": {"max_a": 2, "max_w": 460, "start": "on", "heat_c": 85, "push_button": False},
    "socket": {"max_a": 10, "max_w": 2300, "start": "off", "heat_c": 85, "push_button": True},
}


class SetupError(Exception):
    pass


def sha(text):
    return hashlib.sha256(text.encode()).hexdigest()


class Device:
    def __init__(self, host, password=None):
        self.host, self.password = host, password

    def _send(self, path, body, auth=None):
        headers = {"Content-Type": "application/json"}
        if auth:
            headers["Authorization"] = auth
        request = urllib.request.Request("http://%s%s" % (self.host, path), data=body, headers=headers)
        # Straight to the device, also where a proxy is set for the internet
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        with opener.open(request, timeout=10) as answer:
            return json.loads(answer.read().decode())

    def _answer(self, challenge, path):
        """HTTP digest with SHA-256, as RFC 7616 describes it."""
        f = {k: a or b for k, a, b in re.findall(r'(\w+)=(?:"([^"]*)"|([^\s,]+))', challenge)}
        cnonce, nc = secrets.token_hex(8), "00000001"
        ha1 = sha("admin:%s:%s" % (f["realm"], self.password))
        response = sha(":".join([ha1, f["nonce"], nc, cnonce, "auth", sha("POST:" + path)]))
        return ('Digest username="admin", realm="%s", nonce="%s", uri="%s", algorithm=SHA-256, qop=auth, '
                'nc=%s, cnonce="%s", response="%s"' % (f["realm"], f["nonce"], path, nc, cnonce, response))

    def rpc(self, method, params=None):
        path = "/rpc/" + method
        body = json.dumps(params or {}).encode()
        try:
            try:
                return self._send(path, body)
            except urllib.error.HTTPError as e:
                if e.code != 401:
                    raise
                if not self.password:
                    raise SetupError("The device has a password. Give it with --password-now.")
                return self._send(path, body, self._answer(e.headers.get("WWW-Authenticate", ""), path))
        except urllib.error.HTTPError as e:
            if e.code == 401:
                raise SetupError("The device refused the password.")
            raise SetupError("%s failed: %s" % (method, e.read().decode(errors="replace")))
        except (urllib.error.URLError, OSError) as e:
            raise SetupError("No answer from %s: %s" % (self.host, e))


def make_script(settings):
    """The script with these settings and the page in it, in plain ASCII, as the device wants it."""
    with open(os.path.join(FIRMWARE, "switch.shelly.js"), encoding="utf-8") as f:
        code = f.read()
    with open(os.path.join(FIRMWARE, "page.html"), encoding="utf-8") as f:
        page = f.read().strip()
    for name, value in (("S", settings), ("PAGE", page)):
        line = "let %s = %s;" % (name, json.dumps(value, ensure_ascii=True))
        code, n = re.subn(r"(?m)^let %s = .*;$" % name, lambda m: line, code)
        if n != 1:
            raise SetupError("The script has no line for " + name)
    # The remarks only cost memory on the device
    code = re.sub(r"(?m)^\s*//.*\n", "", code)
    code = re.sub(r"(?m)\s+// [^\"\n]*$", "", code)
    if any(ord(c) > 126 for c in code):
        raise SetupError("The script has letters that the device can't take")
    return code


def set_and_check(device, component, config, params=None):
    params = params or {}
    device.rpc(component + ".SetConfig", dict(params, config=config))
    now = device.rpc(component + ".GetConfig", params)

    def compare(want, have, where):
        for key, value in want.items():
            if isinstance(value, dict):
                compare(value, have.get(key) or {}, where + key + ".")
            elif have.get(key) != value:
                raise SetupError("%s%s is %r and not %r. The unit is NOT ready for use."
                                 % (where, key, have.get(key), value))

    compare(config, now, component + " ")


def load_script(device, code):
    scripts = device.rpc("Script.List").get("scripts", [])
    ids = [s["id"] for s in scripts if s["name"] == SCRIPT_NAME]
    if ids:
        number = ids[0]
        device.rpc("Script.Stop", {"id": number})
    else:
        number = device.rpc("Script.Create", {"name": SCRIPT_NAME})["id"]
    for at in range(0, len(code), CHUNK):
        device.rpc("Script.PutCode", {"id": number, "code": code[at:at + CHUNK], "append": at > 0})
    device.rpc("Script.SetConfig", {"id": number, "config": {"enable": True}})
    device.rpc("Script.Start", {"id": number})
    status = device.rpc("Script.GetStatus", {"id": number})
    if not status.get("running"):
        raise SetupError("The script does not run: %s" % (status.get("errors") or status))
    return number


def main(argv=None):
    p = argparse.ArgumentParser(description="Sets up a Shelly Gen3 relay module as a Wi-Fi switch")
    p.add_argument("host", help="the module's address in your home network, such as 192.168.1.50")
    p.add_argument("--product", choices=sorted(PRODUCTS), required=True)
    p.add_argument("--name", default="Wi-Fi switch")
    p.add_argument("--start", choices=["on", "off"], help="what it does when the power comes back")
    p.add_argument("--heat", type=int, help="switch off when the module is this hot inside, in degrees C (60 to 90)")
    p.add_argument("--auto-off-min", type=int, help="always switch off after so many minutes; 0 is never")
    p.add_argument("--tz", default="Asia/Kolkata", help="time zone, for the timers")
    p.add_argument("--lat", type=float, help="latitude, for timers at sunset and sunrise")
    p.add_argument("--lon", type=float)
    p.add_argument("--boodskap", default="", help="your Space's address for Things, which ends before /messages")
    p.add_argument("--password-now", action="store_true", help="the module already has a password: ask me for it")
    p.add_argument("--keep-access-point", action="store_true", help="leave the module's own open Wi-Fi on")
    p.add_argument("--no-password", action="store_true", help="for a table test only")
    a = p.parse_args(argv)
    kind = PRODUCTS[a.product]
    heat = kind["heat_c"] if a.heat is None else a.heat
    if not 60 <= heat <= 90:
        p.error("--heat has to be 60 to 90")
    if a.auto_off_min is not None and not 0 <= a.auto_off_min <= 1440:
        p.error("--auto-off-min has to be 0 to 1440")
    if (a.lat is None) != (a.lon is None):
        p.error("--lat and --lon belong together")
    if a.boodskap and not a.boodskap.startswith("https://"):
        p.error("--boodskap has to start with https://")

    password = os.environ.get("SWITCH_PASSWORD")
    if a.password_now and not password:
        password = getpass.getpass("The module's password: ")
    device = Device(a.host, password)
    info = device.rpc("Shelly.GetDeviceInfo")
    print("Found %s, model %s, firmware %s" % (info["id"], info.get("model"), info.get("ver")))
    if info.get("gen", 0) < 3:
        raise SetupError("This program is made for Shelly's Gen3 modules or later.")
    if "current_limit" not in device.rpc("Switch.GetConfig", {"id": 0}):
        raise SetupError("This module does not measure the current (you need a 1PM). It can't keep the limit.")

    # Off while the limits change
    device.rpc("Switch.Set", {"id": 0, "on": False})
    # The module takes "momentary" only when its input is of the type "button"
    if kind["push_button"]:
        set_and_check(device, "Input", {"type": "button"}, {"id": 0})
    config = {"in_mode": "momentary" if kind["push_button"] else "detached",
              "initial_state": a.start or kind["start"],
              "current_limit": kind["max_a"], "power_limit": kind["max_w"]}
    if a.auto_off_min is not None:
        config["auto_off"] = a.auto_off_min > 0
        if a.auto_off_min:
            config["auto_off_delay"] = a.auto_off_min * 60
    set_and_check(device, "Switch", config, {"id": 0})
    print("Limit %s A and %s W, %s when the power comes back" % (kind["max_a"], kind["max_w"], config["initial_state"]))

    place = {"tz": a.tz}
    if a.lat is not None:
        place.update(lat=a.lat, lon=a.lon)
    set_and_check(device, "Sys", {"device": {"name": a.name}, "location": place})

    token = ""
    if a.boodskap:
        token = os.environ.get("BOODSKAP_TOKEN") or getpass.getpass("The Thing's token from Boodskap: ")
    number = load_script(device, make_script({
        "name": a.name, "max_a": kind["max_a"], "heat_c": heat,
        "url": a.boodskap.rstrip("/"), "token": token, "every_s": 300}))
    print("The script runs")

    if not a.keep_access_point:
        if device.rpc("Wifi.GetStatus").get("sta_ip"):
            set_and_check(device, "Wifi", {"ap": {"enable": False}})
            print("The module's own open Wi-Fi is off")
        else:
            print("NOTE: it is not in your home's Wi-Fi yet, so its own open Wi-Fi stays on")

    if a.no_password:
        print("WARNING: no password was set. Anybody in your Wi-Fi can switch it.")
    elif not info.get("auth_en"):
        password = password or getpass.getpass("Choose a password for it (8 letters or more): ")
        if len(password) < 8:
            raise SetupError("That password is too short. Run it again: there is NO password yet.")
        device.rpc("Shelly.SetAuth", {"user": "admin", "realm": info["id"],
                                      "ha1": sha("admin:%s:%s" % (info["id"], password))})
        device.password = password
        device.rpc("Switch.GetStatus", {"id": 0})
        print("The password works. The user name is admin.")
    print("\nReady: http://%s/script/%d/ui" % (a.host, number))


if __name__ == "__main__":
    try:
        main()
    except SetupError as e:
        sys.exit("ERROR: %s" % e)
