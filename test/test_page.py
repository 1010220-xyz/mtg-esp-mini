#!/usr/bin/env python3
"""Phone page test: opens the page in headless Chrome (phone-sized)
against test/serve.py and clicks through every tab. Fails on any
JavaScript error. Needs: pip install playwright, and Chrome.
Usage: python3 test/test_page.py [--shots DIR]"""
import json
import os
import subprocess
import sys
import time
import urllib.parse
import urllib.request

from playwright.sync_api import sync_playwright

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = 8765
URL = "http://127.0.0.1:%d" % PORT
CHROME = "/usr/bin/google-chrome"


def get(path):
    return urllib.request.urlopen(URL + path).read().decode()


def main():
    shots = sys.argv[sys.argv.index("--shots") + 1] if "--shots" in sys.argv else None
    srv = subprocess.Popen([sys.executable, os.path.join(HERE, "serve.py"), str(PORT)], stdout=subprocess.DEVNULL)
    errors = []
    try:
        for _ in range(50):
            try:
                get("/state")
                break
            except OSError:
                time.sleep(0.1)
        with sync_playwright() as pw:
            b = pw.chromium.launch(executable_path=CHROME if os.path.exists(CHROME) else None)
            pg = b.new_page(viewport={"width": 390, "height": 844})
            pg.on("pageerror", lambda e: errors.append("page error: %s" % e))
            # (net::ERR_FAILED / 404: the test blocking or faking GitHub on purpose)
            pg.on("console", lambda m: m.type == "error" and "net::ERR_FAILED" not in m.text and "status of 404" not in m.text and "status of 429" not in m.text   # faked on purpose
                  and errors.append("console: %s" % m.text))
            answer = ["1"]                    # what the next prompt() gets
            ok = [True]                       # what the next confirm() gets
            asked = []                        # every dialog's message
            pg.on("dialog", lambda d: (asked.append(d.message), d.accept(answer[0]) if d.type == "prompt"
                                       else d.accept() if ok[0] else d.dismiss()))
            pg.goto(URL + "/")
            pg.wait_for_selector("#tbl .t")

            # the icon, and Full screen
            ic = urllib.request.urlopen(URL + "/icon.png")
            assert ic.headers["Content-Type"] == "image/png" and ic.read(8) == b"\x89PNG\r\n\x1a\n"
            assert pg.get_attribute("link[rel=apple-touch-icon]", "href") == "/icon.png"
            pg.click("#fs")
            pg.wait_for_function("document.fullscreenElement&&document.getElementById('fs').textContent=='Exit full'")
            pg.click("#fs")
            pg.wait_for_function("!document.fullscreenElement&&document.getElementById('fs').textContent=='Full screen'")
            ip = b.new_context(viewport={"width": 375, "height": 667}, user_agent="Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X)")
            ip.add_init_script("delete Element.prototype.requestFullscreen;delete Element.prototype.webkitRequestFullscreen;")
            ph = ip.new_page()
            ph.on("pageerror", lambda e: errors.append("page error (iPhone): %s" % e))
            ph.goto(URL + "/")
            ph.wait_for_selector("#tbl .t")
            ph.click("#fs")
            assert "Add to Home Screen" in ph.inner_text("#sh")
            ph.wait_for_timeout(1500)            # stays open while the page refreshes
            assert ph.locator("#sheet").is_visible()
            if shots:
                os.makedirs(shots, exist_ok=True)
                ph.screenshot(path=os.path.join(shots, "0-iphone-home-screen.png"))
            ph.click("#sh button:has-text('Close')")
            ph.evaluate("()=>{const g=document.getElementById('gsw');window.draw=()=>{};g.innerHTML='<button>Game A</button><button>Game B</button>';document.getElementById('fs').textContent='Exit full';}")
            ph.set_viewport_size({"width": 360, "height": 640})
            # the top row fits (the seats are frozen here, so only the row is measured)
            hl, gs = ph.locator("#hl").bounding_box(), ph.locator("#gsw").bounding_box()
            assert hl["x"] + hl["width"] <= 360 and hl["height"] < 40 and gs["x"] >= 0 and gs["x"] + gs["width"] <= hl["x"], (hl, gs)
            if shots:
                ph.screenshot(path=os.path.join(shots, "0-header-two-games.png"))
            ip.add_init_script("Object.defineProperty(navigator,'standalone',{value:true})")
            ph.reload()                          # opened from the home screen icon
            ph.wait_for_selector("#tbl .t")
            assert not ph.locator("#fs").is_visible()
            ip.close()

            def shot(name):
                if shots:
                    os.makedirs(shots, exist_ok=True)
                    pg.screenshot(path=os.path.join(shots, name + ".png"), full_page=True)

            def tab(t):
                pg.click("nav button[data-t=%s]" % t)
                pg.wait_for_timeout(300)

            def bbox(loc):
                # the table redraws every second; on a slow machine a box can come back empty mid-redraw
                for _ in range(20):
                    b_ = loc.bounding_box()
                    if b_ is not None:
                        return b_
                    pg.wait_for_timeout(100)
                raise AssertionError("no box for %s" % loc)

            # Phone on its side: one row on top, the whole table on screen
            for n in (2, 5, 8, 10):
                get("/act?newgame=1&np=%d&life=40" % n)
                for w, h in ((873, 388), (844, 390), (667, 375), (568, 320)):
                    pg.set_viewport_size({"width": w, "height": h})
                    pg.wait_for_function("n=>document.querySelectorAll('#tbl .t').length==n", arg=n)
                    pg.wait_for_timeout(150)
                    m = pg.evaluate("""()=>{const r=e=>document.querySelector(e).getBoundingClientRect(),t=r('#tbl'),v=r('#nav'),l=r('#hl');
                        return {top:t.top,bottom:t.bottom,h:t.height,nav:v.bottom,right:v.right,hl:l.left,wide:document.documentElement.scrollWidth,
                        gray:[...document.querySelectorAll('#tbl .t')].map(e=>{const q=s=>e.querySelector(s).getBoundingClientRect(),m=q('.mid'),g=document.createRange();
                            g.selectNodeContents([...e.querySelector('.l').childNodes].find(x=>x.nodeType==3));const w=g.getBoundingClientRect(),b=e.getBoundingClientRect();
                            return m.left<=w.left&&m.right>=w.right&&m.width<=w.width*1.12&&m.top>=q('.n').bottom&&m.bottom<=b.bottom&&m.left-b.left>=8}),
                        clip:[...document.querySelectorAll('#tbl .t')].filter(e=>e.querySelector('.n').getBoundingClientRect().bottom>e.querySelector('.l').getBoundingClientRect().top+4).length}}""")
                    assert m["bottom"] <= h and m["top"] >= m["nav"] and m["h"] >= h * 0.8, (n, w, h, m)
                    assert m["right"] <= m["hl"] and m["wide"] <= w and m["clip"] == 0 and all(m["gray"]), (n, w, h, m)
                if n == 8:                                          # tap areas on their side: number and name open the seat
                    pg.set_viewport_size({"width": 873, "height": 388})
                    pg.wait_for_timeout(300)
                    shot("0-landscape")
                    t_ = bbox(pg.locator("#tbl .t").nth(1))
                    m_ = bbox(pg.locator("#tbl .t").nth(1).locator(".mid"))
                    for x, y in ((m_["x"] + 3, m_["y"] + 5), (m_["x"] + m_["width"] - 3, m_["y"] + m_["height"] - 5), (t_["x"] + 6, t_["y"] + 8)):
                        pg.mouse.click(x, y)
                        assert pg.locator("#sheet").is_visible(), (x, y)
                        pg.click("#sh button:has-text('Close')")
                    pg.mouse.click(m_["x"] - 5, m_["y"] + 10)
                    pg.wait_for_timeout(200)
                    assert json.loads(get("/state"))["players"][1]["life"] == 39
                    pg.mouse.click(m_["x"] + m_["width"] + 5, m_["y"] + 10)
                    pg.wait_for_timeout(200)
                    assert json.loads(get("/state"))["players"][1]["life"] == 40
            pg.set_viewport_size({"width": 390, "height": 844})
            get("/act?newgame=1&np=4&life=40")
            pg.wait_for_function("document.querySelectorAll('#tbl .t').length==4")
            pg.wait_for_timeout(3000)              # the last tap total goes away
            assert pg.evaluate("document.querySelector('#nav').getBoundingClientRect().top>=document.querySelector('header').getBoundingClientRect().bottom")

            # Tap totals: a group of taps adds up under the number, then goes away
            def tot(i, root="#tbl"):
                return pg.get_attribute(root + " [data-tg='%d']" % i, "data-v")

            def tap_tile(i, plus):
                pg.evaluate("""([i,plus])=>{const t=document.querySelectorAll('#tbl .t')[i],r=t.getBoundingClientRect();
                    tileTap({currentTarget:t,clientX:plus?r.right-4:r.left+4,clientY:r.bottom-6},i)}""", [i, plus])
            assert tot(0) == ""
            for _ in range(7):
                tap_tile(0, False)
                pg.wait_for_timeout(60)
            tap_tile(2, True)
            assert (tot(0), tot(1), tot(2)) == ("\u22127", "", "+1"), (tot(0), tot(2))
            pg.wait_for_timeout(1300)                   # still there after the once-a-second redraw
            assert tot(0) == "\u22127" and pg.locator("#tbl [data-tg='0']").is_visible()
            inside = pg.evaluate("""()=>{const g=document.querySelector("#tbl [data-tg='0']").getBoundingClientRect(),
                t=document.querySelector('#tbl .t').getBoundingClientRect();return g.left>=t.left&&g.right<=t.right&&g.bottom<=t.bottom}""")
            assert inside
            shot("0-tap-total")
            pg.evaluate("for(let k=0;k<9;k++)act('p=3&d=-1')")        # fast taps: the number keeps up with the total
            pg.wait_for_function("document.querySelectorAll('#tbl .t .l')[3].textContent=='31'", timeout=600)
            tap_tile(0, True)                           # carries on from the same group
            assert tot(0) == "\u22126"
            pg.wait_for_timeout(3000)
            assert tot(0) == "" and tot(2) == "" and json.loads(get("/state"))["players"][0]["life"] == 34
            tap_tile(0, False)                          # a new group starts from nothing
            assert tot(0) == "\u22121"
            pg.locator("#tbl .t").nth(1).click()
            pg.click("#sh button:has-text('−5') >> nth=0")
            assert tot(1, "#sh") == "\u22125"
            pg.click("#sh button:has-text('Close')")
            pg.route("**/act?p=3&d=1", lambda r: r.abort())      # didn't reach the board: not counted
            pg.evaluate("act('p=3&d=1').catch(()=>{})")
            pg.wait_for_timeout(200)
            assert tot(3) == "0"
            pg.unroute("**/act?p=3&d=1")
            get("/act?newgame=1&np=4&life=40")
            pg.wait_for_timeout(3000)

            # Thin seats (7+ players, phone upright): the name strip opens the
            # sheet, everything else is -1 / +1, right up to the middle
            for n in (7, 8, 10):
                get("/act?newgame=1&np=%d&life=40" % n)
                pg.wait_for_function("n=>document.querySelectorAll('#tbl .t').length==n", arg=n)
                pg.wait_for_timeout(200)
                r = pg.evaluate("(()=>{const r=document.querySelectorAll('#tbl .t')[1].getBoundingClientRect();return [r.left,r.top,r.width,r.height]})()")
                assert r[3] >= 190, (n, r)
                for fx, fy, life in ((0.46, 0.85, 39), (0.05, 0.95, 38), (0.54, 0.3, 39), (0.95, 0.585, 40), (0.05, 0.585, 39), (0.95, 0.4, 40)):
                    pg.mouse.click(r[0] + r[2] * fx, r[1] + r[3] * fy)
                    pg.wait_for_timeout(250)
                    assert json.loads(get("/state"))["players"][1]["life"] == life, (n, fx, fy)
                    assert not pg.locator("#sheet").is_visible()
                m = bbox(pg.locator("#tbl .t").nth(1).locator(".mid"))        # the middle of the number opens the sheet
                marks = pg.evaluate("""()=>[...document.querySelectorAll('#tbl .t')].map(e=>{const m=e.querySelector('.mid').getBoundingClientRect(),
                    w=x=>{const g=document.createRange();g.selectNodeContents(x);return g.getBoundingClientRect()},[a,b]=[...e.querySelectorAll('.pm')].map(w),t=w([...e.querySelector('.l').childNodes].find(x=>x.nodeType==3));
                    return a.right<=m.left&&b.left>=m.right&&m.left<=t.left&&m.right>=t.right})""")
                assert all(marks), (n, marks)                                  # the box covers the number, not the -/+ marks
                assert m["width"] <= r[2] * 0.75 and m["height"] >= 24, (n, m)
                pg.mouse.click(m["x"] + m["width"] / 2, m["y"] + m["height"] / 2)
                assert pg.locator("#sheet").is_visible()
                pg.click("#sh button:has-text('Close')")
                pg.mouse.click(r[0] + r[2] / 2, r[1] + 16)                    # and so does the name strip
                assert pg.locator("#sheet").is_visible()
                if n == 8:
                    # the app's back button: closes the window, then other tabs go to the table
                    assert pg.evaluate("appBack()") == 1 and not pg.locator("#sheet").is_visible()
                    tab("setup")
                    assert pg.evaluate("appBack()") == 1 and pg.locator("#tbl").is_visible()
                    assert pg.evaluate("appBack()") == 0
                    get("/act?p=1&ck=0&cmdr=" + urllib.parse.quote("Atraxa, Praetors' Voice"))
                    get("/act?p=1&c=2&d=3")
                    pg.wait_for_timeout(1200)
                    shot("0-thin-seats")
                    get("/act?p=1&ck=0&cmdr=")
                else:
                    pg.click("#sh button:has-text('Close')")
            get("/act?newgame=1&np=4&life=40")
            pg.wait_for_function("document.querySelectorAll('#tbl .t').length==4")
            pg.wait_for_timeout(3000)

            # Seat order for every table size: seat 1 top left, then clockwise
            import math
            lay = pg.evaluate("L")
            for n in range(1, 11):
                r = lay[str(n)]
                assert len(r) == n and r[0][0] == 0 and r[0][1] == 0, (n, r[0])
                ang = [math.atan2((t[1] + t[3] / 2) - 120, (t[0] + t[2] / 2) - 160) for t in r]
                ang = [(a - ang[0]) % (2 * math.pi) for a in ang]   # clockwise on screen = angle going up
                assert ang == sorted(ang), (n, r)
            # Every table-ends choice for every count (odd counts: S.odd, even: S.even):
            # the seats fill the table without overlapping, seat 1 is the top row's
            # first, then clockwise; the ends and the extra seat are where asked
            SCO = [(2, 0), (1, 0), (0, 0), (0, 1), (3, 0), (3, 1)]
            SCE = [(0, 0), (3, 0), (2, 0), (2, 1), (1, 0), (1, 1)]
            for o in range(6):
                for n in range(2, 11):
                    r = pg.evaluate("n=>{S.odd=%d;S.even=%d;return LY(n)}" % (o, o), n)
                    e, xb = (SCO if n % 2 else SCE)[o]
                    ne = 2 if e == 3 else 1 if e else 0
                    if n < 3 or n - ne < 2:
                        e, ne = 0, 0                 # not enough seats for both long sides
                    assert len(r) == n and r[0][1] == 0 and r[0][0] == min(t[0] for t in r if t[1] == 0 and t[3] == 120), (o, n, r)
                    assert sum(t[2] * t[3] for t in r) == 320 * 240, (o, n, r)
                    for a_ in r:
                        for c in r:
                            if a_ is not c:
                                assert (a_[0] + a_[2] <= c[0] or c[0] + c[2] <= a_[0] or a_[1] + a_[3] <= c[1] or c[1] + c[3] <= a_[1]), (o, n, a_, c)
                    ang = [math.atan2((t[1] + t[3] / 2) - 120, (t[0] + t[2] / 2) - 160) for t in r]
                    ang = [(a_ - ang[0]) % (2 * math.pi) for a_ in ang]
                    assert ang == sorted(ang), (o, n, r)
                    end = [t for t in r if t[3] == 240]
                    assert len(end) == ne and (not (e & 1) or any(t[0] == 0 for t in end)) and (not (e & 2) or any(t[0] > 0 for t in end)), (o, n, r)
                    top = sum(1 for t in r if t[1] == 0 and t[3] == 120)
                    side = n - ne
                    assert top == (side + 1) // 2 if not xb else top == side // 2, (o, n, r, top)
                    if n % 2 == 0 and o == 0:
                        assert r == lay[str(n)], (n, r)        # even, no ends: the original tables
                    if n % 2 and o == 0:
                        assert r == lay[str(n)], (n, r)        # odd, right end: the original tables
            pg.evaluate("S.odd=0;S.even=0")

            # Table: left of seat 1's number = -1 (twice), right = +1, the number = the sheet
            assert pg.locator("#tbl .t").count() == 4
            def side(k, where):
                tb = bbox(pg.locator("#tbl .t").nth(k))
                lb = bbox(pg.locator("#tbl .t").nth(k).locator(".l"))
                x = {"left": (tb["x"] + lb["x"]) / 2, "right": (lb["x"] + lb["width"] + tb["x"] + tb["width"]) / 2,
                     "mid": lb["x"] + lb["width"] / 2}[where]
                if where == "mid":                                  # the shaded number
                    pg.mouse.click(x, lb["y"] + lb["height"] / 2)
                    return pg.wait_for_timeout(300)
                pg.mouse.click(x, tb["y"] + tb["height"] - 8)       # low on the tile, under the number
                pg.wait_for_timeout(300)
            side(0, "left"); side(0, "left")
            assert '"life":38' in get("/state")
            side(0, "right")
            assert '"life":39' in get("/state")
            assert not pg.locator("#sheet").is_visible()
            # the box behind the number stays nearly as wide with 1 digit
            def midw(): return round(bbox(pg.locator("#tbl .t").nth(0).locator(".l"))["width"], 1)
            w40 = midw()
            get("/act?p=0&d=-20"); get("/act?p=0&d=-14"); pg.wait_for_timeout(1200)
            assert '"life":5' in get("/state"), get("/state")
            assert w40 * 0.8 <= midw() <= w40, (midw(), w40)   # one digit: still easy to tap
            shot("1b-table-5")
            get("/act?p=0&d=20"); get("/act?p=0&d=14"); pg.wait_for_timeout(1200)
            assert midw() == w40
            shot("1-table")
            side(1, "mid")
            pg.wait_for_selector("#sheet", state="visible")
            pg.click("#sh button:has-text('Rename')")
            pg.wait_for_function("LI !== null")      # the sheet redraws once the saved names arrive
            pg.wait_for_timeout(200)
            pg.fill("#nmi", "Ann")
            pg.click("#sh button:has-text('Save')")
            pg.wait_for_timeout(400)
            assert '"name":"Ann"' in get("/state")
            pg.click("#sh button:has-text('Colour')")      # Save went back to the seat's sheet
            pg.wait_for_selector("#sh .pal button")
            shot("2-colour")
            pg.locator("#sh .pal button").nth(4).click()
            pg.wait_for_timeout(400)
            assert '"ci":4' in get("/state")
            pg.click("#sh button:has-text('Close')")
            pg.locator("#tbl .t").nth(2).click()
            pg.locator("#sh .g button:has-text('+')").first.click()   # commander damage from seat 1
            pg.wait_for_timeout(300)
            shot("3-sheet")
            pg.click("#sh button:has-text('Close')")

            # Rad, speed and a custom counter (named from a seat's sheet)
            pg.locator("#tbl .t").nth(3).click()
            pg.wait_for_selector("#sh:has-text('Rad')")
            assert "Speed" in pg.inner_text("#sh")
            answer[0] = "Lore"
            pg.click("#sh button:has-text('+ Custom counter')")
            pg.wait_for_selector("#sh .g:has-text('Lore')")
            pg.locator("#sh .g:has-text('Lore') button:has-text('+')").click()
            pg.wait_for_timeout(300)
            st = json.loads(get("/state"))
            assert st["cn"][0] == "Lore" and st["players"][3]["c"][10] == 1
            assert "Lore 1" in pg.inner_text("#tbl")
            pg.click("#sh button:has-text('Close')")

            # Card lookup: opens Scryfall in a new tab (faked here: no internet in tests)
            pg.context.route("https://scryfall.com/**", lambda r: r.fulfill(status=200, body="scryfall", content_type="text/plain"))
            pg.context.route("https://api.scryfall.com/**", lambda r: r.abort())     # replaced by a stand-in below
            tab("tools")
            pg.click("#cardf button[type=submit]")                # empty: nothing opens
            pg.wait_for_timeout(300)
            assert len(pg.context.pages) == 1
            pg.fill("#cardq", "Sol Ring")
            with pg.context.expect_page() as newtab:
                pg.press("#cardq", "Enter")
            card = newtab.value
            card.wait_for_load_state()
            assert card.url == "https://scryfall.com/search?q=Sol+Ring", card.url
            card.close()
            shot("3a-card-lookup")
            pg.fill("#cardq", "")
            pg.wait_for_timeout(700)                 # let a search still under way finish
            tab("table")

            # Scryfall's commander search, faked (no internet in tests): the same shape of answer
            cards = [("Atraxa, Praetors' Voice", "Legendary Creature"), ("Atraxa, Grand Unifier", "Legendary Creature"),
                     ("Krenko, Mob Boss", "Legendary Creature"), ("Tin Street Krenko", "Legendary Creature"),
                     ("Bj\u00f6rna, Nightfall Alchemist", "Legendary Creature"),
                     ("Esika, God of the Tree // The Prismatic Bridge", "Legendary Creature // Legendary Enchantment"),
                     ("Aaaa Bbbbbbbbbb Cccccccccc Dddddddddd, Eeeeeeeeee", "Legendary Creature")] + \
                    [("Test Number %d" % k, "Legendary Creature") for k in range(9)]
            scry = {"mode": "ok", "asked": []}
            lookup = [False]                  # True while Tools > Card lookup is tested

            def fake_scryfall(r):
                import re
                import unicodedata
                qs = urllib.parse.parse_qs(urllib.parse.urlparse(r.request.url).query)["q"][0]
                scry["asked"].append(qs)
                if scry["mode"] == "off":
                    return r.abort()
                head = {"Access-Control-Allow-Origin": "*"}
                if scry["mode"] == "busy":
                    return r.fulfill(status=429, body="{}", headers=head)
                m = re.match(r'!"(.*)" s:opca include:extras$', qs)      # Planechase: one card by its exact name
                if m:
                    return r.fulfill(status=200, content_type="application/json", headers=head, body=json.dumps({"object": "list", "data": [
                        {"name": m.group(1), "type_line": "Plane \u2014 Test", "oracle_text": "Printed <b>text</b>.\nWhenever chaos ensues, test.",
                         "scryfall_uri": "https://scryfall.com/card/opca/1/x", "image_uris": {"normal": "https://cards.scryfall.io/normal/p.jpg"}}]}))
                assert lookup[0] or ("is:commander" in qs and "t:background" in qs), qs
                assert not lookup[0] or "is:commander" not in qs, qs      # Card lookup: any card
                fold = lambda t: unicodedata.normalize("NFD", t).encode("ascii", "ignore").decode().lower()
                hit = [c for c in cards if all(w in fold(c[0]) for w in re.findall(r'name:"([^"]*)"', qs))]
                if not hit:
                    return r.fulfill(status=404, body='{"object":"error","status":404}', headers=head)
                r.fulfill(status=200, content_type="application/json", headers=head,
                          body=json.dumps({"object": "list", "data": [{"name": n, "type_line": t, "scryfall_uri": uris.get(n, ""), **more.get(n, {})} for n, t in hit]}))
            uris = {"Sol Ring": "https://scryfall.com/card/x/1/sol-ring?utm_source=api", "Solemn Simulacrum": "https://evil.example/"}
            pics = {"normal": "https://cards.scryfall.io/normal/x.jpg"}
            more = {"Sol Ring": {"mana_cost": "{1}", "oracle_text": "{T}: Add {C}{C}.", "image_uris": pics},
                    "Solemn Simulacrum": {"power": "2", "toughness": "2", "image_uris": {"normal": "https://evil.example/x.jpg"}},
                    "Atraxa, Praetors' Voice": {"image_uris": pics},
                    "Esika, God of the Tree // The Prismatic Bridge": {"card_faces": [
                        {"name": "Esika, God of the Tree", "type_line": "Legendary Creature", "image_uris": pics},
                        {"name": "The Prismatic Bridge", "type_line": "Legendary Enchantment", "image_uris": pics}]}}
            pg.context.route("https://api.scryfall.com/**", fake_scryfall)
            pg.context.route("https://cards.scryfall.io/**", lambda r: r.fulfill(status=200, content_type="image/svg+xml",
                             body='<svg xmlns="http://www.w3.org/2000/svg" width="488" height="680"><rect width="488" height="680" fill="#456"/><rect x="40" y="40" width="408" height="60" fill="#fff"/></svg>'))

            def card_open(name):
                """the card shows over the game, in this same tab; returns its text"""
                pg.wait_for_selector("#cvb .cvt")
                assert len(pg.context.pages) == 1 and pg.inner_text("#cvh b") == name, pg.inner_text("#cvh b")
                return pg.inner_text("#cvb")

            def card_close():
                pg.click("#cvh button:has-text('Close')")
                assert not pg.locator("#cdv").is_visible()

            # Card lookup lists matches while typing: any card, six at most, a plain search always last
            lookup[0] = True
            n_cards = len(cards)
            cards += [("Solemn Simulacrum", "Artifact Creature"), ("Absolver Thrull", "Creature"), ("Sol Ring", "Artifact"),
                      ("Sol", "Instant")]
            tab("tools")

            def rows():
                pg.wait_for_function("!document.querySelector('#clr').textContent.includes('Searching')")
                return pg.locator("#clr a").evaluate_all("a=>a.map(x=>[x.firstChild.textContent,x.href,x.target])")
            pg.fill("#cardq", "so")                      # too short for a list: just the search
            assert [x[0] for x in rows()] == ["Search Scryfall for \u201cso\u201d"] and not scry["asked"]
            pg.fill("#cardq", "")
            pg.type("#cardq", "sol", delay=40)
            r = rows()
            assert [x[0] for x in r] == ["Sol", "Solemn Simulacrum", "Sol Ring", "Absolver Thrull", "Search Scryfall for \u201csol\u201d"], r
            assert len(scry["asked"]) == 1
            assert r[2][1] == uris["Sol Ring"] and r[1][1] == "https://scryfall.com/search?q=Solemn%20Simulacrum"   # only Scryfall links
            assert r[-1][1] == "https://scryfall.com/search?q=sol" and all(x[2] == "_blank" for x in r)
            shot("3a2-card-matches")
            pg.click("#fs")                              # a card keeps full screen
            pg.wait_for_function("document.fullscreenElement")
            pg.click("#clr a:has-text('Sol Ring')")
            assert "{T}: Add {C}{C}." in card_open("Sol Ring") and len(scry["asked"]) == 1     # already had it
            pg.wait_for_function("document.querySelector('.cvi img').naturalWidth==488")
            pic = pg.locator(".cvi").bounding_box()
            assert pic["height"] > pic["width"]
            pg.click("#cvb button:has-text('Rotate card')")
            pic = pg.locator(".cvi").bounding_box()
            assert pic["height"] < pic["width"]
            pg.click("#cvb button:has-text('Rotate card')")
            assert pg.get_attribute("#cvb a:has-text('Open on Scryfall')", "href") == uris["Sol Ring"]
            assert pg.evaluate("!!document.fullscreenElement")
            pg.wait_for_timeout(1500)                    # stays through the page's refresh
            card_close()
            pg.click("#fs")
            pg.wait_for_function("!document.fullscreenElement")
            pg.click("#clr a:has-text('Solemn')")        # pictures only from Scryfall
            assert "2/2" in card_open("Solemn Simulacrum") and pg.locator("#cvb img").count() == 0
            assert pg.evaluate("appBack()") == 1 and not pg.locator("#cdv").is_visible()     # Android's back button
            pg.fill("#cardq", "esika")
            rows()
            pg.click("#clr a:has-text('Esika')")
            assert "The Prismatic Bridge" in card_open("Esika, God of the Tree // The Prismatic Bridge") and pg.locator(".cvi img").count() == 2
            card_close()
            pg.click("#cardx")                           # the clear button
            assert pg.input_value("#cardq") == "" and pg.inner_text("#clr") == "" and not pg.locator("#cardx").is_visible()
            assert pg.evaluate("document.activeElement.id") == "cardq"
            pg.fill("#cardq", "test number")
            assert pg.locator("#cardx").is_visible()
            r = rows()
            assert len(r) == 7 and r[-1][0].startswith("Search Scryfall for")
            pg.fill("#cardq", "<b>zzz")                  # no match: the plain search is still there
            r = rows()
            assert "No card with that name" in pg.inner_text("#clr") and [x[0] for x in r] == ["Search Scryfall for \u201c<b>zzz\u201d"], r
            scry["mode"] = "off"
            pg.fill("#cardq", "thrull")
            assert len(rows()) == 1 and "needs internet" in pg.inner_text("#clr")
            scry["mode"] = "ok"
            pg.click("#clr button:has-text('Try again')")
            pg.wait_for_selector("#clr a:has-text('Absolver Thrull')")
            pg.fill("#cardq", "krenko")                  # kept apart from the commander box's answers
            assert len(rows()) == 3
            pg.fill("#cardq", "")
            assert pg.inner_text("#clr") == ""
            lookup[0] = False
            del cards[n_cards:]
            tab("table")

            # Commander name: set on the sheet, shown on the tile, tap = Scryfall (life unchanged)
            pg.locator("#tbl .t").nth(1).click()
            pg.wait_for_selector("#sh:has-text('Commander: not set')")
            pg.click("#sh button:has-text('Set')")
            pg.wait_for_selector("#cmi0")
            assert pg.locator("#cmi1").count() == 0     # no partner box with partner off
            pg.fill("#cmi0", "Atraxa, Praetors' Voice")
            pg.press("#cmi0", "Enter")
            pg.wait_for_selector("#sh:has-text('Commander: Atraxa')")
            pg.click("#sh button:has-text('Close')")
            link = pg.locator("#tbl .t").nth(1).locator(".cm a")
            assert link.inner_text() == "Atraxa, Praetors' Voice"
            life1 = json.loads(get("/state"))["players"][1]["life"]
            link.click()
            card_open("Atraxa, Praetors' Voice")
            pg.wait_for_function("document.querySelector('.cvi img').naturalWidth==488")
            shot("3d0-card-over-game")
            card_close()
            lookup[0] = True                             # another phone: hasn't seen the card yet
            pg.evaluate("()=>{CMC={};CVN={};}")
            link.click()
            card_open("Atraxa, Praetors' Voice")
            card_close()
            pg.evaluate("()=>{CMC={};CVN={};}")
            scry["mode"] = "off"
            link.click()
            pg.wait_for_selector("#cvb:has-text('needs internet')")
            scry["mode"] = "ok"
            pg.click("#cvb button:has-text('Try again')")
            card_open("Atraxa, Praetors' Voice")
            card_close()
            pg.evaluate("cvOpen('c','Homemade <i>Card','https://scryfall.com/search?q=x')")   # typed by hand
            pg.wait_for_selector("#cvb:has-text('no card with that name')")
            assert pg.inner_text("#cvh b") == "Homemade <i>Card"
            card_close()
            pg.evaluate("()=>{CMC={};CVN={};}")
            lookup[0] = False
            pg.wait_for_timeout(300)
            assert json.loads(get("/state"))["players"][1]["life"] == life1
            assert not pg.locator("#sheet").is_visible()
            shot("3d-commander")
            tile = bbox(pg.locator("#tbl .t").nth(1))   # the strip beside the name still takes taps
            pg.mouse.click(tile["x"] + 8, tile["y"] + tile["height"] - 6)
            pg.wait_for_timeout(300)
            assert json.loads(get("/state"))["players"][1]["life"] == life1 - 1
            get("/act?p=1&d=1")

            # Picking from Scryfall: nothing typed is saved until a card is picked
            def cmdr():
                return json.loads(get("/state"))["players"][1]["cm"][0]

            def matches():
                pg.wait_for_function("!document.querySelector('#cmr0').textContent.includes('Searching')")
                return pg.locator("#cmr0 button[data-c]").evaluate_all("b=>b.map(x=>x.dataset.c)")
            pg.locator("#tbl .t").nth(1).click()
            pg.click("#sh button:has-text('Change')")
            pg.wait_for_selector("#cmi0")
            n0 = len(scry["asked"])
            pg.fill("#cmi0", "")
            pg.type("#cmi0", "krenko", delay=40)
            pg.wait_for_selector("#cmr0 button[data-c]")
            assert matches() == ["Krenko, Mob Boss", "Tin Street Krenko"]
            assert len(scry["asked"]) == n0 + 1          # one search for the word, not one per letter
            shot("3d2-pick-commander")
            pg.click("#sh button.go:has-text('Save')")
            pg.wait_for_selector("#cmmsg:has-text('pick the card')")
            assert cmdr() == "Atraxa, Praetors' Voice"
            pg.click("#cmr0 button[data-c^='Tin Street']")
            assert pg.input_value("#cmi0") == "Tin Street Krenko" and "Selected" in pg.inner_text("#cmr0")
            pg.type("#cmi0", "x")                        # changed after picking: has to be picked again
            pg.click("#sh button.go:has-text('Save')")
            pg.wait_for_selector("#cmr0:has-text('No commander with that name')")
            assert cmdr() == "Atraxa, Praetors' Voice"
            ok[0] = False                                # "as typed" asks first
            pg.click("#cmr0 button:has-text('Use as typed')")
            assert "Selected" not in pg.inner_text("#cmr0")
            ok[0] = True
            pg.fill("#cmi0", "test number")              # many matches: six and a count
            pg.wait_for_selector("#cmr0:has-text('3 more')")
            assert len(matches()) == 6
            pg.fill("#cmi0", "esika")                    # two-faced card: the front's name
            pg.wait_for_selector("#cmr0 button[data-c]")
            pg.click("#cmr0 button[data-c]")
            assert pg.input_value("#cmi0") == "Esika, God of the Tree"
            pg.fill("#cmi0", "bbbbbbbbbb")               # too long for the board: cut after a whole word
            pg.wait_for_selector("#cmr0 button[data-c]")
            pg.click("#cmr0 button[data-c]")
            assert pg.input_value("#cmi0") == "Aaaa Bbbbbbbbbb Cccccccccc Dddddddddd"
            pg.fill("#cmi0", "bjorna nightfall alchemist")   # typed in full: saved with Scryfall's spelling
            pg.press("#cmi0", "Enter")
            pg.wait_for_selector("#sh:has-text('Commander: Bj\u00f6rna, Nightfall Alchemist')")
            assert cmdr() == "Bj\u00f6rna, Nightfall Alchemist"
            scry["mode"] = "off"                         # no internet: says so, "as typed" still works
            pg.click("#sh button:has-text('Change')")
            pg.fill("#cmi0", "Homemade Hero")
            pg.wait_for_selector("#cmr0:has-text(\"Can't reach Scryfall\")")
            shot("3d3-no-internet")
            pg.click("#cmr0 button:has-text('Use as typed')")
            pg.click("#sh button.go:has-text('Save')")
            pg.wait_for_selector("#sh:has-text('Commander: Homemade Hero')")
            pg.click("#sh button:has-text('Change')")    # internet back: Try again finds it
            pg.fill("#cmi0", "mob boss")
            pg.wait_for_selector("#cmr0 button:has-text('Try again')")
            scry["mode"] = "ok"
            pg.click("#cmr0 button:has-text('Try again')")
            pg.wait_for_selector("#cmr0 button[data-c^='Krenko']")
            pg.click("#sh button:has-text('Back')")
            scry["mode"] = "busy"                        # "too many requests": leave Scryfall alone for a while
            pg.click("#sh button:has-text('Change')")
            pg.fill("#cmi0", "somebody")
            pg.wait_for_selector("#cmr0:has-text(\"Can't reach Scryfall\")")
            n0 = len(scry["asked"])
            pg.fill("#cmi0", "somebody else")
            pg.wait_for_timeout(1500)
            assert len(scry["asked"]) == n0
            scry["mode"] = "ok"
            pg.evaluate("CMX=0")
            pg.click("#sh button:has-text('Back')")
            pg.click("#sh button:has-text('Close')")
            get("/act?chdel=Ann&card=Homemade+Hero")
            get("/act?chdel=Ann&card=" + urllib.parse.quote("Bj\u00f6rna, Nightfall Alchemist"))
            get("/act?p=1&ck=0&cmdr=" + urllib.parse.quote("Atraxa, Praetors' Voice"))

            # Commander history: "Played before" on the Commander screen, for a named player
            q = urllib.parse.quote
            for c in ["Krenko, Mob Boss", "Tymna the Weaver", "Thrasios, Triton Hero"]:
                get("/act?p=1&ck=0&cmdr=" + q(c))
            pg.wait_for_timeout(1200)
            pg.evaluate("lists()")                       # the test changed the list behind the page's back
            pg.wait_for_timeout(300)
            pg.locator("#tbl .t").nth(1).click()
            pg.click("#sh button:has-text('Change')")
            pg.wait_for_selector("#sh .chp")
            chips = pg.locator("#sh .chp button:not(.x)").all_inner_texts()
            assert chips == ["Thrasios, Triton Hero", "Tymna the Weaver", "Krenko, Mob Boss", "Atraxa, Praetors' Voice"], chips
            pg.click("#sh .chp button:has-text('Krenko')")
            assert pg.input_value("#cmi0") == "Krenko, Mob Boss"
            shot("3e-played-before")
            pg.click("#sh button.go:has-text('Save')")
            pg.wait_for_selector("#sh:has-text('Commander: Krenko')")
            assert json.loads(get("/lists"))["cmdh"][0][:2] == ["Ann", "Krenko, Mob Boss"]
            # Partner on: two taps fill commander, then partner
            get("/act?partner=1&on=1")
            pg.wait_for_timeout(1200)
            pg.click("#sh button:has-text('Change')")
            pg.wait_for_selector("#sh .chp")
            pg.click("#sh .chp button:has-text('Tymna')")
            pg.click("#sh .chp button:has-text('Thrasios')")
            assert pg.input_value("#cmi0") == "Tymna the Weaver" and pg.input_value("#cmi1") == "Thrasios, Triton Hero"
            pg.click("#cmi0")                        # tapped into a box: the next pick goes there
            pg.click("#sh .chp button:has-text('Krenko')")
            assert pg.input_value("#cmi0") == "Krenko, Mob Boss" and pg.input_value("#cmi1") == "Thrasios, Triton Hero"
            # forget one (asks first); what's typed stays
            ok[0] = False
            pg.locator("#sh .chp:has-text('Tymna') button.x").click()
            pg.wait_for_timeout(300)
            assert any("Forget Tymna" in m for m in asked)
            assert "Tymna the Weaver" in json.loads(get("/lists"))["cmdh"][0]
            ok[0] = True
            pg.locator("#sh .chp:has-text('Tymna') button.x").click()
            pg.wait_for_function("!document.querySelector('#sh').textContent.includes('Tymna')")
            assert "Tymna the Weaver" not in json.loads(get("/lists"))["cmdh"][0]
            assert pg.input_value("#cmi0") == "Krenko, Mob Boss"
            pg.click("#sh button:has-text('Back')")
            pg.click("#sh button:has-text('Close')")
            # back as before: Ann plays Atraxa, no partner
            get("/act?p=1&ck=1&cmdr=")
            get("/act?partner=1&on=0")
            get("/act?p=1&ck=0&cmdr=" + q("Atraxa, Praetors' Voice"))
            # an empty seat's Commander screen offers nothing
            empty = [i for i, p in enumerate(json.loads(get("/state"))["players"]) if p["name"] == "P%d" % (i + 1)][0]
            pg.wait_for_timeout(1200)
            pg.locator("#tbl .t").nth(empty).click()
            pg.click("#sh button:has-text('Set')")
            pg.wait_for_selector("#cmi0")
            pg.wait_for_timeout(400)
            assert pg.locator("#sh .chp").count() == 0
            pg.click("#sh button:has-text('Back')")
            pg.click("#sh button:has-text('Close')")

            # Turn buttons: pass / undo / next round, then the timer, then the Turn Tracker
            rows = [[b.strip() for b in r.locator("button").all_inner_texts()] for r in pg.locator("#p-turn .row").all()]
            assert rows[0] == ["Pass turn", "Undo pass", "Next round"], rows
            assert rows[1][0] == "Start timer" and rows[1][1] in ("Pause", "Resume") and rows[1][2] == "Stop", rows
            assert rows[2][0].startswith("Turn Tracker"), rows

            # 10 players: the hotspot takes 10 phones, so no warning (two games: see the end)
            tab("setup")
            pg.wait_for_selector("#p-setup:has-text('New game')")
            assert pg.locator("#p-setup .hwarn").count() == 0
            plus = pg.locator("#p-setup .row:has(span.lbl:text-is('Players')) button:has-text('+')")
            for _ in range(10):
                plus.click()
            assert pg.inner_text("#p-setup .row:has(span.lbl:text-is('Players')) .num") == "10"
            assert pg.locator("#p-setup .hwarn").count() == 0
            pg.click("#p-setup button:has-text('Start new game')")
            pg.wait_for_selector("#sh button:has-text('Done')")     # the seating screen opens
            assert pg.locator("#sh :text-is('Empty')").count() == 9      # Ann is seated; P10 counts as empty
            shot("3e-ten-seating")
            pg.click("#sh button:has-text('Done')")
            pg.wait_for_timeout(300)
            assert pg.locator("#tbl .t").count() == 10
            assert pg.locator("#p-table .hwarn").count() == 0 and not pg.locator(".hwarn").first.is_visible()   # no warning on the table
            shot("3f-ten-players")
            get("/_sethome?ip=192.168.1.50&ssid=Smart")     # on home Wi-Fi: Setup gives the address
            tab("setup")
            pg.wait_for_timeout(500)
            assert pg.locator("#p-setup .hwarn").count() == 0
            get("/_sethome")
            get("/act?newgame=1&np=4")
            tab("table")
            pg.wait_for_function("document.querySelectorAll('#tbl .t').length==4")

            # Undercity: take the initiative on the Game tab, pick rooms on the sheet and the Me tab
            tab("game")
            assert "Custom counters" in pg.inner_text("#p-game") and "Lore" in pg.inner_text("#p-game")
            pg.locator(".sec:has(h3:text-is('Initiative')) .row button").nth(0).click()
            pg.wait_for_timeout(300)
            assert json.loads(get("/state"))["players"][0]["uc"] == 1
            tab("table")
            assert "UC: Entrance" in pg.inner_text("#tbl")
            pg.locator("#tbl .t").nth(0).click()
            pg.wait_for_selector("#sh:has-text('Secret Entrance')")
            pg.click("#sh button:has-text('Go to Lost Well')")
            pg.wait_for_selector("#sh:has-text('Scry 2')")
            shot("3b-undercity")
            pg.click("#sh button:has-text('Close')")
            get("/act?p=0&uc=venture")           # a fork: the Me tab asks
            pg.evaluate("setMe(0)")
            tab("me")
            pg.wait_for_selector("#mev:has-text('pick the next room')")
            shot("3c-undercity-me")
            pg.click("#mev button:has-text('Go to Stash')")
            pg.wait_for_timeout(300)
            p0 = json.loads(get("/state"))["players"][0]
            assert p0["uc"] == 6 and p0["up"] == 0
            get("/act?newgame=1")
            pg.evaluate("setMe(-1)")
            tab("table")

            # Me
            tab("me")
            pg.locator("#mev button").first.click()     # pick seat 1
            pg.wait_for_selector("#mev .card")

            # Picking a top-row seat asks how this phone shows the table
            pg.wait_for_selector("#sh:has-text('Table view')")
            shot("4a-rotate-ask")
            pg.click("#sh button:has-text('My side')")
            assert not pg.locator("#sheet").is_visible()
            assert pg.evaluate("rot") == "me" and pg.evaluate("localStorage.getItem('knobbyRot')") == "me"
            tab("table")
            def box(k): return bbox(pg.locator("#tbl .t").nth(k))
            # 4 seats turned round: seat 1 (mine) bottom right, seat 3 top left, still clockwise
            assert box(0)["y"] > box(2)["y"] and box(0)["x"] > box(2)["x"] and box(1)["y"] > box(3)["y"], (box(0), box(2))
            assert "Your side" in pg.inner_text("#rotb")
            st = bbox(pg.locator("#strip"))
            assert box(2)["y"] < st["y"] < box(0)["y"]
            shot("4b-rotated")
            side(0, "left")                             # taps still land on the right seat
            assert json.loads(get("/state"))["players"][0]["life"] == 39
            side(0, "right")
            assert json.loads(get("/state"))["players"][0]["life"] == 40
            pg.click("#rotb button")                    # Rotate table: back to standard
            pg.wait_for_timeout(200)
            assert pg.evaluate("rot") == "std" and box(0)["y"] < box(2)["y"] and "Standard" in pg.inner_text("#rotb")
            pg.click("#rotb button")                    # and turned round by hand
            pg.wait_for_timeout(200)
            assert pg.evaluate("rot") == "flip" and box(0)["y"] > box(2)["y"] and "Turned round" in pg.inner_text("#rotb")
            # "My side": a bottom-row seat or an end seat stays standard; by hand turns any table
            assert pg.evaluate("""()=>{const m=me,r=rot,o=[];rot='me';
              me=2;o.push(rotOn(LY(4),4));me=0;o.push(rotOn(LY(4),4));
              S.odd=0;me=2;o.push(rotOn(LY(5),5));S.odd=1;me=4;o.push(rotOn(LY(5),5));me=0;o.push(rotOn(LY(5),5));
              rot='flip';me=2;S.odd=0;o.push(rotOn(LY(5),5));o.push(rotOn(LY(1),1));S.odd=0;me=m;rot=r;return o}""") \
                == [False, True, False, False, True, True, False]
            # end seats are never asked; "This is me" on a sheet asks too
            assert pg.evaluate("(S.odd=0,LY(5)[2][3])") == 240
            pg.evaluate("setRot('std')")
            pg.locator("#tbl .t").nth(1).locator(".l").click()
            pg.click("#sh button:has-text('This is me')")
            pg.wait_for_selector("#sh:has-text('Table view')")
            pg.click("#sh button:has-text('Standard')")
            assert pg.evaluate("rot") == "std" and pg.evaluate("me") == 1 and box(1)["y"] < box(2)["y"]
            pg.evaluate("setMe(0)")
            tab("me")
            pg.click("#mev .pmrow button:has-text('+5')")
            pg.wait_for_timeout(300)
            shot("4-me")

            # Game
            tab("game")
            # Group life change: -/+ set an amount (it can go below 0), Submit applies it
            G = "#p-game .sec:has(h3:text-is('Group life change')) "
            L0 = [p["life"] for p in json.loads(get("/state"))["players"]]   # seat 1 is me: opponents change
            def opp():
                return [p["life"] - L0[i] for i, p in enumerate(json.loads(get("/state"))["players"])]
            pg.click(G + "button:text-is('Opponents')")
            pg.click(G + "button:has-text('Submit +1')")
            pg.wait_for_timeout(300)
            assert opp() == [0, 1, 1, 1], opp()
            pg.click(G + "button:text-is('−1')")
            pg.click(G + "button:text-is('−1')")         # +1 -> 0 -> -1
            pg.click(G + "button:text-is('−5')")         # -6
            assert pg.inner_text(G + ".num") == "−6"
            pg.click(G + "button:has-text('Submit −6')")
            pg.wait_for_timeout(300)
            assert opp() == [0, -5, -5, -5], opp()
            for _ in range(25):
                pg.click(G + "button:text-is('−5')")
            assert pg.inner_text(G + ".num") == "−99"     # stops at -99
            for _ in range(20):
                pg.click(G + "button:text-is('+5')")
            assert pg.inner_text(G + ".num") == "+1"
            pg.click(G + "button:text-is('−1')")         # 0: Submit does nothing
            pg.click(G + "button:has-text('Submit 0')")
            pg.wait_for_timeout(300)
            assert opp() == [0, -5, -5, -5], opp()
            # someone else's damage: P3 (seat 3) does 3 to his opponents, sent from this phone (seat 1)
            WHO = G + ".row:has(span.lbl:text-is('Who:')) button.sel"
            def pick(n):
                pg.click(G + ".row:has(span.lbl:text-is('Who:')) button:text-is('%s')" % n)
            for _ in range(3):
                pg.click(G + "button:text-is('−1')")
            pick("P3")
            pg.click(G + "button:text-is('Opponents of P3')")
            assert "Hits: P1, Ann, P4" in pg.inner_text(G)
            shot("5a-group-who")
            pg.click(G + "button:has-text('Submit −3')")
            pg.wait_for_timeout(400)
            assert opp() == [-3, -8, -5, -8], opp()
            assert pg.locator(WHO).inner_text() == "P3"            # stays on the last one picked
            pick("Ann")
            pg.click(G + "button:text-is('Everyone but Ann')")
            pg.click(G + "button:has-text('Submit −3')")
            pg.wait_for_timeout(400)
            assert opp() == [-6, -8, -8, -11], opp()
            # with the Turn Tracker running, Who follows whose turn it is
            get("/act?tracker=1")                  # P1's turn
            get("/act?pass=1")                     # Ann's turn
            pg.wait_for_function("S.active==1")
            pg.wait_for_timeout(200)
            assert pg.locator(WHO).inner_text() == "▶ Ann"
            pick("P4")                             # a pick lasts until the turn passes
            pg.click(G + "button:has-text('Submit')")
            pg.wait_for_timeout(400)
            assert pg.locator(WHO).inner_text() == "P4"
            get("/act?pass=1")
            pg.wait_for_function("S.active==2")
            pg.wait_for_timeout(200)
            assert pg.locator(WHO).inner_text() == "▶ P3"
            # Me tab's Drain / group picks this phone's seat, even on someone else's turn
            tab("me")
            pg.click("#mev button:has-text('Drain / group')")
            pg.wait_for_timeout(300)
            assert pg.locator(WHO).inner_text() == "★ P1"
            assert pg.locator(G + "button.sel:text-is('Opponents')").count() == 1
            get("/act?timer=stop")                 # turns off: back to this phone's seat
            get("/act?tracker=0")
            pg.wait_for_function("!S.tracker")
            pick("P4")
            get("/act?tracker=0")
            pg.wait_for_timeout(1300)
            assert pg.locator(WHO).inner_text() == "P4"            # no turns: the pick stays
            pick("★ P1")
            pg.click(G + "button:text-is('Opponents')")
            for _ in range(4):
                pg.click(G + "button:text-is('+1')")
            pg.click("#p-game button:has-text('Random first player')")
            pg.wait_for_timeout(2500)
            assert "goes first" in pg.inner_text("#gres")
            shot("5-game")

            # Tools
            tab("tools")
            pg.click("#p-tools button:has-text('Roll')")
            pg.wait_for_timeout(2500)
            assert "d20:" in pg.inner_text("#res")
            assert "Planechase" not in pg.inner_text("#p-tools")     # moved to the Table tab
            shot("6-tools")

            # Planechase: off by default; turned on in Setup it shows on the Table under Turn
            tab("table")
            assert not pg.locator("#p-plane").is_visible()
            tab("setup")
            pg.click("#p-setup .row:has(span.lbl:text-is('Planechase (on the Table tab)')) button")
            pg.wait_for_selector("#p-setup .row:has(span.lbl:text-is('Planechase (on the Table tab)')) button:text-is('On')")
            assert json.loads(get("/state"))["pce"] == 1
            tab("table")
            pg.wait_for_selector("#p-plane #pc .plane")
            pb = bbox(pg.locator("#p-plane"))
            assert pb["y"] > bbox(pg.locator("#p-turn"))["y"]      # under the Turn section
            # How to play: closed at first, stays open through the 5 s refresh
            assert not pg.locator("#pchow ul").is_visible()
            pg.click("#pchow summary")
            pg.wait_for_timeout(5500)
            assert pg.locator("#pchow ul").is_visible() and "first roll each turn is free" in pg.inner_text("#pchow")
            shot("6b-planechase-how-to")
            pg.click("#pchow summary")
            # a real die: tap what it shows; the cost goes up
            get("/act?plane=new")
            get("/act?plane=cost0")
            assert pg.locator("#rdie").count() == 0
            pg.click("#pc button:has-text('Real die')")
            assert pg.locator("#pc button:has-text('Roll (cost')").count() == 0
            pg.click("#rdie button:has-text('Blank')")
            pg.wait_for_selector("#pc:has-text('This roll costs 1')")
            pg.click("#rdie button:has-text('Chaos')")
            pg.wait_for_selector("#pc:has-text('This roll costs 2')")
            assert "CHAOS!" in pg.inner_text("#pc .res")
            shot("6d-real-die")
            pg.reload()                                  # this phone remembers it
            pg.wait_for_selector("#rdie")
            pg.click("#rdie button:has-text('Planeswalk')")
            pg.wait_for_function("document.querySelector('#pc .res').textContent.includes('Planeswalked from')||document.querySelector('#pc .res').textContent.includes('two planes')")
            assert json.loads(get("/plane"))["cost"] == 3
            pg.click("#pc button:has-text('App rolls')")
            pg.wait_for_selector("#pc button:has-text('Roll (cost 3)')")
            # each card links to its printed card on Scryfall
            names = [c["name"] for c in json.loads(get("/plane"))["cards"]]
            links = pg.locator("#pc .plane a:has-text('Show full card')")
            assert links.count() == len(names)
            for k, n in enumerate(names):
                q = urllib.parse.parse_qs(urllib.parse.urlparse(links.nth(k).get_attribute("href")).query)["q"]
                assert q == ['!"%s" s:opca include:extras' % n], q
            q = pg.evaluate("""()=>{const d=document.createElement('div');d.innerHTML=`<a href="${esc(PSF("Norn's Dominion"))}">x</a>`;return d.firstChild.href;}""")
            assert urllib.parse.parse_qs(urllib.parse.urlparse(q).query)["q"] == ['!"Norn\'s Dominion" s:opca include:extras'], q
            links.first.click()
            assert "Printed <b>text</b>." in card_open(names[0])
            pg.wait_for_function("document.querySelector('.cvi img').naturalWidth==488")
            pic = pg.locator(".cvi").bounding_box()
            assert pic["width"] > pic["height"]          # planes are sideways: turned to read
            pg.wait_for_timeout(5500)                    # stays through Planechase's refresh
            pg.screenshot(path=os.path.join(shots, "6c-plane-card.png")) if shots else None
            card_close()
            pg.click("#pc button:has-text('Counters')")
            pg.wait_for_timeout(300)
            shot("6a-table-planechase")
            tab("me")
            assert not pg.locator("#p-plane").is_visible()      # Table tab only
            assert get("/_reboot") == "ok" and json.loads(get("/state"))["pce"] == 1   # it's a saved setting
            tab("setup")
            pg.click("#p-setup .row:has(span.lbl:text-is('Planechase (on the Table tab)')) button")
            pg.wait_for_timeout(300)
            tab("table")
            assert not pg.locator("#p-plane").is_visible() and json.loads(get("/state"))["pce"] == 0

            # Results ask first: Cancel leaves it, OK sets it, the one already set asks nothing
            tab("game")
            res = lambda: json.loads(get("/state"))["players"][1]["r"]
            won = pg.locator("#p-game .row:has(> button:text-is('Clear'))").nth(1).locator("button:text-is('Won')")
            ok[0] = False; asked.clear()
            won.click(); pg.wait_for_timeout(400)
            assert res() == 0 and len(asked) == 1 and "Won" in asked[0], asked
            ok[0] = True
            won.click(); pg.wait_for_timeout(400)
            assert res() == 3
            asked.clear(); won.click(); pg.wait_for_timeout(300)
            assert not asked and res() == 3
            ok[0] = False                      # Scooped from the seat's sheet, cancelled
            pg.evaluate("sheet(1)"); pg.wait_for_timeout(300)
            pg.click("#sheet button:text-is('Scooped')"); pg.wait_for_timeout(400)
            assert res() == 3 and "now: Won" in asked[-1], asked
            ok[0] = True
            pg.click("#sheet button:text-is('None')"); pg.wait_for_timeout(400)   # clearing doesn't ask
            assert res() == 0
            pg.evaluate("closeS()")

            # Odd player sits: with 5 players the seating screen offers the four places;
            # Left end puts the full-height seat on the left and the turn strip beside it
            get("/act?newgame=1&np=5&life=40")
            tab("table")
            pg.wait_for_function("document.querySelectorAll('#tbl .t').length==5")
            def boxes():     # all five at once (the table redraws every second)
                pg.wait_for_timeout(400)
                return pg.evaluate("[...document.querySelectorAll('#tbl .t')].map(e=>{const r=e.getBoundingClientRect();return {x:r.x,y:r.y,width:r.width,height:r.height}})")
            tb = bbox(pg.locator("#tbl"))
            assert abs(boxes()[2]["x"] + boxes()[2]["width"] - (tb["x"] + tb["width"])) < 2    # seat 3: right end
            tab("setup")
            assert "Table ends" in pg.inner_text("#p-setup")
            pg.click("#p-setup button:has-text('Seat players')")
            pg.wait_for_selector("#sheet .row:has(span.lbl:text-is('Table ends'))")
            assert "Extra seat" not in pg.inner_text("#sheet")     # one end: the long sides are even
            shot("7b-seating-odd")
            pg.click("#sheet button:text-is('Left end')")
            pg.wait_for_selector("#sheet button.sel:text-is('Left end')")
            assert json.loads(get("/state"))["odd"] == 1
            m = [bbox(pg.locator("#sheet .smap button").nth(k)) for k in range(5)]
            assert m[4]["x"] < m[0]["x"] and m[4]["height"] > m[0]["height"] * 1.5     # seat 5 tall, on the left
            pg.click("#sheet button:text-is('Done')")
            pg.wait_for_timeout(400)
            bx = boxes()
            assert abs(bx[4]["x"] - tb["x"]) < 2 and bx[4]["height"] > bx[0]["height"] * 1.5, bx
            sb = bbox(pg.locator("#strip"))
            assert abs(sb["x"] - (bx[4]["x"] + bx[4]["width"])) < 2 and abs(sb["x"] + sb["width"] - (tb["x"] + tb["width"])) < 2, (sb, bx[4])
            shot("1c-table-odd-left")
            tab("setup")
            pg.click("#p-setup button:text-is('No ends')")       # 3 along the top, 2 along the bottom
            pg.wait_for_selector("#p-setup button.sel:text-is('No ends')")
            pg.wait_for_selector("#p-setup button.sel:text-is('Top side')")
            assert json.loads(get("/state"))["odd"] == 2
            tab("table")
            bx = boxes()
            assert all(abs(x["y"] - bx[0]["y"]) < 2 for x in bx[:3]) and all(x["y"] > bx[0]["y"] + 10 for x in bx[3:]), bx
            sb = bbox(pg.locator("#strip"))
            assert abs(sb["width"] - tb["width"]) < 2
            shot("1d-table-odd-top")
            # Even count, both ends: 6 = 1 left, 2 top, 1 right, 2 bottom; the turn strip between the ends
            get("/act?newgame=1&np=6&life=40")
            pg.wait_for_timeout(1200)
            tab("setup")
            assert "Odd player sits" not in pg.inner_text("#p-setup")
            pg.click("#p-setup button:text-is('Both ends')")
            pg.wait_for_selector("#p-setup button.sel:text-is('Both ends')")
            assert json.loads(get("/state"))["even"] == 1 and json.loads(get("/state"))["odd"] == 2
            tab("table")
            pg.wait_for_function("document.querySelectorAll('#tbl .t').length==6")
            bx = boxes()
            assert abs(bx[2]["x"] + bx[2]["width"] - (tb["x"] + tb["width"])) < 2 and bx[2]["height"] > bx[0]["height"] * 1.5, bx   # seat 3: right end
            assert abs(bx[5]["x"] - tb["x"]) < 2 and bx[5]["height"] > bx[0]["height"] * 1.5, bx    # seat 6: left end
            sb = bbox(pg.locator("#strip"))
            assert abs(sb["x"] - (bx[5]["x"] + bx[5]["width"])) < 2 and abs(sb["x"] + sb["width"] - bx[2]["x"]) < 2, (sb, bx)
            shot("1e-table-even-both-ends")
            # One end with 6: the long sides are uneven, so it asks where the extra seat goes
            tab("setup")
            pg.click("#p-setup button:text-is('Right end')")
            pg.wait_for_selector("#p-setup button.sel:text-is('Top side')")
            pg.click("#p-setup button:text-is('Bottom side')")
            pg.wait_for_selector("#p-setup button.sel:text-is('Bottom side')")
            assert json.loads(get("/state"))["even"] == 3
            tab("table")
            bx = boxes()
            assert sum(1 for x in bx if abs(x["y"] - bx[0]["y"]) < 2 and x["height"] < bx[0]["height"] * 1.5) == 2, bx   # 2 along the top
            get("/act?opt=os&v=0"); get("/act?opt=es&v=0"); get("/act?newgame=1&np=4&life=40")
            pg.wait_for_timeout(1200)

            # Setup: Device section, then a new game with 6 players
            tab("setup")
            pg.wait_for_selector("#p-setup h3:has-text('Device')")
            assert "MTG-Mini-TEST" in pg.inner_text("#p-setup")
            assert "Shown on display" not in pg.inner_text("#p-setup")
            assert "Chip temperature" in pg.inner_text("#p-setup") and "47 °C" in pg.inner_text("#p-setup")
            shot("7-setup")
            plus = pg.locator("#p-setup .row:has(span.lbl:text-is('Players')) button:has-text('+')")
            plus.click()
            plus.click()
            pg.click("#p-setup button:has-text('Start new game')")
            pg.wait_for_timeout(500)
            assert get("/state").count('"name"') == 6

            # Seating opens by itself: type a name, tap its seat
            def names():
                return [p["name"] for p in json.loads(get("/state"))["players"]]
            seat = lambda i: pg.locator(".smap button").nth(i)
            pg.wait_for_selector(".smap")
            assert pg.locator(".smap button").count() == 6
            for i in range(6):                  # start from empty seats
                if names()[i] != "P%d" % (i + 1):
                    pg.click("#sh button:has-text('Clear all seats')")
                    pg.wait_for_timeout(500)
                    break
            assert names() == ["P1", "P2", "P3", "P4", "P5", "P6"], names()
            pg.fill("#nmi", "Alice")
            pg.click("#sh button:has-text('Add')")
            assert "Tap the seat for" in pg.inner_text("#swt")
            seat(2).click()
            pg.wait_for_timeout(500)
            assert names()[2] == "Alice", names()
            shot("8a-seating")
            # a saved name: Bob, typed once, then picked from the list
            pg.fill("#nmi", "Bob")
            pg.press("#nmi", "Enter")
            seat(0).click()
            pg.wait_for_timeout(500)
            assert names()[0] == "Bob", names()
            # move Alice to an empty seat: her old seat empties
            seat(2).click()
            seat(4).click()
            pg.wait_for_timeout(500)
            assert names()[2] == "P3" and names()[4] == "Alice", names()
            # Bob onto Alice's seat: they swap
            pg.click("#sh .row button:text-is('Bob')")
            seat(4).click()
            pg.wait_for_timeout(500)
            assert names()[0] == "Alice" and names()[4] == "Bob", names()
            assert pg.inner_text(".smap button >> nth=0").endswith("Alice")
            pg.click("#sh button:has-text('Done')")
            pg.wait_for_timeout(300)
            assert not pg.is_visible("#sh")
            # Me tab: move my player to another seat (not take over someone)
            get("/act?p=0&team=1")              # Alice is on team A
            life0 = json.loads(get("/state"))["players"][0]["life"]
            get("/act?p=0&d=-4")                # and down 4 life
            tab("me")
            pg.evaluate("setMe(-1)")
            pg.click("#mev button:text-is('Alice')")
            pg.click("#sh button:has-text('Standard')")      # the table-view question
            pg.click("#mev button:has-text('Move to another seat')")
            seat(3).click()                     # an empty seat
            pg.wait_for_timeout(700)
            st = json.loads(get("/state"))["players"]
            assert st[3]["name"] == "Alice" and st[3]["tm"] == 1, st[3]
            assert st[3]["life"] == life0 - 4 and st[0]["life"] == life0, (st[3], st[0])   # life moves too
            assert st[0]["name"] == "P1" and st[0]["tm"] == 0, st[0]
            assert pg.evaluate("me") == 3       # this phone follows to the new seat
            pg.click("#mev button:has-text('Move to another seat')")
            seat(4).click()                     # Bob's seat: they swap
            pg.wait_for_timeout(700)
            assert names()[4] == "Alice" and names()[3] == "Bob", names()
            assert pg.evaluate("me") == 4
            assert "Alice" in pg.inner_text("#mev .card .nm")
            pg.click("#mev button:has-text(\"I'm not this player\")")
            pg.wait_for_selector("#mev h3:has-text('Which seat is yours?')")

            # it's also under Setup > Seats
            tab("setup")
            pg.click("#p-setup button:has-text('Seat players')")
            pg.wait_for_selector(".smap")
            pg.click("#sh button:has-text('Done')")
            tab("table")
            pg.wait_for_timeout(300)
            assert pg.locator("#tbl .t").count() == 6
            shot("8-six")

            # Setup: reset player stats, forget saved names (each asks first)
            get("/act?p=0&result=3")
            tab("setup")
            pg.evaluate("lists().then(drawSetup)")
            pg.wait_for_selector("#p-setup button:has-text('Reset player stats')")
            names0 = json.loads(get("/lists"))["names"]
            assert len(names0) >= 2 and pg.locator("#p-setup .sec:has(h3:text-is('Saved names')) button:has-text('✎')").count() == len(names0)
            shot("7c-setup-reset")
            ok[0] = False                                   # Cancel: nothing changes
            pg.click("#p-setup button:has-text('Reset player stats')")
            pg.wait_for_timeout(300)
            assert json.loads(get("/lists"))["stats"] != []
            ok[0] = True
            n = len(asked)
            pg.click("#p-setup button:has-text('Reset player stats')")
            pg.wait_for_selector("#p-setup:has-text('No results saved yet')")
            assert json.loads(get("/lists"))["stats"] == [] and "Reset player stats" in asked[n]
            assert not pg.is_visible("#p-setup button:has-text('Reset player stats')")
            # a saved name's menu: Rename (seat follows), then Forget
            old = names0[0]
            seat_of = [p["name"] for p in json.loads(get("/state"))["players"]].index(old)
            pg.click("#p-setup .sec:has(h3:text-is('Saved names')) button:has-text('%s ✎')" % old)
            pg.wait_for_selector("#sni")
            shot("7e-saved-name")
            pg.fill("#sni", "P3")                       # an empty-seat name: refused
            pg.click("#sh button:has-text('Rename')")
            pg.wait_for_selector("#snr:has-text('empty-seat')")
            pg.fill("#sni", old + "z")
            pg.click("#sh button:has-text('Rename')")
            pg.wait_for_selector("#sheet", state="hidden")
            pg.wait_for_timeout(300)
            assert json.loads(get("/lists"))["names"][0] == old + "z"
            assert json.loads(get("/state"))["players"][seat_of]["name"] == old + "z"
            assert pg.locator("#p-setup .sec:has(h3:text-is('Saved names')) button:has-text('%sz ✎')" % old).count() == 1
            pg.click("#p-setup .sec:has(h3:text-is('Saved names')) button:has-text('%sz ✎')" % old)
            pg.click("#sh button:has-text('Forget this name')")       # forget one
            pg.wait_for_selector("#sheet", state="hidden")
            pg.wait_for_timeout(300)
            assert json.loads(get("/lists"))["names"] == names0[1:] and (old + "z") in asked[-1]
            assert pg.locator("#p-setup .sec:has(h3:text-is('Saved names')) button:has-text('✎')").count() == len(names0) - 1
            seated = [p["name"] for p in json.loads(get("/state"))["players"]]
            pg.click("#p-setup button:has-text('Clear all saved names')")
            pg.wait_for_selector("#p-setup:has-text('No saved names')")
            assert json.loads(get("/lists"))["names"] == []
            assert [p["name"] for p in json.loads(get("/state"))["players"]] == seated   # seats keep theirs
            shot("7d-setup-cleared")
            tab("table")

            # GitHub links under Firmware updates (Setup only)
            tab("setup")
            pg.wait_for_selector("#ghl a")
            hrefs = pg.eval_on_selector_all("#ghl a", "a=>a.map(x=>x.href)")
            assert hrefs == ["https://github.com/test/mtg-esp-mini", "https://github.com/test/mtg-esp-mini/releases"], hrefs
            assert pg.eval_on_selector_all("#ghl a", "a=>a.every(x=>x.target=='_blank')")
            tab("table")
            assert not pg.is_visible("#ghl a")

            # Firmware update, the device offline: this phone fetches it
            tab("setup")
            def fake_github(route):
                if route.request.url.endswith("latest.json"):
                    route.fulfill(status=200, content_type="application/json",
                                  headers={"Access-Control-Allow-Origin": "*"},
                                  body='{"version":"0.2.0","update":"mtg-esp-mini-v0.2.0-update.bin"}')
                else:
                    route.fulfill(status=200, content_type="application/octet-stream",
                                  headers={"Access-Control-Allow-Origin": "*"}, body=b"\xe9" * 4096)
            pg.route("https://test.github.io/**", fake_github)
            pg.click("#p-ota button:has-text('Check for updates')")
            pg.wait_for_selector("#ota:has-text('Version 0.2.0 is available')")
            shot("9-update-offer")
            pg.click("#ota button:has-text('Install')")
            pg.wait_for_selector("#ota:has-text('now running version 0.2.0')", timeout=15000)
            pg.unroute("https://test.github.io/**")

            def recheck():
                get("/_setver?v=0.1.0")
                tab("table")
                tab("setup")
                pg.wait_for_timeout(500)
                pg.click("#p-ota button:has-text('Check for updates')")

            # On home Wi-Fi: the device downloads it from GitHub itself
            get("/_otacheck?" + urllib.parse.quote('{"cur":"0.1.0","online":true,"latest":"0.2.0","newer":true,"size":1300000,"slot":1966080}'))
            recheck()
            pg.wait_for_selector("#ota:has-text('download it from GitHub')")
            pg.click("#ota button:has-text('Install')")
            pg.wait_for_selector("#ota:has-text('now running version 0.2.0')", timeout=15000)

            # Too big for the update slot: USB only, nothing offered
            get("/_otacheck?" + urllib.parse.quote('{"cur":"0.1.0","online":true,"latest":"0.2.0","newer":true,"size":2100000,"slot":1966080,"toobig":true}'))
            recheck()
            pg.wait_for_selector("#ota:has-text('too big')")
            assert "-full.bin" in pg.inner_text("#ota") and pg.locator("#ota button").count() == 0

            # Low on memory: the phone does it, and says why
            get("/_otacheck?" + urllib.parse.quote('{"cur":"0.1.0","online":true,"lowmem":true}'))
            pg.route("https://test.github.io/**", fake_github)
            recheck()
            pg.wait_for_selector("#ota:has-text('short on memory')")
            pg.click("#ota button:has-text('Install')")
            pg.wait_for_selector("#ota:has-text('now running version 0.2.0')", timeout=15000)
            pg.unroute("https://test.github.io/**")
            # Online, but nothing released yet: say so, offer the file picker
            get("/_otacheck?" + urllib.parse.quote('{"cur":"0.1.0","online":true,"latest":"","err":"GitHub answered 404","norelease":true}'))
            recheck()
            pg.wait_for_selector("#ota input[type=file]")
            assert "No update is published" in pg.inner_text("#ota")
            # same when only the phone gets GitHub's 404
            get("/_otacheck?" + urllib.parse.quote('{"cur":"0.1.0","online":false}'))
            pg.route("https://test.github.io/**", lambda r: r.fulfill(status=404, body="not found",
                     headers={"Access-Control-Allow-Origin": "*"}))
            recheck()
            pg.wait_for_selector("#ota input[type=file]")
            assert "No update is published" in pg.inner_text("#ota")
            pg.unroute("https://test.github.io/**")

            # Nobody can reach GitHub: link plus file picker
            get("/_setver?v=0.1.0")
            tab("table")
            tab("setup")
            pg.wait_for_timeout(500)
            pg.route("https://test.github.io/**", lambda r: r.abort())
            pg.click("#p-ota button:has-text('Check for updates')")
            pg.wait_for_selector("#ota input[type=file]")
            assert "downloads page" in pg.inner_text("#ota")
            shot("10-update-manual")
            pg.wait_for_timeout(1500)          # redraws must not remove the picker
            fw = os.path.join(HERE, "fake-update.bin")
            with open(fw, "wb") as f:
                f.write(b"\xe9" * 4096)
            pg.set_input_files("#ota input[type=file]", fw)
            pg.wait_for_selector("#ota:has-text('now running version 0.2.0')", timeout=15000)
            os.remove(fw)                      # (only now: the browser reads it while sending)

            # Setup > Device: Check free memory shows the board's numbers and stays shown
            tab("setup")
            pg.click("#p-setup button:has-text('Check free memory')")
            pg.wait_for_selector("#memv:has-text('183 KB free')")
            assert "largest piece 108 KB" in pg.inner_text("#memv") and "Enough for updates" in pg.inner_text("#memv")
            pg.wait_for_timeout(5500)                      # the Device section redraws every 5 s
            assert "183 KB free" in pg.inner_text("#memv")
            shot("13-free-memory")

            # Two games: off by default, no switch at the top
            def jst(g=0):
                return json.loads(get("/state" + ("?g=1" if g else "")))
            tab("table")
            assert pg.locator("#gsw button").count() == 0
            a_before = [p["life"] for p in jst()["players"]]
            a_names = [p["name"] for p in jst()["players"]]
            tab("setup")
            # Cancel on "Start Game B" turns it off again; A untouched
            pg.click("button[onclick^=gameB]")
            pg.wait_for_selector("#sh:has-text('Start Game B')")
            pg.click("#sh button:has-text('Cancel')")
            pg.wait_for_timeout(800)
            assert jst()["two"] is False and pg.evaluate("G") == 0
            # turning Game B on: this phone moves to B, picks players, then seats them
            pg.click("button[onclick^=gameB]")
            pg.wait_for_selector("#sh:has-text('Start Game B')")
            assert pg.inner_text("#gsw button.on") == "Game B"
            shot("11-start-game-b")
            for _ in range(3):
                pg.click("#sh button:has-text('−')")         # 4 -> 1, stops at 1
            pg.click("#sh button:has-text('+')"); pg.click("#sh button:has-text('+')")
            pg.click("#sh button:has-text('Next: seat players')")
            pg.wait_for_selector("#sh :text('Seat players')")
            assert len(jst(1)["players"]) == 3 and jst(1)["two"] is True
            assert [p["life"] for p in jst()["players"]] == a_before            # Game A untouched
            assert [p["name"] for p in jst()["players"]] == a_names
            pg.click("#sh button:has-text('Done')")
            pg.wait_for_timeout(300)
            # back in Setup on B: New game says which game it's for
            tab("setup")
            assert "New game — Game B" in pg.inner_text("#p-setup")
            pg.evaluate("draft=null")
            get("/act?g=1&newgame=1&np=6&life=40")         # (6 seats in B for the tests below)
            # this phone is on Game B: taps go to B, A is untouched
            tab("table")
            pg.wait_for_timeout(1200)
            assert pg.inner_text("#gsw button.on") == "Game B"
            n_b = pg.locator("#tbl .t").count()
            assert n_b == len(jst(1)["players"])
            side(0, "left"); side(0, "left"); side(1, "right")
            b_l = [p["life"] for p in jst(1)["players"]]
            assert b_l[0] == jst(1)["life0"] - 2 and b_l[1] == jst(1)["life0"] + 1, b_l
            assert [p["life"] for p in jst()["players"]] == a_before
            assert pg.evaluate("localStorage.getItem('knobbyGame')") == "1"
            shot("12-two-games-table-b")
            # "This is me" is per game
            pg.evaluate("setMe(1)")
            pg.click("#gsw button:has-text('Game A')")
            pg.wait_for_timeout(800)
            assert pg.evaluate("me") == int(pg.evaluate("localStorage.getItem('knobbyMe')") or -1)
            pg.click("#gsw button:has-text('Game B')")
            pg.wait_for_timeout(800)
            assert pg.evaluate("me") == 1
            # hotspot warning counts the players of both games
            tab("setup")
            na = len(jst()["players"])
            pg.evaluate("draft.np=%d;drawSetup()" % (10 - na))      # 10 in all: fits, no warning
            assert pg.locator("#p-setup .hwarn").count() == 0
            pg.evaluate("draft.np=%d;drawSetup()" % (11 - na))      # 11 in all: warns
            w = pg.inner_text("#p-setup .hwarn")
            assert "11 players (both games)" in w and "10 phones at most" in w, w
            get("/_sethome?ip=192.168.1.50&ssid=Smart")     # on home Wi-Fi: Setup gives the address
            pg.evaluate("dset()")
            pg.wait_for_selector("#p-setup .hwarn:has-text('192.168.1.50')", timeout=8000)
            shot("3g-setup-home-both-games")
            get("/_sethome")
            pg.evaluate("draft=null;dset()")
            # the address shows the game: /game/B now; /game/A opens game A
            assert pg.evaluate("location.pathname") == "/game/B"
            pg.goto(URL + "/game/A")
            pg.wait_for_selector("#gsw button.on")
            assert pg.inner_text("#gsw button.on") == "Game A" and pg.evaluate("G") == 0
            pg.goto(URL + "/game/b")
            pg.wait_for_selector("#gsw button.on:has-text('Game B')")
            assert pg.evaluate("location.pathname") == "/game/B"
            pg.click("#gsw button:has-text('Game A')")
            assert pg.evaluate("location.pathname") == "/game/A"
            pg.click("#gsw button:has-text('Game B')")
            pg.goto(URL + "/")                              # plain address: the game this phone used last
            pg.wait_for_selector("#gsw button.on:has-text('Game B')")
            # Game B turned off (from another phone): this one goes back to A
            get("/act?two=0")
            pg.wait_for_timeout(1500)
            assert pg.locator("#gsw button").count() == 0
            assert pg.evaluate("G") == 0 and pg.evaluate("localStorage.getItem('knobbyGame')") == "0"
            assert pg.evaluate("location.pathname") == "/game/A"
            pg.goto(URL + "/game/B")                        # B is off: /game/B shows game A
            pg.wait_for_selector("#nav button")
            pg.wait_for_timeout(1200)
            assert pg.evaluate("G") == 0 and pg.evaluate("location.pathname") == "/game/A"
            # turning it off here asks first; Cancel keeps it
            get("/act?two=1")
            pg.wait_for_timeout(1500)
            ok[0] = False
            pg.click("button[onclick^=gameB]")
            pg.wait_for_timeout(500)
            assert jst()["two"] is True and "Game B ends" in asked[-1]
            ok[0] = True
            pg.click("button[onclick^=gameB]")
            pg.wait_for_timeout(800)
            assert jst()["two"] is False

            # Add a player mid-game (Game tab): tap the seat on the bigger table, name, life;
            # everyone from that seat on moves one along with their life
            get("/act?newgame=1&np=5&life=40")
            for i, nm in enumerate(["Ann", "Bob", "Cy", "Dee", "Eli"]):
                get("/act?p=%d&name=%s" % (i, nm))
            get("/act?p=3&d=-3")
            get("/act?opt=es&v=0")
            pg.wait_for_timeout(1200)
            pg.evaluate("setMe(3)")             # this phone is Dee (seat 4)
            st = json.loads(get("/state"))
            before = [(p["name"], p["life"]) for p in st["players"]]
            tab("game")
            pg.click("#p-game button:has-text('+ Add a player')")
            pg.wait_for_selector("#sheet .smap")
            assert pg.locator("#sheet .smap button").count() == 6
            assert pg.inner_text("#sheet .smap button.sel").endswith("New player")     # at the end to start with
            assert "Turn order: after Eli, before Ann" in pg.inner_text("#sheet")
            pg.locator("#sheet .smap button").nth(2).click()      # between Bob and Cy
            pg.wait_for_selector("#sheet button:has-text('Add player at seat 3')")
            assert "Turn order: after Bob, before Cy" in pg.inner_text("#sheet")
            assert "Table ends" in pg.inner_text("#sheet")        # for 6 players
            pg.click("#sheet button:text-is('Both ends')")         # the preview follows
            pg.wait_for_selector("#sheet button.sel:text-is('Both ends')")
            m = [bbox(pg.locator("#sheet .smap button").nth(k)) for k in range(6)]
            assert m[5]["height"] > m[0]["height"] * 1.5 and m[2]["height"] > m[0]["height"] * 1.5, m
            assert pg.inner_text("#sheet .smap button.sel").endswith("New player")      # still seat 3
            pg.fill("#api", "Flo")
            assert pg.inner_text("#apn") == "Flo"
            pg.click("#sheet button:text-is('−5')")
            assert pg.inner_text("#apl") == str(st["life0"] - 5)
            shot("5b-add-player")
            pg.click("#sheet button:has-text('Add player at seat 3')")
            pg.wait_for_timeout(800)
            st = json.loads(get("/state"))
            after = [(p["name"], p["life"]) for p in st["players"]]
            assert after == before[:2] + [("Flo", 35)] + before[2:], after
            assert st["even"] == 1
            assert pg.evaluate("me") == 4 and "Dee" in pg.inner_text("#p-game")      # this phone is still Dee
            # another phone adds a player before Dee: this phone follows Dee by name
            get("/act?addseat=0&name=Gus")
            pg.wait_for_timeout(1500)
            assert pg.evaluate("me") == 5
            tab("me")
            assert "Dee" in pg.inner_text("#mev .card .nm")
            # a name already at the table is refused; a full table has no Add button
            tab("game")
            pg.click("#p-game button:has-text('+ Add a player')")
            pg.fill("#api", "ann")
            pg.click("#sheet button:has-text('Add player at seat')")
            assert "already at the table" in asked[-1] and len(json.loads(get("/state"))["players"]) == 7
            pg.click("#sheet button:text-is('Cancel')")
            for _ in range(3):
                get("/act?addseat=7")
            pg.wait_for_timeout(1200)
            assert pg.locator("#p-game button:has-text('+ Add a player')").count() == 0
            assert pg.locator("#p-game button:has-text('Table full')").count() == 1
            tab("setup")
            assert pg.locator("#p-setup button:has-text('Table full')").count() == 1
            b.close()
    finally:
        srv.terminate()
    if errors:
        print("\n".join(errors))
        sys.exit(1)
    print("phone page ok")


if __name__ == "__main__":
    main()
