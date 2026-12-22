#!/usr/bin/env python3
"""Tests the phone app's server (android/app/src/main/cpp/app_core.cpp)
on a PC: real network requests, saving, many phones at once, the join
codes (read back from a screenshot), the page in app mode, and joining a
game from the app (GameFinder.java, Relay.java, JoinCode.java).
Needs: pip install playwright opencv-python-headless, Chrome and Java (javac).
Usage: python3 test/test_app.py [--shots DIR]"""
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
CHROME = "/usr/bin/google-chrome"


class App:
    def __init__(self, d, port=8790):
        self.p = subprocess.Popen([os.path.join(HERE, "app-host"), d, str(port)], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, text=True)
        self.port = int(self.p.stdout.readline())
        self.url = "http://127.0.0.1:%d" % self.port

    def get(self, path):
        return urllib.request.urlopen(self.url + path, timeout=15).read().decode()

    def state(self, g=0):
        return json.loads(self.get("/state" + ("?g=1" if g else "")))

    def net(self, ssid, pw, ip):
        self.p.stdin.write("net %s|%s|%s\n" % (ssid, pw, ip))
        self.p.stdin.flush()
        assert self.p.stdout.readline() == "ok\n"

    def quit(self):
        self.p.stdin.write("quit\n")
        self.p.stdin.flush()
        assert self.p.wait(10) == 0, "app-host didn't stop cleanly"


def saving(d):
    a = App(d)
    a.get("/act?newgame=1&np=5&life=40")
    a.get("/act?p=1&name=" + urllib.parse.quote("Zoë"))
    a.get("/act?p=1&d=-7")
    a.get("/act?p=1&ck=0&cmdr=" + urllib.parse.quote("Atraxa, Praetors' Voice"))
    a.get("/act?two=1")
    a.get("/act?g=1&newgame=1&np=3&life=30")
    a.get("/act?g=1&p=2&d=-4")
    a.quit()
    a = App(d)
    s, b = a.state(), a.state(1)
    assert len(s["players"]) == 5 and s["players"][1]["life"] == 33 and s["players"][1]["name"] == "Zoë"
    assert len(b["players"]) == 3 and b["players"][2]["life"] == 26
    assert "Atraxa" in a.get("/lists")
    # killed without warning a moment after a tap: that tap is still there
    a.get("/act?p=1&d=-3")
    time.sleep(1.2)
    a.p.kill()
    a.p.wait()
    a = App(d)
    assert a.state()["players"][1]["life"] == 30
    a.quit()
    # damaged save files: starts a new game, doesn't crash
    for f in os.listdir(d):
        open(os.path.join(d, f), "wb").write(b"junk")
    a = App(d)
    assert len(a.state()["players"]) >= 1
    a.quit()


def busy(d):
    """12 phones tapping at once, some stuck or talking nonsense."""
    a = App(d)
    a.get("/act?newgame=1&np=4&life=40")
    stuck = []
    for data in (b"", b"GET /sta", b"\x00\xff\r\n\r\n", b"GET\r\n\r\n", b"POST / HTTP/1.1\r\n\r\n", b"GET /act?p=99&d=%zz% HTTP/1.1\r\n\r\n"):
        s = socket.create_connection(("127.0.0.1", a.port))
        s.sendall(data)
        stuck.append(s)
    bad = []

    def phone():
        try:
            for _ in range(20):
                a.get("/act?p=0&d=1")
                a.state()
            assert a.get("/").rstrip().endswith("</html>")
        except Exception as e:  # noqa: BLE001
            bad.append(e)
    t = [threading.Thread(target=phone) for _ in range(12)]
    [x.start() for x in t]
    [x.join() for x in t]
    assert not bad, bad
    assert a.state()["players"][0]["life"] == 40 + 240
    s = socket.create_connection(("127.0.0.1", a.port))
    s.sendall(b"GET /" + b"a" * 9000)
    assert b"400" in s.recv(100)
    try:
        a.get("/ota/check")
        raise AssertionError("/ota/check answered")
    except urllib.error.HTTPError as e:
        assert e.code == 404
    b = App(tempfile.mkdtemp(), a.port)        # port taken: the next one
    assert b.port == a.port + 1
    b.quit()
    a.quit()
    [x.close() for x in stuck]


def page(d, shots):
    import cv2
    from playwright.sync_api import sync_playwright
    a = App(d)
    errors = []
    with sync_playwright() as pw:
        b = pw.chromium.launch(executable_path=CHROME if os.path.exists(CHROME) else None)
        pg = b.new_page(viewport={"width": 390, "height": 844}, device_scale_factor=2)
        pg.on("pageerror", lambda e: errors.append(str(e)))

        def shot(name):
            f = os.path.join(shots or d, name + ".png")
            pg.screenshot(path=f, full_page=True)
            return f

        def codes(name):
            ok, text, _, _ = cv2.QRCodeDetector().detectAndDecodeMulti(cv2.imread(shot(name)))
            return sorted(text) if ok else []

        pg.goto(a.url + "/join")
        assert pg.locator("#nonet").count() == 1
        a.net("", "", "192.168.1.23")
        pg.wait_for_selector("#open", timeout=8000)             # refreshes by itself
        u = "http://192.168.1.23:%d/" % a.port
        assert codes("join-wifi") == [u], codes("join-wifi")
        a.net("AndroidShare_12;34", "pa:ss<w>1", "192.168.49.1")
        pg.goto(a.url + "/join")
        u = "http://192.168.49.1:%d/" % a.port
        got = codes("join-hotspot")
        assert got == sorted(["WIFI:T:WPA;S:AndroidShare_12\\;34;P:pa\\:ss<w>1;;", u]), got
        assert "pa:ss<w>1" in pg.inner_text("#wifi")

        pg.click("text=Back to the game")
        pg.wait_for_selector("#tbl .t")
        assert pg.inner_text("#wl") == "Join"
        pg.wait_for_timeout(500)
        shot("table")
        pg.click("nav button[data-t=setup]")
        pg.wait_for_selector("text=Host phone")
        pg.wait_for_timeout(1500)
        t = pg.inner_text("body")
        for w in ("Firmware", "Chip", "memory", "Wi-Fi settings", "Restart the device"):
            assert w not in t, "board-only text in the app: " + w
        shot("setup")
        # the host's own screen has Stop hosting; players' phones don't
        assert "Stop hosting" not in t
        hp = b.new_context(viewport={"width": 873, "height": 388}, device_scale_factor=2, user_agent="Test MTGESPHost").new_page()
        a.get("/act?newgame=1&np=8&life=40")
        hp.goto(a.url + "/")
        hp.wait_for_selector("#tbl .t")
        assert hp.get_attribute("text=Stop hosting", "href") == "mtgesp://stop"
        assert not hp.locator("#fs").is_visible() and pg.locator("#fs").is_visible()     # the app's own screen has no address bar
        assert pg.request.get(a.url + "/icon.png").body()[:4] == b"\x89PNG"
        hp.evaluate("for(let k=0;k<7;k++)act('p=1&d=-1');act('p=6&d=1');act('p=6&d=1')")
        hp.wait_for_timeout(700)
        hp.screenshot(path=os.path.join(shots or d, "host-landscape.png"))
        hp.set_viewport_size({"width": 411, "height": 860})
        hp.evaluate("for(let k=0;k<12;k++)act('p=1&d=-1')")
        hp.wait_for_timeout(1300)
        hp.screenshot(path=os.path.join(shots or d, "host-portrait.png"))
        pg.click("text=Show join codes")
        pg.wait_for_selector("#open")
        # Android's back button, with the app's own script: join codes -> table
        import re
        src = open(os.path.join(HERE, "../android/app/src/main/java/xyz/mtgesp/mini/MainActivity.java")).read()
        js = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', re.search(r"BACK = (.*?);\n", src, re.S).group(1)))
        assert pg.evaluate(js) == 1
        pg.wait_for_selector("#tbl .t")
        assert pg.locator("#tbl").is_visible()
        assert pg.evaluate(js) == 0
        b.close()
    a.quit()
    assert not errors, errors


def zxing_jar():
    """the code reader the app uses, the version in build.gradle (ZXING_JAR: a copy you already have)"""
    import re
    if os.environ.get("ZXING_JAR"):
        return os.environ["ZXING_JAR"]
    v = re.search(r"com\.google\.zxing:core:([\d.]+)", open(os.path.join(HERE, "../android/app/build.gradle")).read()).group(1)
    f = os.path.join(HERE, "zxing-core-%s.jar" % v)
    if not os.path.exists(f):
        data = urllib.request.urlopen("https://repo1.maven.org/maven2/com/google/zxing/core/%s/core-%s.jar" % (v, v), timeout=60).read()
        open(f + ".tmp", "wb").write(data)
        os.replace(f + ".tmp", f)
    return f


def join(d, shots):
    """the app as a player: finds a game, and plays it through the relay"""
    from playwright.sync_api import sync_playwright
    src = os.path.join(HERE, "../android/app/src/main/java/xyz/mtgesp/mini")
    out = os.path.join(d, "java")
    zxing = zxing_jar()
    subprocess.run(["javac", "-Xlint:all", "-Werror", "--release", "17", "-cp", zxing, "-d", out, os.path.join(src, "GameFinder.java"),
                    os.path.join(src, "Relay.java"), os.path.join(src, "JoinCode.java"), os.path.join(HERE, "JoinHost.java")], check=True, stderr=subprocess.PIPE)
    java = ["java", "-cp", out + os.pathsep + zxing, "xyz.mtgesp.mini.JoinHost"]

    def run(*a):
        return subprocess.run(java + list(a), stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, timeout=60).stdout.strip()

    for text, want in (("192.168.4.1", "[192.168.4.1, ]"), (" http://192.168.1.20:8080/join ", "[192.168.1.20, 8080]"),
                       ("magic.local", "[magic.local, ]"), ("http://magic-2.local/", "[magic-2.local, ]"),
                       ("", "null"), ("not an address", "null"), ("1.2.3.4:99999", "null"), ("https://x.y", "null")):
        assert run("typed", text) == want, (text, run("typed", text))

    for text, want in (("WIFI:T:WPA;S:AndroidShare_12\\;34;P:pa\\:ss<w>1;;", "wifi AndroidShare_12;34 pa:ss<w>1"),
                       ("WIFI:S:MTG-Mini-AB12;T:WPA;P:mini1234;H:false;;", "wifi MTG-Mini-AB12 mini1234"), ("WIFI:T:nopass;S:Open;;", "wifi Open"),
                       ("WIFI:T:WPA;P:S:x;;", "none"), ("http://192.168.49.1:8080/", "address [192.168.49.1, 8080]"),
                       ("https://example.com/", "none"), ("hello", "none"), ("WIFI:", "none")):
        assert run("code", text) == want, (text, run("code", text))
    # the host's codes, as a camera might see them: both, each one, turned, tilted, blurred, small
    import cv2
    import numpy as np
    os.makedirs(os.path.join(d, "codes"))
    a = App(os.path.join(d, "codes"), 8794)
    a.net("AndroidShare_12;34", "pa:ss<w>1", "192.168.49.1")
    with sync_playwright() as pw:
        b = pw.chromium.launch(executable_path=CHROME if os.path.exists(CHROME) else None)
        pg = b.new_page(viewport={"width": 390, "height": 844}, device_scale_factor=2)
        pg.goto(a.url + "/join")
        for name in ("both", "wifi", "open"):
            f = os.path.join(d, name + ".png")
            pg.screenshot(path=f, full_page=True) if name == "both" else pg.locator("#" + name).screenshot(path=f)
        b.close()
    addr = "address [192.168.49.1, %d]" % a.port
    a.quit()

    def seen(im):
        f = os.path.join(d, "grey")
        im.tofile(f)
        return run("read", f, str(im.shape[1]), str(im.shape[0]))
    for name, want in (("both", "wifi AndroidShare_12;34 pa:ss<w>1"), ("wifi", "wifi AndroidShare_12;34 pa:ss<w>1"), ("open", addr)):
        im = cv2.imread(os.path.join(d, name + ".png"), cv2.IMREAD_GRAYSCALE)
        assert seen(im) == want, name
        assert seen(np.ascontiguousarray(np.rot90(im))) == want, name + " turned"
    h, w = im.shape
    view = np.full((720, 1280), 90, np.uint8)
    k = cv2.getPerspectiveTransform(np.float32([[0, 0], [w, 0], [w, h], [0, h]]), np.float32([[420, 120], [830, 170], [800, 620], [400, 560]]))
    view = cv2.warpPerspective(im, k, (1280, 720), dst=view, borderMode=cv2.BORDER_TRANSPARENT)
    view = cv2.GaussianBlur(view, (5, 5), 0)
    assert seen(np.ascontiguousarray(view)) == addr, "tilted and blurred"
    assert seen(np.full((720, 1280), 90, np.uint8)) == "none"

    a = App(d, 8080)
    if a.port != 8080:
        a.quit()
        raise AssertionError("port 8080 is in use")
    a.get("/act?newgame=1&np=5&life=40")
    assert run("find", "127.0.0.1", "127.0.0.1", "192.0.2.1") == "Hosted by a phone | 5 players \u00b7 127.0.0.1:8080"
    # the board's kind of answer, and something else on the network
    brd = subprocess.Popen([sys.executable, os.path.join(HERE, "serve.py"), "8791"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    web = subprocess.Popen([sys.executable, "-m", "http.server", "8792", "-d", d, "--bind", "127.0.0.1"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1.5)
    try:
        assert run("probe", "127.0.0.1", "8791") == "Board: mtg-mini-test | 4 players \u00b7 127.0.0.1:8791"
        assert run("probe", "127.0.0.1", "8792") == "none" and run("probe", "127.0.0.1", "8793") == "none"
    finally:
        brd.kill()
        web.kill()

    r = subprocess.Popen(java + ["relay", "127.0.0.1", "8080"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    port = int(r.stdout.readline())
    assert 20000 <= port < 30010
    url = "http://127.0.0.1:%d" % port
    # spare connections that never ask anything don't hold up the game
    spare = [socket.create_connection(("127.0.0.1", port)) for _ in range(8)]
    # many requests at once
    bad = []

    def many():
        for _ in range(25):
            try:
                json.loads(urllib.request.urlopen(url + "/state", timeout=15).read())
            except Exception as e:     # noqa: BLE001
                bad.append(e)
    ts = [threading.Thread(target=many) for _ in range(8)]
    [t.start() for t in ts]
    [t.join() for t in ts]
    assert not bad, bad[:3]
    errors = []
    with sync_playwright() as pw:
        b = pw.chromium.launch(executable_path=CHROME if os.path.exists(CHROME) else None)
        pg = b.new_context(viewport={"width": 390, "height": 844}, user_agent="Test MTGESPJoin").new_page()
        pg.on("pageerror", lambda e: errors.append(str(e)))
        pg.goto(url + "/")
        pg.wait_for_selector("#tbl .t")
        assert pg.get_attribute("text=Leave", "href") == "mtgesp://leave"
        assert not pg.locator("#fs").is_visible() and "Stop hosting" not in pg.inner_text("body")
        life = a.state()["players"][0]["life"]
        pg.evaluate("act('p=0&d=-3')")
        pg.wait_for_timeout(700)
        assert a.state()["players"][0]["life"] == life - 3
        if shots:
            pg.screenshot(path=os.path.join(shots, "joined.png"))
        # the host goes away, then comes back
        a.quit()
        assert r.stdout.readline() == "lost true\n"
        a = App(d, 8080)
        assert a.port == 8080
        assert r.stdout.readline() == "lost false\n"
        pg.evaluate("act('p=0&d=-1')")
        pg.wait_for_timeout(1500)
        assert a.state()["players"][0]["life"] == life - 4
        b.close()
    [s.close() for s in spare]
    r.stdin.close()
    assert r.wait(10) == 0
    a.quit()
    assert not errors, errors


if __name__ == "__main__":
    shots = sys.argv[sys.argv.index("--shots") + 1] if "--shots" in sys.argv else None
    if shots:
        os.makedirs(shots, exist_ok=True)
    for name, f in (("saving", saving), ("busy", busy), ("page", lambda d: page(d, shots)), ("join", lambda d: join(d, shots))):
        d = tempfile.mkdtemp()
        f(d)
        shutil.rmtree(d)
        print("ok   ", name)
