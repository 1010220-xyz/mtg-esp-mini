#!/usr/bin/env python3
"""Tests the 7" table display (table7/) on a PC: real games from
test/mini-host, read and drawn by the display's own code. The seats are
compared with the phone page's own LY(). Pictures: --keep DIR saves them.
Run test/build.sh first."""
import json
import os
import re
import subprocess
import sys
import tempfile
from urllib.parse import quote

HERE = os.path.dirname(os.path.abspath(__file__))


class Mini:
    def __init__(self):
        self.p = subprocess.Popen([os.path.join(HERE, "mini-host")], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def get(self, path):
        self.p.stdin.write((path + "\n").encode())
        self.p.stdin.flush()
        n = int(self.p.stdout.readline().split()[2])
        body = self.p.stdout.read(n).decode()
        self.p.stdout.read(1)
        return body

    def act(self, q):
        return self.get("/act?" + q)


class Table:
    def __init__(self):
        self.p = subprocess.Popen([os.path.join(HERE, "table-host")], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def cmd(self, line):
        self.p.stdin.write((line + "\n").encode())
        self.p.stdin.flush()
        r = self.p.stdout.readline().decode().strip()
        assert r, "table-host stopped at: " + line[:80]
        return r


keep = sys.argv[sys.argv.index("--keep") + 1] if "--keep" in sys.argv else None
tmp = keep or tempfile.mkdtemp()
m, t = Mini(), Table()


def draw(name):
    n, same = t.cmd("draw %s/%s.ppm" % (tmp, name)).split()
    assert same == "same", name + ": the panel missed an area that changed"
    return int(n)


def show(name, q=""):
    assert t.cmd("state " + m.get("/state" + q)) == "ok"
    return draw(name)


def shot(name):
    raw = open("%s/%s.ppm" % (tmp, name), "rb").read()
    return raw[raw.index(b"255\n") + 4:]


# seats: the same as the phone page, for every player count and table ends
page = open(os.path.join(HERE, "..", "mtg_esp_mini", "page.h")).read()
js = page[page.index("const L={1:"):page.index("const LMAX=10")]
js = ("let S;const LMAX=10;" + re.sub(r"/\*.*?\*/", "", js, flags=re.S) +
      "const o=[];for(let n=1;n<=10;n++)for(let v=0;v<6;v++){S={odd:v,even:v};o.push([n,v,LY(n)]);}console.log(JSON.stringify(o));")
want = json.loads(subprocess.check_output(["node", "-e", js]))
for n, v, rects in want:
    got = json.loads(t.cmd("layout %d %d %d" % (n, v, v)))
    assert got == rects, "seats differ from the phone page: %d players, table ends %d\n%s\n%s" % (n, v, got, rects)
print("ok  seats match the phone page (%d tables)" % len(want))

# bad answers are refused and never crash
good = m.get("/state")
for bad in ["", "{}", "[]", "<html>", '{"players":[]}', '{"players":[{"name":"A"}]}', "{" * 50, "[" * 5000]:
    assert t.cmd("state " + bad) == "bad", bad[:40]
for k in range(0, len(good) - 1, 7):
    assert t.cmd("state " + good[:k]) == "bad", k
assert t.cmd("state " + good.replace("{", '{"new":{"a":[1,"x",{"b":null}]},', 1)) == "ok"
print("ok  broken answers refused, unknown fields skipped")

# only what changed is sent
m.act("newgame=1&np=4&life=40")
t.cmd("join Wi-Fi MTG-Mini-1A2B, then http://192.168.4.1")
assert show("four") == 800 * 480
assert show("four") == 0
m.act("p=1&d=-7")
assert 0 < show("four") < 800 * 480 / 4
print("ok  only the changed seat is redrawn")

# every size draws, upright, facing and turned round
names = ["Ana", "Björn", "Christopher Lee", "Dee", "Élodie", "Finn", "Gus", "Hannah", "Iggy", "Jo"]
cm = ["Atraxa, Praetors' Voice", "Krenko, Mob Boss", "Tymna the Weaver", "Yuriko, the Tiger's Shadow", "Omnath, Locus of Creation"]
for n in range(1, 11):
    m.act("newgame=1&np=%d&life=40" % n)
    for i in range(n):
        m.act("p=%d&name=%s" % (i, quote(names[i])))
        m.act("p=%d&cmdr=%s" % (i, quote(cm[i % 5])))
        m.act("p=%d&d=%d" % (i, -3 * i))
    m.act("monarch=0")
    if n > 1:
        m.act("initiative=1")
        m.act("t=0&s=1&d=14")
        m.act("p=1&c=2&d=6")
        m.act("p=1&c=8&d=3")
        m.act("p=1&c=4&d=12")
    if n > 3:
        m.act("p=2&out=1")
    m.act("tracker=1")
    m.act("timer=start")
    m.get("/_tick?ms=754000")
    for v in ("0 0", "0 1", "1 1"):
        t.cmd("view " + v)
        assert show("n%d_%s" % (n, v.replace(" ", ""))) == 800 * 480
    # turned round is exactly the same picture, upside down
    a, b = shot("n%d_01" % n), shot("n%d_11" % n)
    assert b == b"".join(a[i:i + 3] for i in range(len(a) - 3, -1, -3)), n
t.cmd("view 0 1")
for v in range(6):
    m.act("opt=es&v=%d" % v)
    show("ends10_%d" % v)
print("ok  1 to 10 players, both text directions, picture turned round")

# extreme lives, results, the second game, the lost-connection note
for i, d in enumerate([999, -999]):
    for _ in range(80):
        m.act("p=%d&d=%d" % (i, 20 if d > 0 else -20))
m.act("p=3&result=3")
show("extreme")
m.act("two=1")
assert show("game_b", "?g=1") > 0
t.cmd("note Lost the game. Trying again...")
assert 0 < show("note", "?g=1") <= 800 * 44
t.cmd("page %s/page.ppm" % tmp)
t.cmd("note ")
assert show("back", "?g=1") == 800 * 480
print("ok  extreme lives, second game, lost connection, back from a page")
print("all table display tests passed")
