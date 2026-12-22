#!/usr/bin/env python3
"""Game rule tests: runs test/mini-host (the real game code) and checks
the answers. Run test/build.sh first. Usage: python3 test/test_game.py"""
import json
import os
import subprocess
import sys
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))


class Host:
    def __init__(self):
        self.p = subprocess.Popen([os.path.join(HERE, "mini-host")], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE)

    def get(self, path):
        self.p.stdin.write((path + "\n").encode())
        self.p.stdin.flush()
        head = self.p.stdout.readline().decode().split()
        body = self.p.stdout.read(int(head[2])).decode()
        self.p.stdout.read(1)
        return int(head[0]), body

    def act(self, q):
        code, body = self.get("/act?" + q)
        assert code == 200, (q, code)
        return body

    def text(self, q):
        return json.loads(self.act(q))["text"]

    def state(self):
        return json.loads(self.get("/state")[1])

    def j(self, path):
        return json.loads(self.get(path)[1])

    def tick(self, ms):
        self.get("/_tick?ms=%d" % ms)

    def close(self):
        self.p.stdin.close()
        self.p.wait()
        assert self.p.returncode == 0, "test host crashed (see sanitizer output above)"


tests = []


def test(f):
    tests.append(f)
    return f


def lives(h):
    return [p["life"] for p in h.state()["players"]]


@test
def life_and_undo(h):
    h.act("p=0&d=-3")
    h.tick(500)                         # separate taps (same moment = one change)
    h.act("p=1&d=5")
    assert lives(h) == [37, 45, 40, 40]
    h.act("undo=1")
    assert lives(h) == [37, 40, 40, 40]
    h.act("p=0&d=-30")      # out of range: ignored
    assert lives(h)[0] == 37


@test
def group_change_and_teams(h):
    h.act("p=1&team=1")
    h.act("p=2&team=1")
    h.act("grp=0&p=1&d=-2")             # opponents of seat 1: not 1, not teammate 2
    assert lives(h) == [38, 40, 40, 38]
    h.act("grp=1&p=1&d=-1")             # everyone but me
    assert lives(h) == [37, 40, 39, 37]
    h.tick(500)
    h.act("grp=2&p=1&d=1")              # everyone
    assert lives(h) == [38, 41, 40, 38]
    h.act("undo=1")                     # a group change undoes as one
    assert lives(h) == [37, 40, 39, 37]


@test
def commander_damage_knocks_out_and_bring_back(h):
    h.act("monarch=2")
    for _ in range(3):
        h.act("t=2&s=0&pt=0&d=7")
    s = h.state()
    assert s["players"][2]["life"] == 19 and s["players"][2]["cmd"][0] == [21, 0]
    assert s["players"][2]["out"] and s["monarch"] == 0
    h.act("p=2&out=0")                  # bring back = undo the last hit
    s = h.state()
    assert not s["players"][2]["out"] and s["players"][2]["life"] == 26
    assert s["players"][2]["cmd"][0] == [14, 0]
    h.act("p=2&d=-5")                   # life changes work again
    assert lives(h)[2] == 21


@test
def partner_damage(h):
    h.act("t=1&s=0&pt=1&d=5")           # no partner yet: ignored
    assert h.state()["players"][1]["cmd"][0] == [0, 0]
    h.act("partner=0&on=1")
    h.act("t=1&s=0&pt=1&d=5")
    assert h.state()["players"][1]["cmd"][0] == [0, 5]
    h.act("partner=0&on=0")             # partner off: its damage goes
    assert h.state()["players"][1]["cmd"][0] == [0, 0]


@test
def poison_and_counters(h):
    for _ in range(10):
        h.act("p=3&c=2&d=1")
    assert h.state()["players"][3]["out"]
    h.act("p=3&out=0")
    p = h.state()["players"][3]
    assert not p["out"] and p["c"][2] == 9
    h.act("p=0&c=7&d=1")
    h.act("p=0&c=7&d=1")                # City's Blessing stays 1
    h.act("p=0&c=0&d=-1")               # never below 0
    assert h.state()["players"][0]["c"][7] == 1 and h.state()["players"][0]["c"][0] == 0


@test
def zero_life_and_option(h):
    h.act("p=0&d=-20")
    h.act("p=0&d=-20")
    assert h.state()["players"][0]["out"]
    h.act("p=0&d=5")                    # out: ignored
    assert lives(h)[0] == 0
    h.act("newgame=1")
    h.act("opt=ae&v=0")
    h.act("p=0&d=-20")
    h.act("p=0&d=-20")
    s = h.state()
    assert s["ae"] == 0 and not s["players"][0]["out"] and s["players"][0]["life"] == 0


@test
def results_and_stats(h):
    h.act("p=0&name=Alice")
    h.act("p=1&name=Bob")
    h.act("p=2&result=2")               # scooped: out
    assert h.state()["players"][2]["out"]
    h.act("p=0&result=3")               # Alice won: others without a result lose
    r = [p["r"] for p in h.state()["players"]]
    assert r == [3, 1, 2, 1], r
    h.act("p=1&result=3")               # Bob won instead
    r = [p["r"] for p in h.state()["players"]]
    assert r == [1, 3, 2, 1], r
    stats = {s[0]: s[1:] for s in h.j("/lists")["stats"]}
    assert stats["Bob"] == [1, 0, 0] and stats["Alice"] == [0, 1, 0], stats
    h.act("p=2&result=0")               # clearing a result brings the seat back
    assert not h.state()["players"][2]["out"]


@test
def stats_reset(h):
    h.act("p=0&name=Alice")
    h.act("p=1&name=Bob")
    h.act("p=0&result=3")
    assert len(h.j("/lists")["stats"]) == 4         # Alice, Bob, P3, P4
    assert h.text("statsreset=1") == "ok"
    assert h.j("/lists")["stats"] == []
    assert h.get("/_reboot")[1] == "ok"     # stays reset after a restart
    assert h.j("/lists")["stats"] == []
    h.act("p=0&result=0")               # clearing an old result takes nothing off
    assert h.j("/lists")["stats"] == []
    h.act("p=1&result=3")               # new results count as usual
    stats = {s[0]: s[1:] for s in h.j("/lists")["stats"]}
    assert stats["Bob"] == [1, 0, 0] and stats["Alice"] == [0, 1, 0], stats
    s = h.state()
    assert s["players"][0]["name"] == "Alice" and s["players"][1]["r"] == 3


@test
def saved_names_forget(h):
    for i, n in enumerate(["Ann", "Ben", "Cat"]):
        h.act("p=%d&name=%s" % (i, n))
    h.act("p=0&color=4")                # Ann's colour is remembered on her name
    assert h.j("/lists")["names"] == ["Cat", "Ben", "Ann"]
    assert h.text("delname=Ben") == "ok"
    assert h.j("/lists")["names"] == ["Cat", "Ann"]
    assert h.text("delname=Nobody") == "no"
    h.act("p=3&name=Ann")               # Ann's colour stayed with her name after the delete
    assert h.state()["players"][3]["ci"] == 4
    assert h.text("namesclear=1") == "ok"
    assert h.j("/lists")["names"] == []
    assert h.get("/_reboot")[1] == "ok"
    assert h.j("/lists")["names"] == []
    assert [p["name"] for p in h.state()["players"]][:3] == ["Ann", "Ben", "Cat"]   # seats keep theirs
    h.act("p=1&name=" + urllib.parse.quote("Dee Dee"))
    assert h.j("/lists")["names"] == ["Dee Dee"]
    h.act("p=2&name=Ann")               # cleared: no colour comes back with the name
    assert h.state()["players"][2]["ci"] != 4
    assert h.j("/lists")["names"] == ["Ann", "Dee Dee"]   # sitting down saves the name again
    assert h.text("delname=" + urllib.parse.quote("Dee Dee")) == "ok" and h.j("/lists")["names"] == ["Ann"]


@test
def saved_name_rename(h):
    h.act("p=0&name=Jon")
    h.act("p=0&color=4")                # Jon is Red
    h.act("p=1&name=Bob")
    h.act("p=0&result=3")               # Jon won (stats: Jon 1 win, Bob 1 out)
    h.act("p=2&cmdr=Atraxa")
    assert h.text("renname=Jon&to=John") == "ok"
    assert h.j("/lists")["names"] == ["Bob", "John"]
    s = h.state()
    assert s["players"][0]["name"] == "John" and s["players"][0]["ci"] == 4
    stats = {x[0]: x[1:] for x in h.j("/lists")["stats"]}
    assert stats["John"] == [1, 0, 0] and "Jon" not in stats, stats
    h.act("p=0&result=0")               # the seat's result moved with the name: clearing takes it off John
    stats = {x[0]: x[1:] for x in h.j("/lists")["stats"]}
    assert stats["John"] == [0, 0, 0], stats
    h.act("p=0&result=3")
    # a typo merged back: "Bobby" gets 2 outs as its own name, then Bobby -> Bob
    h.act("p=3&name=Bobby")
    h.act("p=3&result=1")
    assert {x[0]: x[1:] for x in h.j("/lists")["stats"]}["Bobby"] == [0, 1, 0]
    assert h.text("renname=Bobby&to=Bob") == "ok"
    names = h.j("/lists")["names"]
    assert names.count("Bob") == 1 and "Bobby" not in names, names
    stats = {x[0]: x[1:] for x in h.j("/lists")["stats"]}
    assert stats["Bob"] == [0, 2, 0] and "Bobby" not in stats, stats
    assert [p["name"] for p in h.state()["players"]][:4] == ["John", "Bob", "P3", "Bob"]
    # only capitals change: one entry, stats kept
    assert h.text("renname=Bob&to=BOB") == "ok"
    assert {x[0]: x[1:] for x in h.j("/lists")["stats"]}["BOB"] == [0, 2, 0]
    # refused: unknown name, empty, an empty-seat name
    assert h.text("renname=Nobody&to=X") == "no"
    assert h.text("renname=John&to=") == "no"
    assert h.text("renname=John&to=P3") == "no"
    assert h.get("/_reboot")[1] == "ok"
    assert "John" in h.j("/lists")["names"] and h.state()["players"][0]["name"] == "John"


@test
def team_win(h):
    h.act("p=0&team=1")
    h.act("p=1&team=1")
    h.act("p=0&result=3")
    r = [p["r"] for p in h.state()["players"]]
    assert r == [3, 3, 1, 1], r


@test
def names_and_colours(h):
    h.act("p=0&name=" + urllib.parse.quote("Zoë the Great Planeswalker"))
    name = h.state()["players"][0]["name"]
    assert name == "Zoë the Great", name           # 15 bytes, letter kept whole
    h.act("p=0&color=4")                           # Red, remembered on the name
    h.act("p=1&name=" + urllib.parse.quote("Zoë the Great"))
    s = h.state()
    assert s["players"][1]["ci"] == 4 and s["players"][1]["color"] == "#FF5252"
    assert h.j("/lists")["names"][0] == "Zoë the Great"
    h.act("p=2&color=-2")                          # life colour
    assert h.state()["players"][2]["lc"] == 1
    assert h.text("p=3&newcolor=200&shade=0") == "ok"
    pal = h.j("/lists")["pal"]
    assert len(pal) == 19 and pal[18][2] == 1
    assert h.state()["players"][3]["ci"] == 18
    assert h.text("delcolor=18") == "ok"
    p3 = h.state()["players"][3]
    assert p3["ci"] == -1 and p3["color"] == "#FFEA61"   # back to the seat colour
    for k in range(8):
        assert h.text("p=3&newcolor=%d&shade=1" % (k * 30)) == "ok"
    assert h.text("p=3&newcolor=300&shade=2") == "full"


@test
def turn_tracker(h):
    h.act("tracker=1")
    s = h.state()
    assert s["tracker"] and s["active"] == 0 and s["turn"] == 1
    h.tick(5000)
    h.act("pass=1")
    h.tick(3000)
    s = h.state()
    assert s["active"] == 1 and s["turn"] == 1 and s["players"][0]["t"] == 5000
    assert s["this_ms"] == 3000 and s["game_ms"] == 8000
    h.act("p=2&out=1")
    h.act("pass=1")                     # skips the seat that is out
    assert h.state()["active"] == 3
    h.act("pass=1")                     # back round to seat 0: round 2
    s = h.state()
    assert s["active"] == 0 and s["turn"] == 2
    h.act("timer=undo")
    s = h.state()
    assert s["active"] == 3 and s["turn"] == 1
    h.act("timer=pause")
    h.tick(10000)
    s = h.state()
    assert s["paused"] and s["game_ms"] == 8000
    h.act("timer=pause")
    h.tick(1000)
    assert h.state()["game_ms"] == 9000
    h.act("timer=round")
    s = h.state()
    assert s["turn"] == 2 and s["active"] == 0
    h.act("timer=stop")
    assert h.state()["turn"] == 0


@test
def timer_without_tracker(h):
    h.act("timer=start")
    h.tick(2000)
    s = h.state()
    assert s["turn"] == 1 and s["active"] == -1 and s["game_ms"] == 2000
    h.act("pass=1")
    assert h.state()["turn"] == 2


@test
def random_first_and_new_game(h):
    t = h.text("first=1")
    s = h.state()
    assert t.endswith("goes first") and s["tracker"] and s["players"][s["active"]]["name"] in t
    h.act("p=0&d=-5")
    h.act("p=0&name=Kim")
    h.act("newgame=1&np=6&track=6&life=30")
    s = h.state()
    assert s["np"] == 6 and len(s["players"]) == 6 and lives(h) == [30] * 6
    assert s["players"][0]["name"] == "Kim"           # names stay
    assert h.j("/chart")["ev"] == []


@test
def shuffle_keeps_life_with_seat(h):
    for i, n in enumerate(["A", "B", "C", "D"]):
        h.act("p=%d&name=%s" % (i, n))
    h.act("p=0&d=-10")
    h.text("shuffle=1")
    s = h.state()
    assert sorted(p["name"] for p in s["players"]) == ["A", "B", "C", "D"]
    assert s["players"][0]["life"] == 30


@test
def moving_seats_takes_everything(h):
    for i, n in enumerate(["A", "B", "C", "D"]):
        h.act("p=%d&name=%s" % (i, n))
    h.act("tracker=1")                  # seat 0's turn
    h.act("pass=1")                     # B's turn (seat 1)
    h.act("p=1&team=2")
    h.act("p=1&color=5")
    h.act("partner=1&on=1")
    h.act("p=1&c=2&d=3")                # B: 3 poison
    h.act("t=2&s=1&pt=0&d=7")           # B hits C for 7
    h.act("t=3&s=1&pt=1&d=4")           # B's partner hits D for 4
    h.act("t=1&s=0&pt=0&d=6")           # A hits B for 6
    h.act("monarch=1")                  # (after the hits: damage takes the monarch)
    h.act("initiative=3")
    h.tick(2000)
    h.act("p=1&d=-5")                   # B loses 5 (the last change)
    h.tick(1000)
    before = h.state()
    ev_before = h.j("/chart")["ev"]
    h.act("swap=1&with=3")              # B and D swap seats
    after = h.state()
    m = {0: 0, 1: 3, 2: 2, 3: 1}
    P0, P1 = before["players"], after["players"]
    for i in range(4):
        for k in ("name", "life", "c", "pt", "tm", "team", "color", "out", "r", "ci", "lc", "t", "uc", "ud", "up"):
            assert P1[m[i]][k] == P0[i][k], (i, k, P0[i][k], P1[m[i]][k])
        for s_ in range(4):                 # damage s_ dealt to i, both renumbered
            assert P1[m[i]]["cmd"][m[s_]] == P0[i]["cmd"][s_], (i, s_)
    assert P1[3]["name"] == "B" and P1[3]["life"] == 29 and P1[2]["cmd"][3] == [7, 0]
    assert P1[1]["cmd"][3] == [0, 4]   # D (now seat 1) took B's partner damage
    assert after["monarch"] == 3 and after["initiative"] == 1
    assert after["active"] == 3 and P1[3]["name"] == "B"   # still B's turn
    ev_after = h.j("/chart")["ev"]
    assert ev_after == [[m[e[0]]] + e[1:] for e in ev_before], (ev_before, ev_after)
    h.act("undo=1")                     # undo B's -5: it finds B in the new seat
    assert lives(h)[3] == 34 and lives(h)[1] == P0[3]["life"]
    h.act("pass=1")                     # turn order is by seat now: seat 3 -> 0
    assert h.state()["active"] == 0


@test
def moving_to_an_empty_seat(h):
    s0 = h.state()["players"]
    h.act("p=0&name=Ann")
    h.act("p=0&d=-7")
    h.act("swap=0&with=2")              # seats 2 is empty (P3)
    P = h.state()["players"]
    assert P[2]["name"] == "Ann" and P[2]["life"] == 33
    assert P[0]["name"] == "P1" and P[0]["color"] == s0[0]["color"]   # an empty seat keeps its own number and colour
    assert P[2]["color"] == s0[0]["color"]                          # Ann keeps hers
    h.act("swap=0&with=0")              # same seat, out of range: nothing
    h.act("swap=0&with=9")
    assert [p["name"] for p in h.state()["players"]] == ["P1", "P2", "Ann", "P4"]


@test
def moving_seats_keeps_bring_back(h):
    for _ in range(3):
        h.act("t=2&s=1&pt=0&d=7")       # seat 1 knocks seat 2 out with commander damage
    assert h.state()["players"][2]["out"]
    h.act("swap=1&with=3")              # the attacker moves to seat 3
    h.act("p=2&out=0")                  # bring back undoes the last hit, from seat 3 now
    P = h.state()["players"]
    assert not P[2]["out"] and P[2]["life"] == 26 and P[2]["cmd"][3] == [14, 0] and P[2]["cmd"][1] == [0, 0]


@test
def chart_events(h):
    h.act("p=0&d=-3")
    h.tick(1000)
    h.act("t=1&s=0&pt=0&d=4")
    h.act("p=2&c=2&d=1")                # counters are not on the chart
    ev = h.j("/chart")["ev"]
    assert ev == [[1, -4, 0], [0, -3, 1000]], ev


@test
def reboot_keeps_everything(h):
    h.act("p=0&name=Rae")
    h.act("p=0&d=-7")
    h.act("tracker=1")
    h.tick(4000)
    h.act("p=1&team=2")
    assert h.get("/_reboot")[1] == "ok"
    s = h.state()
    assert s["players"][0]["name"] == "Rae" and s["players"][0]["life"] == 33
    assert s["players"][1]["tm"] == 2 and s["tracker"]
    assert s["this_ms"] == 4000 and s["game_ms"] == 4000
    h.tick(1000)
    assert h.state()["game_ms"] == 5000
    assert h.j("/chart")["ev"] == [[0, -7, 5000]]
    h.act("undo=1")                     # undo still works after a restart
    assert lives(h)[0] == 40


@test
def dice_and_picks(h):
    t = h.text("dice=3&sides=6")
    assert t.startswith("3d6: ") and " = " in t
    assert h.text("coin=1") in ("Heads", "Tails")
    h.act("p=0&team=1")
    h.act("p=1&team=1")
    for _ in range(20):                 # opponents of seat 0: never seat 0 or 1
        assert h.text("pick=2&me=0") in ("Random player: P3", "Random player: P4")


@test
def planechase(h):
    pc = h.j("/plane")
    assert len(pc["cards"]) == 1 and not pc["cards"][0]["phen"]
    h.get("/act?plane=ctr")
    h.get("/act?plane=ctr")
    assert h.j("/plane")["ctr"] == 2
    h.get("/act?plane=roll")
    assert h.j("/plane")["cost"] == 1
    # walk until the Interplanar Tunnel turns up, then pick from it
    for _ in range(200):
        pc = h.j("/plane")
        if pc["cards"] and pc["cards"][0]["name"] == "Interplanar Tunnel":
            break
        h.get("/act?plane=walk")
    else:
        raise AssertionError("never reached the tunnel")
    h.get("/act?plane=walk")
    pc = h.j("/plane")
    assert len(pc["tunnel"]) == 5, pc
    pick = pc["tunnel"][2]
    h.get("/act?plane=pick&c=%d" % pick[0])
    pc = h.j("/plane")
    assert pc["tunnel"] == [] and pc["cards"][0]["name"] == pick[1], pc
    h.get("/act?plane=new")
    assert h.j("/plane")["status"] == "New planar deck"
    # a real die: the tapped face happens, and the cost goes up like a roll in the app
    h.get("/act?plane=cost0")
    name = h.j("/plane")["cards"][0]["name"]
    h.get("/act?plane=die&c=0")
    pc = h.j("/plane")
    assert pc["cost"] == 1 and pc["status"] == "Blank" and pc["cards"][0]["name"] == name
    h.get("/act?plane=die&c=1")
    pc = h.j("/plane")
    assert pc["cost"] == 2 and pc["status"].startswith("CHAOS!") and name in [c["name"] for c in pc["cards"]]
    for bad in ("die", "die&c=3", "die&c=-1"):
        h.get("/act?plane=" + bad)
    assert h.j("/plane")["cost"] == 2
    h.get("/act?plane=die&c=2")
    pc = h.j("/plane")
    assert pc["cost"] == 3 and name not in [c["name"] for c in pc["cards"]]
    while not pc["cards"][0]["phen"]:              # no roll during a phenomenon
        h.get("/act?plane=walk")
        pc = h.j("/plane")
    h.get("/act?plane=die&c=2")
    assert h.j("/plane")["cost"] == pc["cost"] and h.j("/plane")["cards"] == pc["cards"]
    h.get("/act?plane=new")
    for _ in range(300):                # lots of rolls and walks: nothing breaks
        h.get("/act?plane=roll")
        h.get("/act?plane=walk")
        h.get("/act?plane=bottom")


@test
def one_player_never_out(h):
    h.act("newgame=1&np=1&life=20")
    h.act("p=0&d=-20")
    s = h.state()
    assert s["players"][0]["life"] == 0 and not s["players"][0]["out"]
    h.act("p=0&out=1")
    assert not h.state()["players"][0]["out"]


@test
def json_is_valid_everywhere(h):
    h.act("p=0&name=" + urllib.parse.quote('Q"uo\\te<b>'))
    for path in ["/state", "/chart", "/lists", "/plane", "/settings"]:
        json.loads(h.get(path)[1])
    assert h.state()["players"][0]["name"] == 'Q"uo\\te<b>'


@test
def rad_and_speed(h):
    h.act("p=0&c=8&d=5")                # rad
    h.act("p=0&c=9&d=3")
    h.act("p=0&c=9&d=3")                # speed stops at 4
    c = h.state()["players"][0]["c"]
    assert len(c) == 14 and c[8] == 5 and c[9] == 4


@test
def custom_counters(h):
    assert h.state()["cn"] == ["", "", "", ""]
    h.act("p=1&c=10&d=1")               # no name yet: ignored
    assert h.state()["players"][1]["c"][10] == 0
    h.act("cname=0&name=" + urllib.parse.quote("  Lore  "))
    h.act("cname=2&name=Charge")
    h.act("p=1&c=10&d=2")
    h.act("p=1&c=12&d=1")
    s = h.state()
    assert s["cn"] == ["Lore", "", "Charge", ""]
    assert s["players"][1]["c"][10] == 2 and s["players"][1]["c"][12] == 1
    assert h.get("/_reboot")[1] == "ok"
    s = h.state()
    assert s["cn"][0] == "Lore" and s["players"][1]["c"][10] == 2
    h.act("newgame=1")                  # names stay, counts start over
    s = h.state()
    assert s["cn"] == ["Lore", "", "Charge", ""] and s["players"][1]["c"][10] == 0
    h.act("p=1&c=12&d=3")
    h.act("cname=2&name=")              # removing clears it on every seat
    s = h.state()
    assert s["cn"][2] == "" and s["players"][1]["c"][12] == 0


def uc(h, p):
    q = h.state()["players"][p]
    return q["uc"], q["ud"], q["up"]


@test
def undercity_path(h):
    h.act("initiative=0")               # taking the initiative: Secret Entrance
    assert uc(h, 0) == (1, 0, 0)
    h.act("p=0&uc=venture")             # a fork: waits for a choice
    assert uc(h, 0) == (1, 0, 1)
    h.act("p=0&uc=4")                   # Trap! is not next to the Entrance
    assert uc(h, 0) == (1, 0, 1)
    h.act("p=0&uc=3")                   # Lost Well
    assert uc(h, 0) == (3, 0, 0)
    h.act("p=0&uc=6")                   # a manual venture: Stash
    h.act("p=0&uc=venture")             # only one way: Catacombs at once
    assert uc(h, 0) == (8, 0, 0)
    h.act("p=0&uc=venture")             # Throne: complete
    assert uc(h, 0) == (9, 1, 0)
    h.act("p=0&uc=back")                # undo the Throne
    assert uc(h, 0) == (8, 0, 0)
    h.act("p=0&uc=venture")
    h.act("p=0&uc=venture")             # after the Throne, a new run
    assert uc(h, 0) == (1, 1, 0)
    h.act("p=0&uc=venture")
    h.act("p=0&uc=skip")
    assert uc(h, 0) == (1, 1, 0)
    h.act("initiative=0")               # taking it again ventures again
    assert uc(h, 0) == (1, 1, 1)
    assert h.get("/_reboot")[1] == "ok"
    assert uc(h, 0) == (1, 1, 1)
    h.act("newgame=1")
    assert uc(h, 0) == (0, 0, 0) and h.state()["initiative"] == -1


@test
def undercity_steal_and_upkeep(h):
    h.act("initiative=1")               # seat 1 at the Entrance
    h.act("t=1&s=2&pt=0&d=3")           # seat 2 hits seat 1: takes it, ventures
    s = h.state()
    assert s["initiative"] == 2 and uc(h, 2) == (1, 0, 0) and uc(h, 1) == (1, 0, 0)
    h.act("t=2&s=0&pt=0&d=-3")          # taking damage back is not a hit
    assert h.state()["initiative"] == 2
    h.act("tracker=1")                  # seat 0's turn
    h.act("pass=1")                     # seat 1: nothing
    assert uc(h, 1) == (1, 0, 0)
    h.act("pass=1")                     # seat 2 starts its turn with it: venture
    assert uc(h, 2) == (1, 0, 1)
    h.act("p=2&uc=2")
    assert uc(h, 2) == (2, 0, 0)
    h.act("swap=2&with=0")              # moves with the player
    assert uc(h, 0) == (2, 0, 0) and uc(h, 2) == (0, 0, 0) and h.state()["initiative"] == 0


def cm(h, p):
    return h.state()["players"][p]["cm"]


@test
def commander_names(h):
    q = urllib.parse.quote
    h.act("p=0&ck=0&cmdr=" + q("  Atraxa, Praetors' Voice  "))
    h.act("p=0&ck=1&cmdr=" + q("Thrasios, Triton Hero"))
    assert cm(h, 0) == ["Atraxa, Praetors' Voice", "Thrasios, Triton Hero"]
    long = "Asmoranomardicadaistinaculdacar" + "é" * 10      # 31 + 20 bytes
    h.act("p=1&ck=0&cmdr=" + q(long))
    c = cm(h, 1)[0]
    assert len(c.encode()) <= 39 and long.startswith(c), c   # cut between letters
    h.act("p=0&ck=1&cmdr=")             # clear the partner
    assert cm(h, 0) == ["Atraxa, Praetors' Voice", ""]
    assert h.get("/_reboot")[1] == "ok"
    h.act("newgame=1")                  # stays with the player across games
    assert cm(h, 0)[0] == "Atraxa, Praetors' Voice"
    h.act("p=2&ck=0&cmdr=Edgar%20Markov")
    h.act("p=2&name=Cam")               # naming an empty seat keeps it
    assert cm(h, 2)[0] == "Edgar Markov"
    h.act("p=2&name=cam")               # same name, other case: kept
    assert cm(h, 2)[0] == "Edgar Markov"
    h.act("p=2&name=Dee")               # someone else sits down: cleared
    assert cm(h, 2) == ["", ""]
    h.act("p=0&name=Ann")
    h.act("swap=0&with=3")              # moves with the player
    assert cm(h, 3)[0] == "Atraxa, Praetors' Voice" and cm(h, 0)[0] == ""
    h.act("p=3&name=P4")                # seat emptied: cleared
    assert cm(h, 3) == ["", ""]


@test
def commander_follows_shuffle(h):
    for i, n in enumerate(["A", "B", "C", "D"]):
        h.act("p=%d&name=%s" % (i, n))
        h.act("p=%d&ck=0&cmdr=Cmd%s" % (i, n))
    h.act("shuffle=1")
    for p in h.state()["players"]:
        assert p["cm"][0] == "Cmd" + p["name"], p


@test
def ten_players(h):
    h.act("newgame=1&np=11&life=40")    # capped at 10
    s = h.state()
    assert s["np"] == 10 and [p["name"] for p in s["players"]][8:] == ["P9", "P10"]
    assert len(set(p["color"] for p in s["players"])) == 10   # every seat its own colour
    h.act("p=9&name=Zed")
    h.act("partner=9&on=1")
    h.act("t=0&s=9&pt=1&d=21")          # seat 10's partner: 21 to seat 1, knocked out
    s = h.state()
    assert s["players"][0]["out"] and s["players"][0]["cmd"][9] == [0, 21]
    h.act("swap=9&with=4")              # Zed moves to seat 5: the damage source follows
    s = h.state()
    assert s["players"][4]["name"] == "Zed" and s["players"][0]["cmd"][4] == [0, 21]
    h.act("p=0&out=0")                  # bring back undoes the knock-out hit (found via the moved source)
    s = h.state()
    assert not s["players"][0]["out"] and s["players"][0]["cmd"][4] == [0, 0], s["players"][0]["cmd"]
    h.act("p=9&name=Amy")               # P10 counts as an empty seat
    h.act("p=9&name=P10")
    assert h.state()["players"][9]["name"] == "P10"
    assert h.get("/_reboot")[1] == "ok"
    assert h.state()["np"] == 10


@test
def odd_seat_option(h):
    assert h.state()["odd"] == 0        # default: the odd player at the right end
    h.act("opt=os&v=1")
    assert h.state()["odd"] == 1
    h.act("opt=os&v=6"); h.act("opt=os&v=-1")   # out of range: ignored (4, 5: both ends)
    assert h.state()["odd"] == 1
    h.act("opt=os&v=3")
    h.act("newgame=1&np=5&life=40")     # a setting: kept over new games and a restart
    assert h.get("/_reboot")[1] == "ok"
    assert h.state()["odd"] == 3


@test
def even_seat_option(h):
    assert h.state()["even"] == 0       # default: even counts use no ends (as before)
    h.act("opt=es&v=1")                 # both ends
    assert h.state()["even"] == 1
    h.act("opt=es&v=6"); h.act("opt=es&v=-1")   # out of range: ignored
    assert h.state()["even"] == 1
    h.act("opt=os&v=5")                 # odd: both ends, extra on the bottom
    h.act("newgame=1&np=6&life=40")
    assert h.get("/_reboot")[1] == "ok"
    s = h.state()
    assert s["even"] == 1 and s["odd"] == 5
    h.act("two=1")                      # game B has its own, starting from A's
    assert sb(h)["even"] == 1
    bact(h, "opt=es&v=4")
    assert sb(h)["even"] == 4 and h.state()["even"] == 1
    assert h.get("/_reboot")[1] == "ok"
    assert sb(h)["even"] == 4 and h.state()["even"] == 1


@test
def add_player_mid_game(h):
    h.act("newgame=1&np=4&life=40")
    for i, nm in enumerate(["Ann", "Bob", "Cat", "Dan"]):
        h.act("p=%d&name=%s" % (i, nm))
    h.act("tracker=1")                  # Ann's turn
    h.act("pass=1"); h.act("pass=1")    # Cat's turn (seat 3)
    h.act("p=3&c=2&d=3")                # Dan 3 poison
    h.act("p=2&d=-5")                   # Cat 35
    h.tick(1000)
    h.act("t=3&s=2&d=7")                # Cat hits Dan for 7 commander damage
    h.act("monarch=3")
    h.act("p=1&team=1")
    before = h.state()
    colors = {p["name"]: p["color"] for p in before["players"]}
    # Eve joins between Bob and Cat, at 30 life
    h.act("addseat=2&life=30&name=Eve")
    s = h.state()
    assert s["np"] == 5
    assert [p["name"] for p in s["players"]] == ["Ann", "Bob", "Eve", "Cat", "Dan"]
    assert lives(h) == [40, 40, 30, 35, 33]
    assert s["active"] == 3                         # still Cat's turn
    assert s["monarch"] == 4                        # Dan still the monarch
    assert s["players"][4]["cmd"][3] == [7, 0]      # Dan's damage is from Cat (now seat 4)
    assert s["players"][4]["c"][2] == 3 and s["players"][2]["c"][2] == 0
    assert s["players"][1]["tm"] == 1 and s["players"][2]["tm"] == 0
    assert all(s["players"][i]["color"] == colors[s["players"][i]["name"]] for i in (0, 1, 3, 4))
    assert len(set(p["color"] for p in s["players"])) == 5    # Eve gets a colour nobody has
    assert all(v == 0 for row in s["players"][2]["cmd"] for v in row)
    assert all(p["cmd"][2] == [0, 0] for p in s["players"])
    h.act("undo=1")                                 # undo finds Cat's hit on Dan where they sit now
    s = h.state()
    assert lives(h) == [40, 40, 30, 35, 40] and s["players"][4]["cmd"][3] == [0, 0]
    h.act("pass=1")                                 # Cat -> Dan -> ...
    assert h.state()["active"] == 4
    h.act("pass=1"); h.act("pass=1"); h.act("pass=1")   # Ann, Bob, Eve
    assert h.state()["active"] == 2
    # no name, no life: an empty seat at the starting life; at the end by default
    h.act("addseat=9")
    s = h.state()
    assert s["np"] == 6 and s["players"][5]["name"] == "P6" and s["players"][5]["life"] == 40
    # at the front: an empty seat keeps the "P<seat>" name of where it lands
    h.act("addseat=0")
    s = h.state()
    assert [p["name"] for p in s["players"]] == ["P1", "Ann", "Bob", "Eve", "Cat", "Dan", "P7"]
    assert h.get("/_reboot")[1] == "ok"             # kept over a restart
    s = h.state()
    assert s["np"] == 7 and s["players"][3]["name"] == "Eve" and s["players"][3]["life"] == 30
    for _ in range(5):
        h.act("addseat=0")
    assert h.state()["np"] == 10
    h.act("addseat=0&name=Zed")                     # full: nothing happens
    s = h.state()
    assert s["np"] == 10 and "Zed" not in [p["name"] for p in s["players"]]
    h.act("newgame=1")                              # a new game keeps the bigger table
    assert h.state()["np"] == 10


@test
def add_player_game_b(h):
    h.act("newgame=1&np=4&life=40")
    h.act("two=1")
    bact(h, "newgame=1&np=3&life=20")
    bact(h, "addseat=1&name=Kim")
    a, b = h.state(), sb(h)
    assert a["np"] == 4 and b["np"] == 4 and b["players"][1]["name"] == "Kim" and b["players"][1]["life"] == 20
    assert h.get("/_reboot")[1] == "ok"
    assert h.state()["np"] == 4 and sb(h)["np"] == 4 and sb(h)["players"][1]["name"] == "Kim"


@test
def version_compare(h):
    def vc(a, b):
        return int(h.get("/_vcmp?a=%s&b=%s" % (a, b))[1])
    assert vc("0.2.0", "0.1.9") == 1 and vc("v0.10.0", "0.9.0") == 1
    assert vc("1.0.0", "v1.0.0") == 0 and vc("0.1.0", "0.1.1") == -1


# ---------- two games on one board ----------
def sb(h):
    return json.loads(h.get("/state?g=1")[1])


def bact(h, q):
    return h.act("g=1&" + q)


@test
def two_games_off_by_default(h):
    st = h.state()
    assert st["two"] is False and st["g"] == 0
    bact(h, "p=0&d=-5")                  # B is off: goes to game A
    assert lives(h)[0] == 35 and sb(h)["g"] == 0


@test
def two_games_are_separate(h):
    h.act("newgame=1&np=5&life=30")
    h.act("opt=os&v=2")
    h.act("p=0&name=Ann")
    h.act("p=0&d=-4")
    h.act("two=1")
    b = sb(h)
    assert b["two"] is True and b["g"] == 1
    assert len(b["players"]) == 5 and b["life0"] == 30 and b["odd"] == 2   # starts with A's setup
    assert [p["life"] for p in b["players"]] == [30] * 5                # but a fresh game
    assert b["players"][0]["name"] == "P1"
    bact(h, "newgame=1&np=6&life=20")
    bact(h, "opt=os&v=1")
    bact(h, "opt=ae&v=0")
    bact(h, "p=2&d=-7")
    bact(h, "p=1&name=Bob")
    a, b = h.state(), sb(h)
    assert len(a["players"]) == 5 and a["life0"] == 30 and a["odd"] == 2 and a["ae"] == 1
    assert [p["life"] for p in a["players"]] == [26, 30, 30, 30, 30]
    assert len(b["players"]) == 6 and b["life0"] == 20 and b["odd"] == 1 and b["ae"] == 0
    assert [p["life"] for p in b["players"]] == [20, 20, 13, 20, 20, 20]
    assert a["players"][1]["name"] == "P2" and b["players"][1]["name"] == "Bob"
    bact(h, "undo=1")                    # undo is per game
    assert sb(h)["players"][2]["life"] == 20 and lives(h)[0] == 26


@test
def two_games_clocks_are_separate(h):
    h.act("two=1")
    h.act("timer=start")
    h.tick(60000)
    bact(h, "timer=start")
    h.tick(30000)
    assert h.state()["game_ms"] == 90000 and sb(h)["game_ms"] == 30000
    bact(h, "timer=pause")
    h.tick(10000)
    assert h.state()["game_ms"] == 100000 and sb(h)["game_ms"] == 30000


@test
def two_games_survive_restart(h):
    h.act("p=0&name=Ann")
    h.act("p=0&d=-3")
    h.act("two=1")
    bact(h, "newgame=1&np=6&life=25")
    bact(h, "opt=clock&v=3")
    bact(h, "p=0&name=Cat")
    bact(h, "p=0&ck=0&cmdr=Atraxa")
    bact(h, "monarch=3")
    bact(h, "timer=start")
    h.tick(1000)
    bact(h, "p=4&d=-6")
    h.tick(20000)
    assert h.get("/_reboot")[1] == "ok"
    a, b = h.state(), sb(h)
    assert b["two"] is True and b["g"] == 1
    assert a["players"][0]["name"] == "Ann" and a["players"][0]["life"] == 37 and len(a["players"]) == 4
    assert len(b["players"]) == 6 and b["life0"] == 25 and b["clki"] == 3
    assert b["players"][0]["name"] == "Cat" and b["players"][0]["cm"][0] == "Atraxa"
    assert b["players"][4]["life"] == 19 and b["monarch"] == 3
    assert b["game_ms"] == 21000         # the clock picks up where it stopped
    bact(h, "undo=1")                    # B's log came back too
    assert sb(h)["players"][4]["life"] == 25


@test
def two_games_off_and_on(h):
    h.act("two=1")
    bact(h, "p=0&d=-9")
    h.act("two=0")
    assert h.state()["two"] is False
    bact(h, "p=0&d=-1")                  # off: goes to A
    assert lives(h)[0] == 39
    assert h.get("/_reboot")[1] == "ok"
    assert h.state()["two"] is False
    h.act("two=1")                       # on again: a fresh game B
    assert sb(h)["players"][0]["life"] == 40


@test
def two_games_share_names_stats_colours(h):
    h.act("two=1")
    h.act("p=0&name=Ann")
    bact(h, "p=2&name=Ann")              # Ann plays at both tables over a night
    bact(h, "p=1&name=Dee")
    bact(h, "p=2&result=3")              # a win at table B counts in the shared stats
    lists = h.j("/lists")
    assert "Ann" in lists["names"] and "Dee" in lists["names"]
    assert any(s[0] == "Ann" and s[1] == 1 for s in lists["stats"])
    assert h.text("renname=Ann&to=Anne") == "ok"   # renaming follows the seats in both games
    assert h.state()["players"][0]["name"] == "Anne" and sb(h)["players"][2]["name"] == "Anne"
    assert h.text("p=0&newcolor=100&shade=0") == "ok"
    made = len(h.j("/lists")["pal"]) - 1
    bact(h, "p=1&color=%d" % made)
    assert sb(h)["players"][1]["ci"] == made
    assert h.text("delcolor=%d" % made) == "ok"    # deleting a colour fixes both games
    assert h.state()["players"][0]["ci"] == -1 and sb(h)["players"][1]["ci"] == -1   # back to seat colours


@test
def game_b_save_fits_when_full(h):
    long = "Abcdefghijklmno"                       # 15 characters, the most
    cm = "Commander name that is quite long xx"   # long commander names
    h.act("two=1")
    bact(h, "newgame=1&np=10&life=40")
    bact(h, "opt=pc&v=1")
    for p in range(10):
        bact(h, "p=%d&name=%s%d" % (p, long[:13], p))
        bact(h, "p=%d&ck=0&cmdr=%s" % (p, urllib.parse.quote(cm)))
        bact(h, "partner=%d&on=1" % p)
        bact(h, "p=%d&ck=1&cmdr=%s" % (p, urllib.parse.quote(cm)))
        for c in range(14):
            bact(h, "p=%d&c=%d&d=3" % (p, c))
        bact(h, "p=%d&team=%d" % (p, p % 4 + 1))
    for k in range(4):
        bact(h, "cname=%d&name=Custom%d" % (k, k))
    for s in range(10):
        for t in range(10):
            if s != t:
                bact(h, "t=%d&s=%d&d=-1" % (t, s))
                bact(h, "t=%d&s=%d&pt=1&d=-1" % (t, s))
    h.get("/act?g=1&plane=new")
    bact(h, "timer=start")
    for i in range(300):                 # a full life log
        h.tick(700)
        bact(h, "p=%d&d=%d" % (i % 10, -1 if i % 3 else 2))
    size = int(h.get("/_packsize")[1])
    print("      game B packed save, everything full: %d bytes (limit 1536)" % size)
    assert 0 < size <= 1536
    before = sb(h)
    assert h.get("/_reboot")[1] == "ok"
    after = sb(h)
    for k in ("np", "life0", "monarch", "cn", "pce"):
        assert before[k] == after[k], k
    for p0, p1 in zip(before["players"], after["players"]):
        for k in ("name", "life", "c", "cm", "team", "cmd", "pt"):
            assert p0[k] == p1[k], (k, p0[k], p1[k])
    assert len(h.j("/chart?g=1")["ev"]) <= 64      # B keeps its newest life changes over a restart


def ch(h):
    return {x[0]: x[1:] for x in h.j("/lists")["cmdh"]}


@test
def commander_history(h):
    q = urllib.parse.quote
    h.act("p=0&name=Ann")
    h.act("p=0&ck=0&cmdr=" + q("Atraxa, Praetors' Voice"))
    h.act("p=1&ck=0&cmdr=Nobody")                   # empty seat (P2): not remembered
    assert ch(h) == {"Ann": ["Atraxa, Praetors' Voice"]}
    h.act("partner=0&on=1")
    h.act("p=0&ck=0&cmdr=Tymna%20the%20Weaver")
    h.act("p=0&ck=1&cmdr=" + q("Thrasios, Triton Hero"))
    assert ch(h)["Ann"] == ["Thrasios, Triton Hero", "Tymna the Weaver", "Atraxa, Praetors' Voice"]
    h.act("p=0&ck=0&cmdr=atraxa,%20praetors'%20voice")   # used again (other capitals): moves to the top, once
    assert ch(h)["Ann"] == ["atraxa, praetors' voice", "Thrasios, Triton Hero", "Tymna the Weaver"]
    h.act("p=0&ck=0&cmdr=Edgar%20Markov")
    h.act("p=0&ck=0&cmdr=Krenko")                    # a 5th: the oldest drops off (4 kept)
    assert ch(h)["Ann"] == ["Krenko", "Edgar Markov", "atraxa, praetors' voice", "Thrasios, Triton Hero"]
    h.act("p=0&ck=0&cmdr=")                          # clearing remembers nothing
    assert len(ch(h)["Ann"]) == 4
    # typed in before the name: theirs once they sit down; newest player first
    h.act("p=2&ck=0&cmdr=Meren")
    h.act("p=2&name=bob")
    assert list(ch(h)) == ["bob", "Ann"] and ch(h)["bob"] == ["Meren"]
    h.act("p=3&name=ANN")                            # same player, other capitals: one entry
    h.act("p=3&ck=0&cmdr=Ur-Dragon")
    assert list(ch(h)) == ["ANN", "bob"] and ch(h)["ANN"][0] == "Ur-Dragon"
    # survives a restart
    before = ch(h)
    assert h.get("/_reboot")[1] == "ok"
    assert ch(h) == before
    # forget one card; forgetting the last one forgets the player
    assert h.text("chdel=bob&card=meren") == "ok"
    assert "bob" not in ch(h)
    assert h.text("chdel=bob&card=Meren") == "no"


@test
def commander_history_follows_names(h):
    h.act("p=0&name=Jon")
    h.act("p=0&ck=0&cmdr=Krenko")
    h.act("p=1&name=John")
    h.act("p=1&ck=0&cmdr=Meren")
    h.act("p=1&ck=0&cmdr=Krenko")
    h.act("p=2&name=Sue")
    h.act("p=2&ck=0&cmdr=Edgar")
    assert h.text("renname=Jon&to=Jonny") == "ok"    # rename: history follows
    assert ch(h)["Jonny"] == ["Krenko"] and "Jon" not in ch(h)
    h.act("p=0&ck=0&cmdr=Atraxa")                    # Jonny now [Atraxa, Krenko]
    assert h.text("renname=John&to=Jonny") == "ok"   # merge: Jonny (more recent) first, no doubles
    assert ch(h)["Jonny"] == ["Atraxa", "Krenko", "Meren"] and "John" not in ch(h)
    assert h.text("delname=Sue") == "ok"             # forgetting a name forgets their commanders
    assert "Sue" not in ch(h)
    h.act("namesclear=1")
    assert ch(h) == {}
    assert h.get("/_reboot")[1] == "ok"
    assert ch(h) == {}


@test
def commander_history_save_is_small(h):
    long = "Commander name that is quite long xxxxx"     # 39 bytes, the most
    for i in range(20):                                  # more players than are remembered
        h.act("p=0&name=Player%02d" % i)
        for k in range(5):
            h.act("p=0&ck=0&cmdr=" + urllib.parse.quote(long[:36] + "%03d" % k))
    hist = h.j("/lists")["cmdh"]
    assert len(hist) == 16 and hist[0][0] == "Player19"
    size = int(h.get("/_cmdhsize")[1])
    print("      commander history save, everything full: %d bytes (limit 512)" % size)
    assert 0 < size <= 512
    assert h.get("/_reboot")[1] == "ok"
    after = h.j("/lists")["cmdh"]
    assert len(after) >= 10                              # a few for each recent player, newest first
    assert [e[0] for e in after] == [e[0] for e in hist][:len(after)]
    for e0, e1 in zip(hist, after):
        assert e1 == e0[:len(e1)] and len(e1) >= 2, e1   # each keeps its newest commanders
    # typical names: 8 players with 4 commanders each all fit
    h.act("namesclear=1")
    cards = ["Atraxa, Praetors' Voice", "Krenko, Mob Boss", "Meren of Clan Nel Toth", "The Ur-Dragon",
             "Edgar Markov", "Yuriko, the Tiger's Shadow", "Kenrith, the Returned King", "Muldrotha, the Gravetide"]
    for i in range(8):
        h.act("p=0&name=Friend%d" % i)
        for k in range(4):
            h.act("p=0&ck=0&cmdr=" + urllib.parse.quote(cards[(i + k) % 8]))
    print("      commander history save, 8 players x 4: %s bytes" % h.get("/_cmdhsize")[1])


def main():
    failed = 0
    for t in tests:
        h = Host()
        try:
            t(h)
            h.close()
            print("ok   ", t.__name__)
        except Exception as e:  # noqa: BLE001
            failed += 1
            print("FAIL ", t.__name__, repr(e))
            try:
                h.close()
            except Exception:  # noqa: BLE001
                pass
    print("%d of %d passed" % (len(tests) - failed, len(tests)))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
