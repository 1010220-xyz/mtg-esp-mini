/* MTG-ESP Mini: the phone page. Started as a copy of MTG-ESP's page
   (knobby_web.cpp) so both look and work the same; changes: no display
   settings (Setup > Device instead), Interplanar Tunnel picks here,
   seating screen, Undercity, custom counters, card lookup (Scryfall, with matches while typing),
   two games on one board (Game A / Game B switch at the top),
   commander history (Played before, on the Commander screen),
   commanders picked from Scryfall's list,
   adding a player mid-game, table ends for any player count.
   The Android app (android/) serves this same page with window.APP set:
   it leaves out the board-only parts (Wi-Fi page, chip, firmware). */
#ifndef MINI_PAGE_H
#define MINI_PAGE_H

static const char PAGE[] = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<link rel="icon" type="image/png" href="/icon.png"><link rel="apple-touch-icon" href="/icon.png">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="MTG-ESP">
<title>MTG-ESP Mini</title><style>
*{box-sizing:border-box}
/* taps are taps: no double-tap zoom (fast +1 +1 taps zoomed in); pinch zoom still works */
html,body,button,input,select,.t,.o{touch-action:manipulation}
body{margin:0;background:#0d0d12;color:#fff;font-family:-apple-system,Segoe UI,Roboto,sans-serif;-webkit-user-select:none;user-select:none}
header{display:flex;justify-content:space-between;align-items:center;padding:8px 12px;background:#15151f}
header b{font-size:17px}header a{color:#80cbc4;font-size:14px;text-decoration:none}
nav{display:flex;gap:4px;padding:6px 6px 0;background:#15151f;position:sticky;top:0;z-index:3}
nav button{flex:1;border-radius:10px 10px 0 0;padding:9px 0;font-size:14px;background:#22222f}
nav button.on{background:#2e6b8a}
#tbl{position:relative;margin:6px auto;width:98%}
/* #top holds the title row and the tabs. Phone on its side: both share one slim row, so the table gets the height (LAND in the script is the same test) */
#top{display:contents}#hl{display:flex;gap:16px}#hl a{padding:4px 0;white-space:nowrap}header b{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}#gsw{white-space:nowrap}
/* small phone with Game A / Game B showing: they take the title's place */
@media(max-width:430px){header b:has(+#gsw:not(:empty)){display:none}}
@media(orientation:landscape) and (max-height:520px) and (min-width:560px){
#top{display:flex;align-items:stretch;position:sticky;top:0;z-index:3;background:#15151f}
nav{flex:1;order:1;position:static;padding:4px 0 0 6px}nav button{padding:6px 0}
header{order:2;padding:0 12px;gap:12px}header b{display:none}#gsw button{padding:4px 10px}
#tbl{margin:3px auto}.t{--nh:26px!important}.card .big{font-size:min(36vw,38vh)}}
.t{position:absolute;border:1px solid #000;overflow:hidden;display:flex;flex-direction:column;align-items:center;justify-content:center}
.t.out{opacity:.35}.t.me{box-shadow:inset 0 0 0 3px #fff}
.t .n{position:absolute;top:3px;left:0;right:0;text-align:center;font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;padding:0 4px}
/* the number's box fits the number; at 9 life or less it stays about two digits wide (1.1em), so it's still easy to tap */
.t .l{font-weight:800;line-height:1;font-variant-numeric:tabular-nums;min-width:1.1em;text-align:center}.t .tm{font-size:12px;opacity:.9}.t .bd{font-size:10px;opacity:.85;text-align:center;padding:0 2px}
/* tap left of the life number = -1, right of it = +1, the number itself = the seat's sheet */
.t .pm{position:absolute;top:0;bottom:0;display:flex;align-items:center;font-size:26px;font-weight:700;opacity:.45;pointer-events:none;padding:0 6px}
/* the commander's name along the bottom: only the name itself is a link (Scryfall), the rest of the strip still takes -1/+1 taps */
.t .cm{position:absolute;bottom:3px;left:0;right:0;text-align:center;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;padding:0 22px;font-size:11px;pointer-events:none}
.t .cm a,.card .cm a{color:inherit;text-decoration:underline;text-underline-offset:1px;pointer-events:auto}
.t.hc{padding-bottom:16px}
/* narrow seats (6-10 players): the name may take two smaller lines */
.t.nw .cm{font-size:10px;line-height:1.3;padding:0 3px 1px;white-space:normal;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical}.t.nw.hc{padding-bottom:26px}
/* keep the faint -/+ marks level with the number when the name pushes it up */
.t.hc .pm{bottom:16px}.t.nw.hc .pm{bottom:26px}.card .cm{font-size:15px;margin-top:2px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.t .l{position:relative}
/* the shaded parts of a seat open its sheet: the name strip (--nh high) and the box behind the whole life number; the rest is -1 / +1 */
.t{--nh:34px;padding-top:var(--nh)}
.t .n{top:0;height:var(--nh);line-height:var(--nh);background:rgba(0,0,0,.2);border-bottom:1px solid rgba(0,0,0,.35)}
.t .l{z-index:0}.t .mid{position:absolute;z-index:-1;left:-.04em;right:-.04em;top:.03em;bottom:.03em;border-radius:.14em;background:rgba(0,0,0,.16)}
.t .pm{top:var(--nh)}
/* thin seats (7+ players, phone upright): the -/+ marks sit at the edges, clear of the box */
.t.th .pm{font-size:17px;padding:0 2px}
/* the total of a group of taps, just under the life number (beside it on the seat's sheet) */
.tg{position:absolute;left:50%;top:100%;transform:translateX(-50%);z-index:1;pointer-events:none;background:rgba(0,0,0,.82);color:#fff;border-radius:11px;padding:3px 9px;font-size:17px;line-height:1;font-weight:800;font-style:normal;white-space:nowrap}
.tg::after{content:attr(data-v)}.tg[data-v=""]{display:none}
.tg.bg{font-size:24px;padding:5px 14px;border-radius:17px}.tg.sd{left:100%;top:50%;transform:translateY(-50%);margin-left:12px;font-size:20px}
.t .fl{position:absolute;top:0;bottom:0;background:rgba(255,255,255,.28);pointer-events:none;animation:fl .35s forwards}
@keyframes fl{to{opacity:0}}
.bar{display:flex;align-items:center;justify-content:space-between;gap:6px;background:#15151f;border:2px solid #333;padding:0 8px;font-size:13px;white-space:nowrap}
.bar b{font-size:15px}#strip{position:absolute;left:0}
/* Game A / Game B switch (only while Setup > Two games is on) */
#gsw{display:flex;gap:4px}#gsw button{padding:6px 12px;font-size:14px;background:#22222f}#gsw button.on{background:#c77d1a}
@media(max-width:370px){header b{font-size:14px}#gsw button{padding:6px 8px;font-size:13px}}
#rotb{display:flex;align-items:center;justify-content:center;gap:10px;margin:2px 8px;font-size:13px;opacity:.85}#rotb button{padding:6px 12px;font-size:14px}
#mev{margin:6px 8px}#mev .bar{height:36px;margin-top:8px;border-radius:10px}
.card{border-radius:16px;padding:10px 10px 12px;text-align:center}.card.out{opacity:.45}
.card .nm{font-size:20px;font-weight:700;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.card .big{font-size:min(36vw,190px);font-weight:800;line-height:1;margin:4px 0}
.card .sub{font-size:14px;opacity:.9;min-height:18px}
.pmrow{display:flex;gap:8px;margin-top:8px}.pmrow button{flex:1;font-size:24px;padding:14px 0;background:rgba(0,0,0,.28);color:inherit}
#others{display:grid;grid-template-columns:repeat(auto-fill,minmax(92px,1fr));gap:6px;margin-top:8px}
.o{border-radius:10px;padding:6px 4px;text-align:center;border:1px solid #000}.o.out{opacity:.35}
.o div{font-size:13px;font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.o b{font-size:28px;line-height:1.1}
.sec{margin:10px;padding:10px;background:#15151f;border-radius:12px}
.sec h3{margin:0 0 8px;font-size:15px;color:#80cbc4}
.row{display:flex;gap:6px;flex-wrap:wrap;align-items:center;margin:4px 0}
button{border:0;border-radius:10px;background:#2a2a3e;color:#fff;font-size:15px;font-weight:600;padding:9px 12px}
button:active{background:#80cbc4;color:#000}button.go{background:#2e6b8a}button.warn{background:#5a1a1a}
button.sel{box-shadow:0 0 0 3px #fff inset}button.dim{opacity:.45}
select,input{padding:8px;border-radius:8px;border:0;font-size:16px}
.res{font-size:20px;font-weight:700;min-height:26px;color:#ffc93c;text-align:center;margin-top:6px;white-space:pre-line}
#sheet{display:none;position:fixed;inset:0;background:rgba(0,0,0,.6);z-index:5}
#sh{position:absolute;left:0;right:0;bottom:0;max-height:88%;overflow:auto;background:#15151f;border-radius:16px 16px 0 0;padding:12px}
/* the search box with its clear button */
#cardw{position:relative;flex:1;min-width:0;display:flex}#cardq{flex:1;min-width:0;padding-right:44px}#cardx{display:none;position:absolute;right:0;top:0;bottom:0;width:42px;padding:0;background:none;color:#888;font-size:17px}
/* a card shown over the game (cvOpen) */
#cdv{display:none;position:fixed;inset:0;overflow:auto;-webkit-overflow-scrolling:touch;background:rgba(0,0,0,.75);z-index:6;padding:10px 10px 24px}
#cvb{max-width:520px;margin:0 auto;background:#15151f;border-radius:14px;padding:0 12px 14px}
#cvh{display:flex;justify-content:space-between;align-items:center;gap:10px;position:sticky;top:-10px;background:#15151f;padding:12px 0 8px;z-index:1}#cvh b{font-size:18px;min-width:0;overflow-wrap:anywhere}
.cvi{position:relative;margin:0 auto 8px}.cvi img{position:absolute;left:50%;top:50%;border-radius:4.5%/3.3%}
.cvt{margin:10px 0;line-height:1.45;font-size:15px}.cvt i{display:block;opacity:.75;font-size:13px;margin:2px 0 6px}.cvt div{white-space:pre-line}
#sh h3{color:#80cbc4;font-size:15px;margin:10px 0 4px}
.g{display:grid;grid-template-columns:1fr auto 44px auto;gap:6px;align-items:center;font-size:14px;margin:4px 0}
.g b{text-align:center}.g button{padding:6px 12px}
.st{display:grid;grid-template-columns:auto 1fr auto;gap:6px;align-items:center;margin:5px 0}
.st .nm{font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.sw{width:40px;height:36px;border-radius:8px;padding:0;border:2px solid #000}
.pal{display:grid;grid-template-columns:repeat(auto-fill,minmax(70px,1fr));gap:6px}
.pal button{height:52px;font-size:11px;padding:2px;border:2px solid #000;text-shadow:0 0 3px #000}
.num{min-width:44px;text-align:center;font-size:20px;font-weight:800}
.lbl{min-width:118px;font-size:14px}
#pchow{margin:4px 0;font-size:14px;line-height:1.35}#pchow summary{color:#80cbc4;padding:8px 0;cursor:pointer}#pchow ul{margin:0;padding-left:18px}#pchow li{margin:6px 0}
.plane{background:#0b0b16;border-radius:10px;padding:10px;margin:6px 0}
.plane b{font-size:17px}.plane i{display:block;font-size:12px;opacity:.7;margin:2px 0 6px}
.plane p{margin:4px 0;font-size:14px;line-height:1.35}.plane .ch{color:#ffc93c}
.mana{display:grid;grid-template-columns:repeat(6,1fr);gap:6px;text-align:center}
.mana div{border-radius:10px;padding:6px 0}.mana b{display:block;font-size:26px}.mana button{padding:6px 0;width:42%;margin:1px;font-size:18px}
table{width:100%;border-collapse:collapse;font-size:14px}td,th{padding:5px 4px;text-align:center;border-bottom:1px solid #2a2a3e}td:first-child,th:first-child{text-align:left}
canvas{width:100%;background:#0b0b16;border-radius:8px}
#leg{font-size:12px;display:flex;flex-wrap:wrap;gap:8px;margin-top:4px}
.hint{text-align:center;opacity:.6;font-size:12px;margin:6px 10px}
.smap{position:relative;width:100%;padding-top:62%;margin:8px 0}
.smap button{position:absolute;border:2px solid #000;border-radius:6px;padding:2px;display:flex;flex-direction:column;align-items:center;justify-content:center;font-size:15px;font-weight:700;overflow:hidden;white-space:nowrap}
.smap button small{font-size:11px;font-weight:400;opacity:.8}
/* the Scryfall matches under a commander box and under Tools > Card lookup (there each one is a link) */
.cmr{margin:0 0 6px}.cmr p{margin:4px 0;font-size:14px;color:#ccc}.cmr button{display:block;width:100%;text-align:left;margin:4px 0}
.cmr button small,.cmr a small{display:block;font-weight:400;font-size:12px;opacity:.75}
.cmr a{display:block;margin:4px 0;padding:9px 12px;border-radius:8px;background:#2a2a40;color:#fff;font-weight:600;text-decoration:none;overflow-wrap:anywhere}.cmr a.all{background:none;border:1px solid #80cbc4;color:#80cbc4}.cmr .ok{color:#80e08a}
/* Played before: a commander chip with its small forget button */
.chp{display:inline-flex;max-width:100%;min-width:0}.chp button:first-child{border-radius:8px 0 0 8px;flex:0 1 auto;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.chp button.x{border-radius:0 8px 8px 0;padding:0 9px;opacity:.7;margin-left:1px}
.smap button.emp{background:#22222f!important;color:#bbb!important;border:2px dashed #666;font-weight:400}
.smap.pick button:not(.sel){outline:2px solid #80cbc4;outline-offset:-5px}
#swt{font-size:15px;margin:4px 0;min-height:36px}
</style></head><body>
<div id="top"><header><b>MTG-ESP Mini</b><span id="gsw"></span><span id="hl"><a id="fs" href="#" style="display:none" onclick="fsTap();return false">Full screen</a><a id="wl" href="/wifi">Wi-Fi</a></span></header>
<nav id="nav"><button data-t="table">Table</button><button data-t="me">Me</button><button data-t="game">Game</button><button data-t="tools">Tools</button><button data-t="setup">Setup</button></nav></div>

<div id="p-table"><div id="tbl"></div><div id="rotb"></div><p class="hint">Tap the left half of a seat for −1, the right half for +1. Tap the shaded number or name for damage, counters, name, colour and result. Tap the timer bar to pass the turn.</p></div>
<div id="p-me"><div id="mev"></div></div>

<div id="p-turn" class="sec"><h3>Turn</h3>
<div class="row"><button class="go" onclick="act('pass=1')">Pass turn</button><button onclick="act('timer=undo')">Undo pass</button><button onclick="act('timer=round')">Next round</button></div>
<div class="row"><button class="go" onclick="act('timer=start')">Start timer</button><button onclick="act('timer=pause')" id="pz">Pause</button><button class="warn" onclick="if(confirm('Stop the timer?'))act('timer=stop')">Stop</button></div>
<div class="row"><button id="trk" onclick="act('tracker='+(S&&S.tracker?0:1))">Turn Tracker</button></div></div>
<!-- Table tab, under Turn, only when Setup > Game options > Planechase is on -->
<div id="p-plane" class="sec" style="display:none"><h3>Planechase <span style="opacity:.6;font-size:12px">(shared deck)</span></h3>
<details id="pchow"><summary>How to play</summary><ul>
<li>Play Magic as usual. The plane showing affects <b>everyone</b>. On its card, "you" is the player whose turn it is.</li>
<li>In your main phase, with nothing waiting to resolve, you may tap <b>Roll</b>. The first roll each turn is free, the second costs 1 mana, the third 2, and so on. The cost is shown; pay it from your own lands.</li>
<li>Using a real planar die? Pick <b>Real die</b>, roll it, then tap what it shows. The cost goes up the same way. With a normal six-sided die, agree first: say 1 is chaos, 6 is planeswalk, the rest are blank.</li>
<li><b>Blank</b> (4 in 6): nothing happens.</li>
<li><b>CHAOS!</b> (1 in 6): do the yellow CHAOS line. The player who rolled makes the choices.</li>
<li><b>Planeswalk</b> (1 in 6): the next card replaces this one by itself. Do anything it says happens when you arrive.</li>
<li><b>Phenomenon</b>: a one-time event. Do what it says, then tap <b>Resolve</b> to move on.</li>
<li>Tap the <b>Planeswalk</b> button beside or below the roll only when a card tells you to. Use <b>Counters</b> for planes that collect them.</li>
<li>The roll cost goes back to 0 when the turn is passed here. If you don't track turns, tap <b>Reset roll cost</b>.</li>
</ul></details><div id="pc"></div></div>

<div id="p-game"></div>

<div id="p-tools">
<div class="sec"><h3>Card lookup</h3>
<form id="cardf" class="row" action="https://scryfall.com/search" method="get" target="_blank" rel="noopener" onsubmit="return $('cardq').value.trim()!=''">
<span id="cardw"><input id="cardq" name="q" placeholder="Type a few letters, then pick" oninput="clType()" autocomplete="off" autocapitalize="words" enterkeyhint="search"><button type="button" id="cardx" aria-label="Clear" onclick="clClear()">✕</button></span>
<button class="go" type="submit">Search</button></form>
<div class="cmr" id="clr"></div>
<p class="hint" style="text-align:left;margin:0">Tap a card to see it here. Its rulings and legality are on Scryfall (link under the card). The phone needs internet, e.g. mobile data.</p></div>
<div class="sec"><h3>Dice &amp; Random</h3>
<div class="row"><select id="dn"></select><select id="ds"></select><button class="go" onclick="rnd('dice='+$('dn').value+'&sides='+$('ds').value,'Rolling...')">Roll</button>
<button onclick="rnd('coin=1','Flipping coin...')">Flip coin</button></div>
<div class="row">Random player: <button onclick="pick(0)">All</button><button onclick="pick(1)">All others</button><button onclick="pick(2)">Opponents</button></div>
<div class="row"><button class="warn" onclick="if(confirm('Shuffle who sits where? Life and counters stay with the seat.'))rnd('shuffle=1','Shuffling seats...')">Randomize seats</button></div>
<div id="res" class="res"></div></div>
<div class="sec"><h3>Mana pool <span style="opacity:.6;font-size:12px">(this phone only)</span></h3><div id="mana"></div></div>
<div class="sec"><h3>Life chart</h3><canvas id="cv" width="640" height="300"></canvas><div id="leg"></div>
<div class="row"><button onclick="chart()">Refresh</button></div></div>
</div>

<div id="p-setup"></div>
<div id="p-ota" class="sec"><h3>Firmware updates</h3><div class="row"><button onclick="otaCheck()">Check for updates</button></div>
<div id="ota" class="hint" style="text-align:left;margin:4px 0"></div><div id="ghl"></div></div>

<div id="sheet" onclick="if(event.target.id=='sheet'){if(kind=='b')bCancel();else closeS();}"><div id="sh"></div></div>
<div id="cdv" onclick="if(event.target.id=='cdv')cvClose()"><div id="cvb"></div></div>
<script>
const CN=["Cmdr tax","Partner tax","Poison","Experience","Energy","Storm","Treasure","City's Blessing","Rad","Speed"];
/* counter k's name: built in, or one the table named (S.cn, slots 10..13) */
const cName=k=>k<10?CN[k]:((S&&S.cn&&S.cn[k-10])||'');
function cBadges(p){let b=[];p.c.forEach((v,k)=>{if(v>0)b.push(k==7?'City':cName(k)+' '+v);});return b;}
/* Undercity: room names, short names, what each room does, where it leads (0 = not in it; after the Throne you start again) */
const UR=['','Secret Entrance','Forge','Lost Well','Trap!','Arena','Stash','Archives','Catacombs','Throne of the Dead Three'];
const US=['','Entrance','Forge','Well','Trap','Arena','Stash','Archives','Catacombs','Throne'];
const UE=['','Search your library for a basic land, put it in your hand, shuffle.','Put two +1/+1 counters on target creature.','Scry 2.','Target player loses 5 life.','Goad target creature.','Create a Treasure token.','Draw a card.','Create a 4/1 black Skeleton creature token with menace.','Reveal your top ten cards, put a creature card from them onto the battlefield with three +1/+1 counters; it has hexproof until your next turn. Shuffle.'];
const UX=[[1],[2,3],[4,5],[5,6],[7],[7,8],[8],[9],[9],[1]];
/* a seat's commander (and partner, when partner is on) as Scryfall links, or '' */
const SF=n=>'https://scryfall.com/search?q='+encodeURIComponent(n);
function cmdrs(p){return ((p.cm||[]).filter((n,k)=>n&&(k==0||p.pt)));}
function cmdrLinks(p){return cmdrs(p).map(n=>cvA('c',n,SF(n),'',esc(n))).join(' + ');}
const RN=['None','Eliminated','Scooped','Won'],TN=['–','A','B','C','D'],CLK=[0,10,15,20,25,30,45];
/* Seat positions on a 320x240 table: [x,y,w,h]. Seat 1 is top left, then
   clockwise (along the top, down the right, back along the bottom). */
const L={1:[[0,0,320,240]],2:[[0,0,320,120],[0,120,320,120]],3:[[0,0,200,120],[200,0,120,240],[0,120,200,120]],
4:[[0,0,160,120],[160,0,160,120],[160,120,160,120],[0,120,160,120]],5:[[0,0,110,120],[110,0,110,120],[220,0,100,240],[110,120,110,120],[0,120,110,120]],
6:[[0,0,107,120],[107,0,106,120],[213,0,107,120],[213,120,107,120],[107,120,106,120],[0,120,107,120]],
7:[[0,0,80,120],[80,0,80,120],[160,0,80,120],[240,0,80,240],[160,120,80,120],[80,120,80,120],[0,120,80,120]],
8:[[0,0,80,120],[80,0,80,120],[160,0,80,120],[240,0,80,120],[240,120,80,120],[160,120,80,120],[80,120,80,120],[0,120,80,120]],
9:[[0,0,64,120],[64,0,64,120],[128,0,64,120],[192,0,64,120],[256,0,64,240],[192,120,64,120],[128,120,64,120],[64,120,64,120],[0,120,64,120]],
10:[[0,0,64,120],[64,0,64,120],[128,0,64,120],[192,0,64,120],[256,0,64,120],[256,120,64,120],[192,120,64,120],[128,120,64,120],[64,120,64,120],[0,120,64,120]]};
/* Table ends: which ends of the table have a seat (e: 0 none, 1 left,
   2 right, 3 both) and, when the two long sides don't have the same number
   of seats, whether the extra one is on the bottom (b). Saved on the board
   per game, one choice for odd counts ("odd") and one for even ("even"):
   odd 0 right end, 1 left end, 2 no ends + top, 3 no ends + bottom (the
   old "odd player sits"), 4 both ends + top, 5 both + bottom; even 0 no
   ends, 1 both ends, 2 right end + top, 3 right + bottom, 4 left + top,
   5 left + bottom. Seat 1 stays the top row's first seat, then clockwise. */
const SCO=[[2,0],[1,0],[0,0],[0,1],[3,0],[3,1]],SCE=[[0,0],[3,0],[2,0],[2,1],[1,0],[1,1]];
const nEnds=e=>e==3?2:e?1:0;
function seatOpt(n){const od=n%2==1,c=(od?SCO:SCE)[((S&&(od?S.odd:S.even))|0)]||[od?2:0,0];let e=c[0];
 if(n<3||n-nEnds(e)<2)e=0;              /* each long side needs a seat */
 return {e:e,b:c[1]};}
function seatCode(n,e,b){return n%2?(e==2?0:e==1?1:e==3?4+b:2+b):(e==0?0:e==3?1:e==2?2+b:4+b);}
function row(m,y,rev,x0,x1){x0=x0||0;x1=x1||320;const a=[];for(let i=0;i<m;i++){const x=x0+Math.round(i*(x1-x0)/m);a.push([x,y,x0+Math.round((i+1)*(x1-x0)/m)-x,120]);}return rev?a.reverse():a;}
function LY(n){n=Math.min(Math.max(n,1),LMAX);if(n<3)return L[n];const o=seatOpt(n),e=o.e,b=o.b,od=n%2==1;
 if(od&&e==2)return L[n];               /* right end: the original tables */
 if(od&&e==1){const k=(n-1)/2,E=L[n][k][2],c=(320-E)/k,t=[],bt=[];   /* left end: same widths, mirrored */
  for(let i=0;i<k;i++){const x=E+Math.round(i*c),w=E+Math.round((i+1)*c)-x;t.push([x,0,w,120]);bt.push([x,120,w,120]);}
  return t.concat(bt.reverse(),[[0,0,E,240]]);}
 if(!e){if(!od)return L[n];const k=(n-1)/2;return b?row(k,0).concat(row(k+1,120,1)):row(k+1,0).concat(row(k,120,1));}
 const ne=nEnds(e),r=n-ne,t=b?Math.floor(r/2):Math.ceil(r/2),bo=r-t,E=Math.min(120,Math.round(320/(Math.max(t,bo)+ne)));
 const x0=e&1?E:0,x1=e&2?320-E:320;
 return row(t,0,0,x0,x1).concat(e&2?[[320-E,0,E,240]]:[],row(bo,120,1,x0,x1),e&1?[[0,0,E,240]]:[]);}
const LMAX=10,APMAX=10;   /* seats; phones the board's own hotspot takes */
/* Setup > New game, 9-10 players: the hotspot can't take everyone, so the board must be on home Wi-Fi */
function apWarn(n){const o=S&&S.two?S.npo:0,tot=n+o;if(tot<=APMAX)return '';const ip=DS&&DS.ip;
 const who=o?`${tot} players (both games)`:`${n} players`;
 if(window.APP&&!(DS&&DS.hotspot))return '';
 const box=t=>`<div class="hwarn" style="border:2px solid #ffb74d;background:#2a2210;color:#ffe0b2;border-radius:10px;padding:8px 10px;margin:6px 0;font-size:14px;text-align:left">⚠ ${t}</div>`;
 if(window.APP)return box(`This phone's hotspot may not take ${tot-1} other phones. For ${who}, use a Wi-Fi network instead if you can. You can still start the game now.`);
 if(ip)return box(`The board's own hotspot takes ${APMAX} phones at most. This board is on home Wi-Fi, so with ${who} have everyone join <b>${esc(DS.home||'your home Wi-Fi')}</b> and open <b>http://${esc(ip)}</b>${DS.mdns?` (or http://${esc(DS.mdns)}.local)`:''}.`);
 return box(`The board's own hotspot takes ${APMAX} phones at most. For ${who}, connect the board to your home Wi-Fi first (<a href="/wifi" style="color:#ffd54f">Wi-Fi</a>, top right), then everyone joins that network and opens the board's address (shown on Setup → Device). You can still start the game now.`);}
const LS=(k,d)=>{try{return localStorage.getItem(k)??d}catch(e){return d}},SS=(k,v)=>{try{localStorage.setItem(k,v)}catch(e){}};
/* two games on one board: the game this phone follows (0 = A, 1 = B). Game
   requests (/state /act /chart /plane) for game B carry g=1; saved names,
   stats and colours are shared. "This is me" is kept per game. */
let G=LS('knobbyGame','0')=='1'?1:0;
/* the address picks the game too: /game/A or /game/B (plain / = the one this phone used last) */
const PG=location.pathname.match(/^\/game\/([ab])\/?$/i);
if(PG){G=PG[1].toUpperCase()=='B'?1:0;SS('knobbyGame',G);}
function gUrl(){const u='/game/'+(G?'B':'A');if(location.pathname!=u)try{history.replaceState(null,'',u);}catch(e){}}
const MEK=()=>G?'knobbyMe1':'knobbyMe';
const F0=window.fetch.bind(window);
window.fetch=(u,o)=>{if(G&&typeof u=='string'&&/^\/(state|act|chart|plane)(\?|$)/.test(u))u+=(u.indexOf('?')<0?'?':'&')+'g=1';return F0(u,o);};
function setGame(g){G=g?1:0;SS('knobbyGame',G);me=parseInt(LS(MEK(),'-1'));}
function pickGame(g){if(g==G)return;closeS();setGame(g);gUrl();S=null;PC=null;draft=null;SW=null;GW=-1;busy=false;load();if(tab=='tools')chart();}
/* Turning Game B on: this phone moves to Game B, asks how many players
   (and starting life), starts Game B with that, then opens Seat players.
   Game A keeps going untouched. Cancel (or tapping outside) turns B off again. */
let BD=null;
function gameB(on){if(!on){if(!confirm('Turn Game B off? Game B ends and everyone goes back to Game A.'))return;act('two=0');return;}
 BD={np:4,life:(S&&S.life0)||40};fetch('/act?two=1').then(()=>{pickGame(1);bSheet();});}
function bD(k,d,lo,hi){BD[k]=Math.min(hi,Math.max(lo,BD[k]+d));bSheet();}
function bSheet(){if(!BD)return;open=-1;kind='b';
 showS(`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Start Game B</b><button onclick="bCancel()">Cancel</button></div>
 <p class="hint" style="text-align:left;margin:0 0 6px">Game A keeps going as it is. This phone is now on Game B.</p>
 <div class="row"><span class="lbl">Players</span><button onclick="bD('np',-1,1,LMAX)">−</button><span class="num">${BD.np}</span><button onclick="bD('np',1,1,LMAX)">+</button></div>
 <div class="row"><span class="lbl">Starting life</span>${[20,25,30,40].map(v=>`<button class="${BD.life==v?'sel':''}" onclick="BD.life=${v};bSheet()">${v}</button>`).join('')}</div>
 ${apWarn(BD.np)}
 <div class="row"><button class="go" onclick="bStart()">Next: seat players</button></div>`);}
function bStart(){const d=BD;BD=null;
 fetch('/act?newgame=1&np='+d.np+'&track='+d.np+'&life='+d.life).then(()=>Promise.all([fetch('/state').then(r=>r.json()),lists()]))
 .then(([s])=>{S=s;draft=null;SW=null;setTab('table');seatWiz();});}
function bCancel(){BD=null;closeS();fetch('/act?two=0').then(()=>pickGame(0));}
/* this phone's table view: 'std' standard, 'me' from my seat (turned round when
   my seat is on the top row; end seats stay standard), 'flip' turned round by hand */
let rot=LS('knobbyRot','std');
let me=parseInt(LS(MEK(),'-1')),tab=LS('knobbyTab',LS('knobbyView','table')),S=null,busy=false,open=-1,kind='',LI=null,PC=null;
let GR='',draft=null,mana=JSON.parse(LS('knobbyMana','[0,0,0,0,0,0]'));
let GM=0,GA=1,GW=-1,DS=null,HU=200,SH=0;
const $=id=>document.getElementById(id);
const esc=t=>String(t).replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';');
function fmt(ms){let s=Math.floor(ms/1000);return s>=3600?Math.floor(s/3600)+'h'+String(Math.floor(s/60)%60).padStart(2,'0'):Math.floor(s/60)+':'+String(s%60).padStart(2,'0');}
/* Running total of a group of life taps on one seat ("−7" under the number):
   it adds up while you keep tapping and goes away TGMS after the last tap.
   This phone's taps only. Drawn from the data-v attribute (CSS), so a
   redraw in between keeps it. */
const TG={},TGMS=2500;
const tgTx=i=>{const g=TG[G+'-'+i];return g?(g.d>0?'+':g.d<0?'−':'')+Math.abs(g.d):'';};
const tgEl=(i,c)=>`<i class="tg ${c||''}" data-tg="${i}" data-v="${tgTx(i)}"></i>`;
function tgShow(i){document.querySelectorAll('[data-tg="'+i+'"]').forEach(e=>e.dataset.v=tgTx(i));}
function tgAdd(i,d){const k=G+'-'+i,g=TG[k]||(TG[k]={d:0});g.d+=d;clearTimeout(g.t);g.t=setTimeout(()=>{delete TG[k];tgShow(i);},TGMS);tgShow(i);}
/* every life button and tap comes through here as p=SEAT&d=AMOUNT; one that didn't reach the board is taken off the total again */
function act(q){const m=/^p=(\d+)&d=(-?\d+)$/.exec(q);if(m)tgAdd(+m[1],+m[2]);
 return fetch('/act?'+q).then(()=>load(1),e=>{if(m)tgAdd(+m[1],-m[2]);throw e;});}
function pb(i,p,on,click,extra){return `<button class="${on?'sel':''}" style="background:${p.color};color:${p.text}" onclick="${click}">${extra||''}${esc(p.name)}</button>`;}
for(let i=1;i<=8;i++)$('dn').innerHTML+=`<option>${i}</option>`;
[4,6,8,10,12,20,100].forEach(v=>$('ds').innerHTML+=`<option ${v==20?'selected':''} value="${v}">d${v}</option>`);
/* Results (Game tab, a seat's sheet): Eliminated / Scooped / Won ask first,
   so a stray tap can't change the result; tapping the one already set does nothing */
function setRes(i,r){const p=S.players[i];if(!p||p.r==r)return;
 if(r&&!confirm(`Mark ${p.name} as ${RN[r]}?`+(p.r?` (now: ${RN[p.r]})`:'')))return;
 act('p='+i+'&result='+r);}
function rnd(q,msg,out){out=out||'res';const put=t=>{if(out=='gres')GR=t;const e=$(out);if(e)e.textContent=t;};put(msg);const t0=Date.now();
 fetch('/act?'+q).then(r=>r.json()).then(j=>setTimeout(()=>{put(j.text);load();},Math.max(0,2000-(Date.now()-t0))));}
function pick(sc){let w=me;if(sc>0){const names=S.players.map((p,i)=>(i+1)+'. '+p.name).join('\n');
 const a=prompt('Who are you?\n'+names,me>=0?String(me+1):'');if(a===null)return;w=parseInt(a)-1;if(!(w>=0&&w<S.players.length))return;}
 rnd('pick='+sc+'&me='+w,'Selecting someone...');}
function lists(){return fetch('/lists').then(r=>r.json()).then(j=>{LI=j;return j;});}

/* ---------- tabs ---------- */
document.querySelectorAll('#nav button').forEach(b=>b.onclick=()=>setTab(b.dataset.t));
function setTab(t){tab=t;SS('knobbyTab',t);window.scrollTo(0,0);
 if(t=='setup'){draft=null;lists().then(()=>S&&draw());dset();}if(t=='tools')chart();if(t=='table'&&S&&S.pce)plane();if(S)draw();}

/* ---------- Table ---------- */
function stripTx(){const a=S.active>=0&&S.players[S.active]?esc(S.players[S.active].name):'';
 return S.turn>0?`<span>${a?'<b>'+a+'</b>: '+fmt(S.this_ms):''}</span><b>${S.paused?'⏸ ':''}Turn ${S.turn}: ${fmt(a?S.round_ms:S.this_ms)}</b><span>Total: ${fmt(S.game_ms)}</span>`:'<span style="opacity:.6">Timer off</span>';}
function setMe(i){me=i;SS(MEK(),me);SS(MEK()+'N',S&&S.players[i]?S.players[i].name:'');if(S)draw();}
/* "This is me" follows the player when someone else moves seats or a player
   is added before them: the phone keeps the name too, and if that name now
   sits at another seat, it moves there (an empty seat can't be followed) */
function meFollow(){const P=S.players,k=LS(MEK()+'N','');if(!(me>=0&&me<P.length))return;const cur=P[me].name;
 if(k&&cur!=k&&!isDef(k)){const j=P.findIndex(p=>p.name==k);if(j>=0){me=j;SS(MEK(),me);return;}}
 if(cur!=k)SS(MEK()+'N',cur);}
/* picking "This is me": ask how this phone shows the table (not for an end seat) */
function iAm(i){setMe(i);if(!(i>=0&&S&&S.players.length>1))return;const r=LY(S.players.length)[i];if(!r||r[3]>=240)return;
 open=-1;kind='r';showS(`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Table view</b><button onclick="closeS()">Close</button></div>
 <p>Show the Table tab from your side of the table (your seat at the bottom, nearest you), or keep the standard view with seat 1 top left?</p>
 <p class="hint">Only this phone changes. You can switch any time with Rotate table under the table.</p>
 <div class="row"><button class="go" onclick="setRot('me');closeS()">My side</button><button onclick="setRot('std');closeS()">Standard</button></div>`);}
function setRot(v){rot=v;SS('knobbyRot',v);if(S)draw();}
/* is this phone's table turned round? */
function rotOn(lay,n){if(n<2)return false;if(rot=='flip')return true;
 if(rot=='me'&&me>=0&&me<n){const r=lay[me];return !!r&&r[3]<240&&r[1]<120;}return false;}
function rotTap(){const n=S.players.length;setRot(rotOn(LY(n),n)?'std':'flip');}
function badges(i,p){let b=cBadges(p);if(p.up>0)b.unshift('Undercity: pick a room');else if(p.uc)b.unshift('Undercity: '+UR[p.uc]);
 if(S.monarch==i)b.unshift('♛ Monarch');if(S.initiative==i)b.unshift('Initiative');if(p.r)b.unshift(RN[p.r]);return b;}
function tileHTML(i,p){let b=cBadges(p);if(p.up>0)b.unshift('UC: pick!');else if(p.uc)b.unshift('UC: '+US[p.uc]);
 if(S.monarch==i)b.unshift('♛');if(S.initiative==i)b.unshift('Init');if(p.r==3)b.unshift('Won');
 let t='';if(S.tracker&&S.turn>0){t=S.clock>0?fmt(Math.max(0,S.clock*60000-p.t)):fmt(p.t);}
 return `<div class="n">${(S.active==i?'▶ ':'')+(i==me?'★ ':'')+esc(p.name)}${p.team?' ('+p.team+')':''}</div>
 <div class="l"><i class="mid"></i>${p.life}${tgEl(i)}</div><div class="tm">${t}</div><div class="bd">${b.join(' · ')}</div>
 <div class="pm" style="left:0">−</div><div class="pm" style="right:0">+</div>${cmdrs(p).length?`<div class="cm">${cmdrLinks(p)}</div>`:''}`;}
/* a tap on a seat: the shaded parts (name strip, box behind the number) open
   the seat's sheet; anywhere else is -1 on the left half, +1 on the right */
function tileTap(e,i){const t=e.currentTarget,r=q=>t.querySelector(q).getBoundingClientRect();
 const tr=t.getBoundingClientRect(),n=r('.n'),m=r('.mid'),x=e.clientX,y=e.clientY;
 if(y<=n.bottom||(x>=m.left&&x<=m.right&&y>=m.top&&y<=m.bottom))return sheet(i);
 const d=x<(tr.left+tr.right)/2?-1:1,f=document.createElement('div');f.className='fl';
 f.style.cssText=`${d<0?'left':'right'}:0;top:${n.bottom-tr.top}px;width:50%`;t.appendChild(f);
 act('p='+i+'&d='+d);}
const LAND=matchMedia('(orientation:landscape) and (max-height:520px) and (min-width:560px)');
function drawTable(){const n=S.players.length,tb=$('tbl'),fl=rotOn(LY(n),n);
 /* turned round: every seat moves to the opposite side (180 degrees), text stays upright, still clockwise */
 const lay=fl?LY(n).map(r=>[320-r[0]-r[2],r[3]>=240?0:120-r[1],r[2],r[3]]):LY(n);
 $('rotb').innerHTML=n>1?`<span>${fl?(rot=='me'?'Your side':'Turned round'):'Standard view'}</span><button onclick="rotTap()">⟲ Rotate table</button>`:'';
 const W=tb.clientWidth,land=LAND.matches,
  /* on its side: everything below the tabs, so the whole table fits the screen */
  H=Math.round(land?Math.max(170,innerHeight-tb.offsetTop-4):Math.min(W*(n>6?1.15:0.9),innerHeight*0.6)),ST=n>1?(land?30:36):0;tb.style.height=H+'px';
 let h='',sl=0,sr=W;lay.forEach(r=>{if(r[3]>=240&&n>1){if(r[0]==0)sl=Math.max(sl,r[2]*W/320);else sr=Math.min(sr,r[0]*W/320);}});
 for(let i=0;i<n;i++){const r=lay[i],p=S.players[i];let x=r[0]*W/320,w=r[2]*W/320,y,hh;
  if(r[3]>=240||n==1){y=0;hh=H;}else if(r[1]<120){y=0;hh=(H-ST)/2;}else{y=(H+ST)/2;hh=(H-ST)/2;}
  const fs=Math.max(18,Math.min(w*(w<90?0.36:0.42),(hh-(land?26:34))*0.5));   /* 9-10 seats: a bit smaller, wider -/+ zones; 26 / 34 = --nh */
  h+=`<div class="t${p.out?' out':''}${i==me?' me':''}${cmdrs(p).length?' hc':''}${w<130?' nw':''}${w<110?' th':''}" onclick="tileTap(event,${i})" style="left:${x}px;top:${y}px;width:${w}px;height:${hh}px;background:${p.color};color:${p.text}">${tileHTML(i,p).replace('class="l"','class="l" style="font-size:'+fs+'px"').replace('class="n"','class="n" style="font-size:'+Math.max(12,Math.min(18,w/7))+'px"')}</div>`;}
 if(n>1)h+=`<div id="strip" class="bar" onclick="if(S.turn>0)act('pass=1')" style="top:${(H-ST)/2}px;height:${ST}px;left:${sl}px;width:${sr-sl}px">${stripTx()}</div>`;
 tb.innerHTML=h;}

/* ---------- Me ---------- */
function drawMe(){const n=S.players.length,m=$('mev');
 if(!(me>=0&&me<n)){m.innerHTML='<div class="sec" style="margin:0"><h3>Which seat is yours?</h3><div class="row">'+
  S.players.map((p,i)=>pb(i,p,0,'iAm('+i+')')).join('')+'</div></div>';return;}
 const p=S.players[me],mine=S.active==me&&S.turn>0;
 let t='';if(S.tracker&&S.turn>0)t=S.clock>0?'Clock '+fmt(Math.max(0,S.clock*60000-p.t)):'My time '+fmt(p.t);
 let h=`<div class="card${p.out?' out':''}" style="background:${p.color};color:${p.text}">
 <div class="nm">${mine?'▶ ':''}${esc(p.name)}${p.team?' (team '+p.team+')':''}${p.out?' · out':''}</div>${cmdrs(p).length?`<div class="cm">${cmdrLinks(p)}</div>`:''}
 <div class="big"><span style="position:relative">${p.life}${tgEl(me,'bg')}</span></div><div class="sub">${[t].concat(badges(me,p)).filter(x=>x).join(' · ')}</div>
 <div class="pmrow"><button onclick="act('p=${me}&d=-5')">−5</button><button onclick="act('p=${me}&d=-1')">−1</button><button onclick="act('p=${me}&d=1')">+1</button><button onclick="act('p=${me}&d=5')">+5</button></div>
 <div class="pmrow"><button style="font-size:16px" onclick="sheet(${me})">Damage, counters &amp; more</button><button style="font-size:16px" onclick="GM=0;GW=me;setTab('game')">Drain / group</button></div></div>`;
 if(n>1)h+=`<div class="bar" onclick="if(S.turn>0)act('pass=1')">${stripTx()}</div>`;
 if(mine)h+=`<div class="pmrow"><button class="go" style="font-size:20px" onclick="act('pass=1')">Pass turn</button></div>`;
 if(p.up>0)h+=`<div class="sec" style="margin:8px 0 0">${ucHTML(me,p)}</div>`;
 h+='<div id="others">'+S.players.map((q,i)=>i==me?'':`<div class="o${q.out?' out':''}" onclick="sheet(${i})" style="background:${q.color};color:${q.text}"><div>${S.active==i?'▶ ':''}${S.monarch==i?'♛ ':''}${esc(q.name)}</div><b>${q.life}</b></div>`).join('')+'</div>';
 h+=`<div class="row" style="justify-content:center;margin-top:8px"><button onclick="moveSheet()">Move to another seat</button><button onclick="setMe(-1)">I'm not this player</button></div>`;
 m.innerHTML=h;}

/* ---------- Game ---------- */
/* group life change, like the display's "hold: All" screen */
/* group life change: who's doing it and which mode (GM: 0 their opponents, 1 everyone but
   them, 2 everyone). Who: the last player picked (GW, kept after Submit), else whoever's
   turn it is (Turn Tracker running), else this phone's seat. When the turn passes (or the
   tracker stops) the pick is dropped, so it follows whose turn it is. The Me tab's
   "Drain / group" button picks this phone's seat. With nobody at all, only "Everyone" works. */
let GWA=-2;
function gDef(){const n=S.players.length,a=S.active;
 if(S.tracker&&S.turn>0&&a>=0&&a<n)return a;return me>=0&&me<n?me:-1;}
function gWho(){const n=S.players.length;return GW>=0&&GW<n?GW:gDef();}
function gMode(){return gWho()<0?2:GM;}
function grpHits(){const P=S.players,w=gWho(),m=gMode(),t=w>=0?P[w].tm:0;
 return P.map((p,i)=>{if(p.out)return 0;if(i==w&&m!=2)return 0;if(m==0&&i!=w&&t&&p.tm==t)return 0;return 1;});}
/* the amount goes from -99 to +99: below 0 is a loss, above 0 a gain */
function ga(d){GA=Math.min(99,Math.max(-99,GA+d));draw();}
function grp(){if(GA)act('grp='+gMode()+'&p='+gWho()+'&d='+GA);}
function gPick(i){GW=i;draw();}
function grpHTML(){const P=S.players,w=gWho(),mine=w>=0&&w==me,m=gMode();
 const hit=grpHits(),who=P.filter((p,i)=>hit[i]).map(p=>esc(p.name)).join(', ')||'nobody';
 const nm=w<0?'':mine?'me':esc(P[w].name);
 let h='<div class="sec"><h3>Group life change</h3>';
 h+='<div class="row"><span class="lbl" style="min-width:0">Who:</span>'+P.map((p,i)=>pb(i,p,i==w,'gPick('+i+')',(S.tracker&&S.turn>0&&S.active==i?'▶ ':'')+(i==me?'★ ':''))).join('')+'</div>';
 if(w<0)h+='<p class="hint" style="text-align:left;margin:0 0 6px">Pick who is doing it (or your seat on the Me tab) to use Opponents.</p>';
 h+='<div class="row">'+[w<0||mine?'Opponents':'Opponents of '+nm,w<0?'Everyone but…':'Everyone but '+nm,'Everyone'].map((t,k)=>{const off=w<0&&k<2;
  return `<button class="${m==k?'sel':''}${off?' dim':''}" onclick="${off?'':'GM='+k+';draw()'}">${t}</button>`;}).join('')+'</div>';
 const sg=GA>0?'+'+GA:GA<0?'−'+(-GA):'0';
 h+=`<div class="row" style="justify-content:center"><button onclick="ga(-5)">−5</button><button onclick="ga(-1)">−1</button><span class="num" style="min-width:3ch;text-align:center;color:${GA<0?'#ff8a80':GA>0?'#b9f6ca':'inherit'}">${sg}</span><button onclick="ga(1)">+1</button><button onclick="ga(5)">+5</button></div>
 <div class="row"><button class="go${GA?'':' dim'}" style="flex:1" onclick="grp()">Submit ${sg}</button></div>
 <p class="hint" style="text-align:left;margin:4px 0 0">Hits: ${who}</p></div>`;return h;}
/* "+ Add a player" (Game tab, Setup): a new seat mid-game */
function addBtn(){return S.players.length<LMAX?'<button onclick="AP=null;addSheet()">+ Add a player</button>':'<button class="dim">Table full</button>';}
function drawGame(){const P=S.players;
 const hold=(k,cur)=>'<div class="row">'+P.map((p,i)=>pb(i,p,cur==i,`act('${k}=${cur==i?-1:i}')`)).join('')+`<button class="${cur<0?'sel':''}" onclick="act('${k}=-1')">Nobody</button></div>`;
 let h=grpHTML()+`<div class="sec"><h3>♛ Monarch</h3>${hold('monarch',S.monarch)}</div>
 <div class="sec"><h3>Initiative</h3>${hold('initiative',S.initiative)}<p class="hint" style="text-align:left;margin:4px 0 0">Taking it (or starting your turn with it, with the Turn Tracker on) ventures into Undercity. ${P.map((p,i)=>p.uc||p.up?`<a href="#" style="color:#80cbc4" onclick="sheet(${i});return false">${esc(p.name)}: ${p.up?'pick a room':US[p.uc]}</a>`:'').filter(x=>x).join(' · ')}</p></div>
 <div class="sec"><h3>Day / Night</h3><div class="row">${['Off','☀ Day','☾ Night'].map((t,k)=>`<button class="${S.dn==k?'sel':''}" onclick="act('dn=${k}')">${t}</button>`).join('')}</div></div>
 ${customHTML()}
 <div class="sec"><h3>Who goes first</h3><div class="row"><button class="go" onclick="if(S.turn<=0||confirm('Restart the turn timer with a random first player?'))rnd('first=1','Choosing...','gres')">Random first player</button></div><div id="gres" class="res">${esc(GR)}</div></div>
 <div class="sec"><h3>Results</h3>`;
 P.forEach((p,i)=>{h+=`<div class="st"><button class="sw" style="background:${p.color}"></button><span class="nm">${esc(p.name)}${p.out?' (out)':''}</span><span></span></div><div class="row" style="margin:0 0 8px">`+
  [3,2,1,0].map(r=>`<button class="${p.r==r?'sel':''}" onclick="setRes(${i},${r})">${r?RN[r]:'Clear'}</button>`).join('')+'</div>';});
 h+=`</div><div class="sec"><h3>Players</h3><div class="row">${addBtn()}</div><p class="hint" style="text-align:left;margin:4px 0 0">Someone joining mid-game: pick their seat; everyone else keeps their life and damage.</p></div>
 <div class="sec"><h3>Undo &amp; reset</h3><div class="row"><button onclick="act('undo=1')">Undo last life change</button>
 <button class="warn" onclick="if(confirm('Start a new game with the same players and starting life?'))act('newgame=1')">New game</button></div></div>`;
 $('p-game').innerHTML=h;}

/* ---------- Tools: mana (this phone), planechase (shared) ---------- */
const MC=[['W','#f5ecc9','#000'],['U','#1e6fd9','#fff'],['B','#3a3a3a','#fff'],['R','#d9361e','#fff'],['G','#1f8a3a','#fff'],['C','#9e9e9e','#000']];
function drawMana(){$('mana').innerHTML='<div class="mana">'+MC.map((c,k)=>`<div style="background:${c[1]};color:${c[2]}">${c[0]}<b>${mana[k]}</b><button onclick="mn(${k},-1)">−</button><button onclick="mn(${k},1)">+</button></div>`).join('')+
 '</div><div class="row" style="justify-content:center;margin-top:6px"><button onclick="mana=[0,0,0,0,0,0];mn(0,0)">Empty pool</button></div>';}
function mn(k,d){mana[k]=Math.max(0,mana[k]+d);SS('knobbyMana',JSON.stringify(mana));drawMana();}
/* the printed card on Scryfall (needs internet): this exact name in the Planechase Anthology planes set */
const PSQ=n=>'!"'+n+'" s:opca include:extras',PSF=n=>SF(PSQ(n));
function plane(op){(op?fetch('/act?plane='+op):Promise.resolve()).then(()=>fetch('/plane')).then(r=>r.json()).then(j=>{PC=j;drawPlane();});}
/* this phone's choice: the app rolls the planar die, or a real die's result is tapped in (the cost counts up either way) */
let RD=LS('knobbyDie','0')=='1';
function realDie(v){RD=!!v;SS('knobbyDie',v?'1':'0');drawPlane();}
function drawPlane(){if(!PC)return;const c0=PC.cards[0],ph=c0&&c0.phen;
 let h=PC.cards.map(c=>`<div class="plane"><b>${esc(c.name)}</b><i>${esc(c.type)}</i><p>${esc(c.text)}</p>${c.chaos?'<p class="ch">CHAOS: '+esc(c.chaos)+'</p>':''}<p>${cvA('p',c.name,PSF(c.name),' style="color:#80cbc4;display:inline-block;padding:6px 0"','Show full card')} <span style="opacity:.6;font-size:12px">(needs internet)</span></p></div>`).join('');
 if(PC.tunnel&&PC.tunnel.length)h+='<div class="row">'+PC.tunnel.map(t=>`<button class="go" onclick="plane('pick&c=${t[0]}')">${esc(t[1])}</button>`).join('')+'</div>';
 h+=`<div class="res" style="font-size:15px">${esc(PC.status)}</div><div class="row">
 <span class="lbl">Planar die</span><button class="${RD?'':'sel'}" onclick="realDie(0)">App rolls</button><button class="${RD?'sel':''}" onclick="realDie(1)">Real die</button></div>`;
 if(RD)h+=`<p class="hint" style="text-align:left;margin:4px 0">${ph?'No roll during a phenomenon: tap Resolve.':`This roll costs <b>${PC.cost}</b>. Roll your die, then tap what it shows:`}</p><div class="row" id="rdie">${[['Blank',0],['Chaos',1],['Planeswalk',2]].map(x=>`<button class="go ${ph?'dim':''}" onclick="${ph?'':`plane('die&c=${x[1]}')`}">${x[0]}</button>`).join('')}</div>`;
 h+=`<div class="row">${RD?'':`<button class="go ${ph?'dim':''}" onclick="${ph?'':`plane('roll')`}">Roll (cost ${PC.cost})</button>`}
 <button onclick="if(${ph?1:0}||confirm('Planeswalk away?'))plane('walk')">${ph?'Resolve':RD?'Planeswalk without a roll':'Planeswalk'}</button>
 ${PC.stairs?'<button onclick="plane(\'bottom\')">Bottom it</button>':''}</div>
 <div class="row"><button onclick="plane('ctr')">Counters: ${PC.ctr}</button><button onclick="plane('ctr0')">Clear counters</button>
 <button onclick="plane('cost0')">Reset roll cost</button><button class="warn" onclick="if(confirm('Shuffle a new planar deck?'))plane('new')">New deck</button></div>`;
 $('pc').innerHTML=h;}

/* ---------- Setup ---------- */
function dr(k,d,lo,hi){draft[k]=Math.min(hi,Math.max(lo,draft[k]+d));if(k=='np')draft.track=Math.min(draft.np,LMAX);if(draft.track>draft.np)draft.track=draft.np;drawSetup();}
function drawSetup(){if(!draft)draft={np:S.np,track:S.track,life:S.life0};const P=S.players;
 const same=draft.np==S.np&&draft.track==S.track&&draft.life==S.life0;
 const step=(lb,k,lo,hi)=>`<div class="row"><span class="lbl">${lb}</span><button onclick="dr('${k}',-1,${lo},${hi})">−</button><span class="num">${draft[k]}</span><button onclick="dr('${k}',1,${lo},${hi})">+</button></div>`;
 let h=`<div class="sec"><h3>New game${S.two?' — Game '+(G?'B':'A'):''}</h3>${step('Players','np',1,LMAX)}${apWarn(draft.np)}${step('Starting life','life',1,999)}
 <div class="row"><span class="lbl"></span>${[20,25,30,40].map(v=>`<button class="${draft.life==v?'sel':''}" onclick="draft.life=${v};drawSetup()">${v}</button>`).join('')}</div>
 <div class="row"><button class="go" onclick="newGame()">${same?'Start new game':'Start new game with this setup'}</button>${same?'':'<button onclick="draft=null;drawSetup()">Undo changes</button>'}</div>
</div>
 <div class="sec"><h3>Seats</h3><div class="row"><button class="go" onclick="SW=null;seatWiz()">Seat players</button>${addBtn()}</div>
 <p class="hint" style="text-align:left;margin:0 0 6px">Colour · name · team</p>`;
 P.forEach((p,i)=>{h+=`<div class="st"><button class="sw" style="background:${p.color}" onclick="colorSheet(${i})"></button>
  <button class="nm" style="text-align:left" onclick="nameSheet(${i})">${esc(p.name)} ✎</button>
  <button onclick="act('p=${i}&team=${(p.tm+1)%5}')">Team ${TN[p.tm]}</button></div>`;});
 h+=`</div><div class="sec"><h3>Game options</h3>
 <div class="row"><span class="lbl">Turn Tracker</span><button class="${S.tracker?'sel':''}" onclick="act('tracker='+(S.tracker?0:1))">${S.tracker?'On':'Off'}</button></div>
 <div class="row"><span class="lbl">Player clock</span><button onclick="act('opt=clock&v=${(S.clki+1)%CLK.length}')">${CLK[S.clki]?CLK[S.clki]+' min':'Off (count up)'}</button></div>
 <div class="row"><span class="lbl">Out at 0 life</span><button class="${S.ae?'sel':''}" onclick="act('opt=ae&v=${S.ae?0:1}')">${S.ae?'On':'Off'}</button></div>
 <div class="row"><span class="lbl">Random first player each new game</span><button class="${S.rf?'sel':''}" onclick="act('opt=rf&v=${S.rf?0:1}')">${S.rf?'On':'Off'}</button></div>
 <div class="row"><span class="lbl">Planechase (on the Table tab)</span><button class="${S.pce?'sel':''}" onclick="act('opt=pc&v=${S.pce?0:1}')">${S.pce?'On':'Off'}</button></div>
 ${tableRow(S.players.length)}</div>
 <div class="sec"><h3>Two games</h3>
 <div class="row"><span class="lbl">Second game (Game B)</span><button class="${S.two?'sel':''}" onclick="gameB(${S.two?0:1})">${S.two?'On':'Off'}</button></div>
 <p class="hint" style="text-align:left;margin:4px 0 0">For when the group splits into two tables. Each phone picks Game A or Game B at the top of the page. Each game has its own setup and options; saved names, stats and colours are shared. Turning it on moves this phone to Game B and asks how many players; Game A keeps going.</p></div>
 ${dispHTML()}<div class="sec"><h3>Player stats</h3>`;
 if(LI&&LI.stats.length)h+='<table><tr><th>Name</th><th>Won</th><th>Out</th><th>Scooped</th></tr>'+LI.stats.map(s=>`<tr><td>${esc(s[0])}</td><td>${s[1]}</td><td>${s[2]}</td><td>${s[3]}</td></tr>`).join('')+'</table>';
 else h+='<p class="hint" style="text-align:left">No results saved yet. Mark a winner under Game → Results.</p>';
 h+='<div class="row"><button onclick="lists().then(drawSetup)">Refresh</button>'+(LI&&LI.stats.length?'<button class="warn" onclick="statsReset()">Reset player stats</button>':'')+'</div></div>';
 const nm=(LI&&LI.names)||[];
 h+='<div class="sec"><h3>Saved names</h3>'+(nm.length?'<div class="row">'+nm.map((x,k)=>`<button onclick="snSheet(${k})">${esc(x)} ✎</button>`).join('')+
  '</div><p class="hint" style="text-align:left;margin:2px 0">Tap a name to fix its spelling or forget it.</p><div class="row"><button class="warn" onclick="namesClear()">Clear all saved names</button></div>'
  :'<p class="hint" style="text-align:left">No saved names. Names are saved when someone sits down or is renamed.</p>')+'</div>';
 $('p-setup').innerHTML=h;}
/* Setup: reset stats, forget saved names (asks first) */
function setupDo(q){return fetch('/act?'+q).then(()=>lists()).then(()=>{if(tab=='setup')drawSetup();});}
function statsReset(){if(confirm('Reset player stats? Every player\'s wins, outs and scoops go back to 0. This can\'t be undone.'))setupDo('statsreset=1');}
function namesClear(){if(confirm('Forget all saved names, and the commanders each one played before? Players at the table keep their names.'))setupDo('namesclear=1');}
function delName(k){const n=LI&&LI.names[k];if(n!=null&&confirm('Forget the saved name "'+n+'" and the commanders they played before? Seated players keep their names.'))setupDo('delname='+encodeURIComponent(n)).then(closeS);}
/* a saved name's menu: Rename (stats and seats follow; onto another saved name = merge) or Forget */
function snSheet(k){const n=LI&&LI.names[k];if(n==null)return;open=-1;kind='sn';
 showS(`<div class="row" style="justify-content:space-between"><b style="font-size:18px">${esc(n)}</b><button onclick="closeS()">Close</button></div>
 <div class="row"><input id="sni" maxlength="15" value="${esc(n)}" style="flex:1"><button class="go" onclick="snRename(${k})">Rename</button></div>
 <p class="hint" style="text-align:left">Renaming keeps this player's colour and moves their stats and commanders played before to the new name. If the new name already has stats, they're added together (and the commander lists put together). Anyone sitting at the table with this name is renamed too.</p>
 <div class="row"><button class="warn" onclick="delName(${k})">Forget this name</button></div><p id="snr" class="hint" style="text-align:left"></p>`);}
function snRename(k){const n=LI&&LI.names[k],v=$('sni').value.trim();if(n==null||!v||v==n)return closeS();
 if(/^P([1-9]|10)$/.test(v)){$('snr').textContent='P1 to P10 are empty-seat names: pick another name.';return;}
 const st=(LI.stats||[]).find(s=>s[0].toLowerCase()==v.toLowerCase()&&s[0]!=n);
 if((LI.names.includes(v)||st)&&!confirm(`"${v}" is already saved. Merge "${n}" into "${v}" (stats added together)?`))return;
 fetch('/act?renname='+encodeURIComponent(n)+'&to='+encodeURIComponent(v)).then(r=>r.json()).then(j=>{
  if(j.text!='ok'){$('snr').textContent='Could not rename it.';return;}closeS();load();lists().then(()=>{if(tab=='setup')drawSetup();});});}
/* Setup > Device: Wi-Fi and firmware */
/* links to the project on GitHub (from the board's releases address) */
function ghLinks(){const e=$('ghl'),r=DS&&DS.releases;if(!e||!r)return;const all=r.replace(/\/latest$/,''),repo=all.replace(/\/releases$/,'');
 e.innerHTML=`<p class="hint" style="text-align:left;margin:6px 0 2px"><a href="${esc(repo)}" target="_blank" style="color:#80cbc4">MTG-ESP Mini on GitHub</a> · <a href="${esc(all)}" target="_blank" style="color:#80cbc4">Downloads (all versions)</a><br>These need internet: they won't open while this phone is on the board's own hotspot.</p>`;}
function dset(){return fetch('/settings').then(r=>r.json()).then(j=>{DS=j;ghLinks();if(tab=='setup'&&S)drawSetup();});}
/* Setup > Device > Check free memory. Updates from GitHub need 64 KB free and
   36 KB in one piece (OTA_MIN_FREE / OTA_MIN_BLOCK in ota.cpp); below that
   the phone does the download. */
let MEM=null;
function memCheck(){MEM={wait:1};drawSetup();fetch('/mem',{cache:'no-store'}).then(r=>r.json()).then(j=>{MEM=j;}).catch(()=>{MEM={err:1};}).then(()=>{if(tab=='setup')drawSetup();});}
function memHTML(){const kb=b=>Math.round(b/1024)+' KB';
 if(!MEM)return '';if(MEM.wait)return 'Checking…';if(MEM.err)return "Couldn't reach the board";
 const ok=MEM.free>=64*1024&&MEM.block>=36*1024;
 return `<b>${kb(MEM.free)} free</b><br><span style="font-size:13px;opacity:.8">largest piece ${kb(MEM.block)} · lowest since start ${kb(MEM.min)}<br>${ok?'Enough for updates straight from GitHub':'Low: updates will go through the phone'}</span>`;}
function dispHTML(){if(!DS)return '<div class="sec"><h3>Device</h3><p class="hint">Loading…</p></div>';
 const ln=(k,v)=>`<div class="row"><span class="lbl">${k}</span><span>${v}</span></div>`;
 if(window.APP)return `<div class="sec"><h3>Host phone</h3>${DS.hotspot?ln('Hotspot',esc(DS.hotspot)):''}${ln('Address',DS.url?esc(DS.url):'no network')}${ln('Version',esc(DS.ver))}
 <div class="row"><button onclick="location.href='/join'">Show join codes</button></div>
 <p class="hint" style="text-align:left;margin:6px 0 0"><a href="${esc(DS.releases)}" target="_blank" style="color:#80cbc4">Get the latest app version</a> (needs internet)</p></div>`;
 const hs=esc(DS.hotspot)+(DS.apoff?(DS.apon===false?' · off while on home Wi-Fi':' · on (goes off on home Wi-Fi)'):'');
 const tc=DS.temp==null?'':ln('Chip temperature',DS.temp+' °C'+(DS.temp>=80?' · hot: give it some air':''));
 return `<div class="sec"><h3>Device</h3>${ln('Hotspot',hs)}
 ${ln('Home Wi-Fi',DS.home?esc(DS.home)+' · '+(DS.ip?esc(DS.ip):'connecting…'):'not set up')}
 ${DS.ip?ln('Address','http://'+esc(DS.mdns)+'.local'):''}${ln('Firmware',esc(DS.ver))}${tc}
 <div class="row"><span class="lbl">Free memory</span><span id="memv" style="text-align:right">${memHTML()}</span></div>
 <div class="row"><button onclick="memCheck()">Check free memory</button></div>
 <div class="row" style="margin-top:10px"><button onclick="location.href='/wifi'">Wi-Fi settings</button>
 <button onclick="if(confirm('Restart the device? The game is saved first.'))act('power=2')">Restart</button></div></div>`;}

/* ---------- firmware updates ----------
   1. the device downloads it from GitHub Releases (when it is on home
      Wi-Fi and has enough free memory)
   2. else this phone downloads it (from the Pages copy) and sends it over
   3. else a link to the file and a file picker */
function otaMsg(h){$('ota').innerHTML=h;}  /* outside #p-setup, so redraws keep it */
function vcmp(a,b){const p=v=>String(v).replace(/^v/i,'').split('.').map(x=>parseInt(x)||0);const x=p(a),y=p(b);
 for(let k=0;k<3;k++){if((x[k]||0)!=(y[k]||0))return (x[k]||0)<(y[k]||0)?-1:1;}return 0;}
async function otaCheck(){otaMsg('Checking…');let b=null;
 try{b=await (await fetch('/ota/check')).json();}catch(e){}
 if(b&&b.norelease)return otaManual(1);
 if(b&&b.lowmem)return otaPhone('The device is short on memory right now, so this phone will download the update and send it over.');
 if(b&&b.online&&b.latest){if(!b.newer)return otaMsg('Up to date (version '+esc(b.cur)+').');
  if(b.toobig)return otaMsg(`Version ${esc(b.latest)} is too big to install over Wi-Fi (${Math.round(b.size/1024)} KB, room for ${Math.round(b.slot/1024)} KB).
  Install the <b>-full.bin</b> file from <a href="${esc(DS.releases)}" target="_blank" style="color:#80cbc4">the downloads page</a> with a USB cable instead. That erases the saved game and settings.`);
  return otaMsg(`Version ${esc(b.latest)} is available. The device will download it from GitHub. <button class="go" onclick="otaPull()">Install</button>`);}
 otaPhone();}
async function otaPhone(why){otaMsg('Asking GitHub from this phone…');let L=null,nf=0;
 try{const r=await fetch(DS.pages+'latest.json',{cache:'no-store'});if(r.ok)L=await r.json();else nf=r.status==404;}catch(e){}
 if(!L||!L.version)return otaManual(nf);
 if(vcmp(L.version,DS.ver)<=0)return otaMsg('Up to date (version '+esc(DS.ver)+').');
 otaMsg(`Version ${esc(L.version)} is available. ${why||"The device can't reach the internet, so this phone will download it and send it over."}
 <button class="go" onclick="otaViaPhone('${esc(DS.pages+L.update)}')">Install</button>`);}
function otaManual(none){otaMsg((none?`No update is published on GitHub yet (GitHub answered, there's just no release).<br>
 To install a file you built yourself, pick the file ending in <b>-update.bin</b>:`:`Neither the device nor this phone could reach GitHub.<br>
 1. On a phone with internet, open <a href="${esc(DS.releases)}" target="_blank" style="color:#80cbc4">the downloads page</a> and save the file ending in <b>-update.bin</b>.<br>
 2. Come back to this page (on the device's Wi-Fi) and pick that file:`)+'<br><input type="file" accept=".bin" style="margin-top:6px;width:100%" onchange="if(this.files[0])otaSend(this.files[0])">');}
async function otaViaPhone(url){otaMsg('Downloading on this phone…');
 try{const r=await fetch(url,{cache:'no-store'});if(!r.ok)throw 0;otaSend(await r.blob());}catch(e){otaManual();}}
function otaSend(blob){const fd=new FormData(),x=new XMLHttpRequest();fd.append('fw',blob,'update.bin');
 x.upload.onprogress=e=>{if(e.lengthComputable)otaMsg('Sending to the device… '+Math.round(e.loaded*100/e.total)+'%');};
 x.onload=()=>{if(x.status==200)otaWait();else otaMsg('Update failed: '+esc(x.responseText)+'. The old version is still running.');};
 x.onerror=()=>otaMsg('Sending failed. Is this phone still on the device\'s Wi-Fi? The old version is still running.');
 x.open('POST','/ota/upload');x.send(fd);otaMsg('Sending to the device…');}
function otaPull(){otaMsg('Starting…');fetch('/ota/pull').then(r=>r.json()).then(j=>j.ok?otaPoll()
 :otaPhone('The device can\'t download it right now (low on memory or off home Wi-Fi), so this phone will download it and send it over.')).catch(()=>otaPoll());}
function otaPoll(){fetch('/ota/status').then(r=>r.json()).then(s=>{
 if(s.state=='error'){const m='The device couldn\'t download it ('+esc(s.msg)+'), so this phone will download it and send it over.';
  otaMsg(m+' Trying…');setTimeout(()=>otaPhone(m),1500);return;}
 if(s.state=='done')return otaWait();
 otaMsg('The device is downloading the update… '+s.pct+'%');setTimeout(otaPoll,1000);}).catch(()=>setTimeout(otaPoll,1500));}
function otaWait(){const old=DS.ver,t0=Date.now();otaMsg('Installed. The device is restarting…');
 const tick=()=>fetch('/settings',{cache:'no-store'}).then(r=>r.json()).then(j=>{DS=j;
  otaMsg(vcmp(j.ver,old)!=0?'Done: now running version '+esc(j.ver)+'.':'The device restarted on version '+esc(j.ver)+' (the update didn\'t take).');if(tab=='setup')drawSetup();})
  .catch(()=>{if(Date.now()-t0<120000)setTimeout(tick,2000);else otaMsg('The device hasn\'t come back yet. Reconnect this phone to its Wi-Fi and reload the page.');});
 setTimeout(tick,5000);}
function newGame(){const d=draft;if(!confirm('Start a new game'+(S.two?' for Game '+(G?'B':'A'):'')+': '+d.np+' players, '+d.life+' life? This clears life, counters and the timer.'))return;
 fetch('/act?newgame=1&np='+d.np+'&track='+d.track+'&life='+d.life).then(()=>Promise.all([fetch('/state').then(r=>r.json()),lists()]))
 .then(([s])=>{S=s;draft=null;SW=null;draw();seatWiz();});}

/* ---------- seating: pick a name, then tap the seat ----------
   Seats named P1..P8 count as empty. Moving a seated player onto
   someone else's seat swaps the two. */
let SW=null,SWH='';
const isDef=n=>/^P([1-9]|10)$/.test(n);   /* an empty seat: P1..P10 */
function seatWiz(keep){if(!S)return;const old=$('nmi')?$('nmi').value:'';open=-1;kind='w';if(!SW)SW={sel:null,from:-1};
 const P=S.players,n=P.length,lay=LY(n),sel=SW.sel;
 let h=`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Seat players</b><button class="go" onclick="closeS();setTab('table')">Done</button></div>
 <div id="swt" class="row">${sel?`<span style="flex:1">Tap the seat for <b>${esc(sel)}</b></span><button onclick="SW.sel=null;SW.from=-1;seatWiz(1)">Cancel</button>`
  :'<span style="opacity:.75;flex:1">Pick a name below (or type a new one), then tap their seat. Tap a seated player to move them.</span>'}</div>
 <div class="smap${sel?' pick':''}">`;
 for(let i=0;i<n;i++){const r=lay[i],p=P[i],e=isDef(p.name);
  h+=`<button class="${e?'emp':''}${SW.from==i?' sel':''}" style="left:${r[0]/3.2}%;top:${r[1]/2.4}%;width:${r[2]/3.2}%;height:${r[3]/2.4}%;background:${p.color};color:${p.text}" onclick="seatTap(${i})"><small>Seat ${i+1}</small>${e?'Empty':esc(p.name)}</button>`;}
 h+='</div>'+tableRow(n)+`<div class="row"><input id="nmi" maxlength="15" placeholder="New player name" autocapitalize="words" style="flex:1" onkeydown="if(event.key=='Enter')seatNew()"><button class="go" onclick="seatNew()">Add</button></div>`;
 const nm=(LI&&LI.names)||[],seated=P.map(p=>p.name);
 if(nm.length)h+='<h3>Saved names</h3><div class="row">'+nm.map((x,k)=>`<button class="${x==sel?'sel':''}${seated.includes(x)?' dim':''}" onclick="seatSel(LI.names[${k}])">${esc(x)}</button>`).join('')+
  '</div><p class="hint" style="text-align:left;margin:2px 0">Faded names are already seated.</p>';
 h+=`<div class="row" style="margin-top:10px"><button class="warn" onclick="seatClear()">Clear all seats</button></div>`;
 if(keep&&h==SWH&&$('sheet').style.display=='block')return;SWH=h;
 showS(h,keep);if(old)$('nmi').value=old;
 if(!LI)lists().then(()=>{if(kind=='w')seatWiz(1);});}
/* the "Table ends" buttons for n players (seating screen, Setup, Add a player); '' under 3 players */
function tableRow(n){if(n<3)return '';const o=seatOpt(n),e=o.e,b=o.b,ends=[['No ends',0],['Left end',1],['Right end',2]];
 if(n>=4)ends.push(['Both ends',3]);
 let h=`<div class="row"><span class="lbl">Table ends</span>${ends.map(([t,k])=>`<button class="${e==k?'sel':''}" onclick="seatSet(${n},${k},${b})">${t}</button>`).join('')}</div>`;
 if((n-nEnds(e))%2)h+=`<div class="row"><span class="lbl">Extra seat</span>${['Top side','Bottom side'].map((t,k)=>`<button class="${b==k?'sel':''}" onclick="seatSet(${n},${e},${k})">${t}</button>`).join('')}</div>`;
 return h;}
function seatSet(n,e,b){fetch('/act?opt='+(n%2?'os':'es')+'&v='+seatCode(n,e,b)).then(()=>fetch('/state')).then(r=>r.json()).then(s=>{S=s;draw();if(kind=='w')seatWiz(1);else if(kind=='a')addSheet(1);});}
function seatSel(x){SW.sel=x;SW.from=S.players.findIndex(p=>p.name==x);seatWiz(1);}
function seatNew(){const v=$('nmi').value.trim().slice(0,15);if(!v)return;$('nmi').value='';$('nmi').blur();seatSel(v);}
function seatTap(i){const P=S.players;
 if(!SW.sel){if(!isDef(P[i].name)){SW.sel=P[i].name;SW.from=i;seatWiz(1);}return;}
 const x=SW.sel,f=SW.from,E=encodeURIComponent;SW.sel=null;SW.from=-1;
 if(f==i)return seatWiz(1);
 /* a seated player moves with everything; a name from the list takes the seat */
 seatSend(f>=0?['swap='+f+'&with='+i]:['p='+i+'&name='+E(x)]);}
function seatClear(){if(!confirm('Clear the names from all seats?'))return;
 const q=[];S.players.forEach((p,i)=>{q.push('p='+i+'&name=P'+(i+1));q.push('p='+i+'&color=-1');});SW={sel:null,from:-1};seatSend(q);}
/* Me > Move to another seat: the player goes to the tapped seat with
   everything (life, counters, damage, team, colour...), done on the
   device in one step; whoever sat there swaps over. */
function moveSheet(){if(!S||!(me>=0&&me<S.players.length))return;open=-1;kind='m';
 const P=S.players,n=P.length,lay=LY(n);
 let h=`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Move ${esc(P[me].name)}</b><button onclick="closeS()">Cancel</button></div>
 <div class="row">Tap the seat to move to. Life, counters and damage move too. Someone already there swaps with you.</div>
 <div class="smap pick">`;
 for(let i=0;i<n;i++){const r=lay[i],p=P[i],e=isDef(p.name);
  h+=`<button class="${e?'emp':''}${i==me?' sel':''}" style="left:${r[0]/3.2}%;top:${r[1]/2.4}%;width:${r[2]/3.2}%;height:${r[3]/2.4}%;background:${p.color};color:${p.text}" onclick="moveTo(${i})"><small>Seat ${i+1}</small>${e?'Empty':esc(p.name)}</button>`;}
 showS(h+'</div>');}
function moveTo(t){const f=me;closeS();if(t==f)return;me=t;SS(MEK(),me);seatSend(['swap='+f+'&with='+t]);}
/* ---------- a player joins mid-game ----------
   Tap where they sit on the bigger table; everyone from that seat on moves
   one seat along (clockwise) with everything of theirs, done on the board
   in one step (/act?addseat=SEAT&life=L&name=N). */
let AP=null;
function addSheet(keep){if(!S)return;const P=S.players,n=P.length;
 if(n>=LMAX){alert('The table is full ('+LMAX+' players).');return;}
 const old=$('api')?$('api').value:null;open=-1;kind='a';if(!AP)AP={pos:n,life:S.life0};
 const N=n+1,lay=LY(N),pos=Math.min(AP.pos,n);
 let h=`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Add a player</b><button onclick="AP=null;closeS()">Cancel</button></div>
 <div class="row" style="opacity:.75">Tap where the new player sits. Everyone from that seat on moves one seat along, keeping their life, damage and counters.</div>
 <div class="smap pick">`;
 for(let i=0;i<N;i++){const r=lay[i],nw=i==pos,p=nw?null:P[i<pos?i:i-1],e=p&&isDef(p.name);
  h+=`<button class="${nw?'sel nwp':e?'emp':''}" style="left:${r[0]/3.2}%;top:${r[1]/2.4}%;width:${r[2]/3.2}%;height:${r[3]/2.4}%;background:${nw?'#fff':p.color};color:${nw?'#000':p.text}" onclick="AP.pos=${i};addSheet(1)"><small>Seat ${i+1}</small>${nw?'<span id="apn">New player</span>':e?'Empty':esc(p.name)}</button>`;}
 h+='</div>';
 if(n>1)h+=`<p class="hint" style="text-align:left;margin:0 0 6px">Turn order: after <b>${esc(P[(pos+n-1)%n].name)}</b>, before <b>${esc(P[pos%n].name)}</b>.</p>`;
 h+=tableRow(N)+apWarn(N);
 h+=`<div class="row"><span class="lbl">Name</span><input id="api" maxlength="15" placeholder="Name (optional)" autocapitalize="words" style="flex:1" oninput="apName()"></div>`;
 const seated=P.map(p=>p.name.toLowerCase()),nm=((LI&&LI.names)||[]).filter(x=>!seated.includes(x.toLowerCase()));
 if(nm.length)h+='<div class="row">'+nm.map(x=>`<button onclick="$('api').value=this.textContent;apName()">${esc(x)}</button>`).join('')+'</div>';
 h+=`<div class="row"><span class="lbl">Life</span><button onclick="apLife(-5)">−5</button><button onclick="apLife(-1)">−1</button><span class="num" id="apl">${AP.life}</span><button onclick="apLife(1)">+1</button><button onclick="apLife(5)">+5</button></div>
 <div class="row"><button class="go" style="flex:1" onclick="addGo()">Add player at seat ${pos+1}</button></div>`;
 showS(h,keep);if(old!=null){$('api').value=old;apName();}
 if(!LI)lists().then(()=>{if(kind=='a')addSheet(1);});}
function apName(){const v=$('api').value.trim();if($('apn'))$('apn').textContent=v||'New player';}
function apLife(d){AP.life=Math.min(999,Math.max(1,AP.life+d));$('apl').textContent=AP.life;}
function addGo(){const P=S.players,n=P.length,pos=Math.min(AP.pos,n),v=$('api').value.trim().slice(0,15);
 if(v&&!isDef(v)&&P.some(p=>p.name.toLowerCase()==v.toLowerCase())){alert(v+' is already at the table.');return;}
 const q='addseat='+pos+'&life='+AP.life+(v&&!isDef(v)?'&name='+encodeURIComponent(v):'');
 if(me>=pos&&me<n){me++;SS(MEK(),me);}           /* this phone's player moved one seat along */
 if(GW>=pos)GW++;
 AP=null;closeS();seatSend([q]);}
function seatSend(q){q.reduce((a,x)=>a.then(()=>fetch('/act?'+x)),Promise.resolve())
 .then(()=>Promise.all([fetch('/state').then(r=>r.json()),lists()])).then(([s])=>{S=s;draw();}).catch(()=>seatWiz(1));}

/* ---------- sheets: player, name, colour ---------- */
function closeS(){open=-1;kind='';SW=null;$('sheet').style.display='none';}
/* the Android app's back button: closes an open window, else goes to the
   Table tab. 0 = already there (the app then asks for a second press) */
function appBack(){if($('cdv').style.display=='block'){cvClose();return 1;}
 if($('sheet').style.display=='block'){if(kind=='b')bCancel();else{AP=null;closeS();}return 1;}
 if(tab!='table'){setTab('table');return 1;}window.scrollTo(0,0);return 0;}
function showS(h,keep){const st=$('sh').scrollTop;$('sh').innerHTML=h;$('sheet').style.display='block';if(keep)$('sh').scrollTop=st;}
function sheet(i,keep){if(!S||!S.players[i])return;open=i;kind='p';const p=S.players[i];
 let h=`<div class="row" style="justify-content:space-between"><b style="font-size:18px">${esc(p.name)}${p.out?' (out)':''}</b><button onclick="closeS()">Close</button></div>
 <div class="row" style="justify-content:center;font-size:40px;font-weight:800"><span style="position:relative">${p.life}${tgEl(i,'sd')}</span></div>
 <div class="row" style="justify-content:center"><button onclick="act('p=${i}&d=-5')">−5</button><button onclick="act('p=${i}&d=-1')">−1</button><button onclick="act('p=${i}&d=1')">+1</button><button onclick="act('p=${i}&d=5')">+5</button></div>
 <div class="row"><button onclick="${i==me?'setMe(-1)':'iAm('+i+')'}">${i==me?'★ This is me (tap to clear)':'This is me'}</button>
 <button onclick="act('partner=${i}&on=${p.pt?0:1}')">Partner: ${p.pt?'On':'Off'}</button></div>
 <div class="row"><span style="flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">Commander: ${cmdrs(p).length?cmdrLinks(p):'<span style="opacity:.6">not set</span>'}</span><button onclick="cmdrSheet(${i})">${cmdrs(p).length?'Change':'Set'}</button></div>
 <div class="row"><button onclick="nameSheet(${i})">Rename</button><button onclick="colorSheet(${i})"><span class="sw" style="display:inline-block;width:14px;height:14px;background:${p.color};vertical-align:-2px;border-width:1px"></span> Colour</button>
 <button onclick="act('p=${i}&team=${(p.tm+1)%5}')">Team ${TN[p.tm]}</button>
 ${p.out?`<button class="go" onclick="act('p=${i}&out=0')">Bring back</button>`:`<button class="warn" onclick="if(confirm('Knock this player out?'))act('p=${i}&out=1')">Knock out</button>`}</div>
 <div class="row">Result: ${[3,2,1,0].map(r=>`<button class="${p.r==r?'sel':''}" onclick="setRes(${i},${r})">${r?RN[r]:'None'}</button>`).join('')}</div>
 <h3>Commander damage taken</h3>`;
 S.players.forEach((q,s)=>{if(s==i)return;const cd=p.cmd[s]||[0,0];
  h+=`<div class="g"><span>${esc(q.name)}</span><button onclick="act('t=${i}&s=${s}&pt=0&d=-1')">−</button><b>${cd[0]}</b><button onclick="act('t=${i}&s=${s}&pt=0&d=1')">+</button></div>`;
  if(q.pt)h+=`<div class="g"><span>${esc(q.name)}'s partner</span><button onclick="act('t=${i}&s=${s}&pt=1&d=-1')">−</button><b>${cd[1]}</b><button onclick="act('t=${i}&s=${s}&pt=1&d=1')">+</button></div>`;});
 h+=`<h3>Counters</h3>`;
 p.c.forEach((v,k)=>{const nm=cName(k);if(!nm)return;h+=`<div class="g"><span>${esc(nm)}</span><button onclick="act('p=${i}&c=${k}&d=-1')">−</button><b>${k==7?(v?'Yes':'-'):v}</b><button onclick="act('p=${i}&c=${k}&d=1')">+</button></div>`;});
 if((S.cn||[]).some(x=>!x))h+=`<div class="row"><button onclick="newCounter()">+ Custom counter</button></div>`;
 h+=ucHTML(i,p);
 showS(h,keep);}
/* Undercity for seat i: where they are, and the rooms they can go to next */
function ucHTML(i,p){const r=p.uc,go=UX[r]||[1];
 let h=`<h3>Undercity${p.ud?` <span style="opacity:.6;font-size:12px">(completed ${p.ud}×)</span>`:''}</h3>`;
 h+=r?`<p class="hint" style="text-align:left;margin:0 0 6px"><b>${UR[r]}</b>: ${UE[r]}${r==9?' Dungeon complete.':''}</p>`:'<p class="hint" style="text-align:left;margin:0 0 6px">Not in the dungeon. Taking the initiative ventures in.</p>';
 if(p.up>0)h+=`<p class="hint" style="text-align:left;margin:0 0 6px;color:#ffd54f">Venture${p.up>1?' ('+p.up+' waiting)':''}: pick the next room.</p>`;
 h+='<div class="row">'+go.map(n=>`<button class="${p.up>0?'go':''}" onclick="act('p=${i}&uc=${n}')">${r==0||r==9?'Enter':'Go to'} ${UR[n]}</button>`).join('');
 if(r)h+=`<button onclick="act('p=${i}&uc=back')">Back a room</button>`;
 if(p.up>0)h+=`<button onclick="act('p=${i}&uc=skip')">Skip</button>`;
 return h+'</div>';}
function newCounter(){const k=(S.cn||[]).findIndex(x=>!x);if(k<0)return;const t=prompt('Name the new counter (everyone at the table gets it)','');
 if(t&&t.trim())act('cname='+k+'&name='+encodeURIComponent(t.trim()));}
function renameCounter(k){const t=prompt('New name',S.cn[k]);if(t&&t.trim())act('cname='+k+'&name='+encodeURIComponent(t.trim()));}
function customHTML(){const C=S.cn||[];let h='<div class="sec"><h3>Custom counters</h3><p class="hint" style="text-align:left;margin:0 0 6px">Every player gets these in their counters. Kept for the next game.</p>';
 C.forEach((c,k)=>{if(!c)return;h+=`<div class="row"><span style="flex:1">${esc(c)}</span><button onclick="renameCounter(${k})">Rename</button><button class="warn" onclick="if(confirm('Remove this counter from every player?'))act('cname=${k}&name=')">Remove</button></div>`;});
 if(C.some(x=>!x))h+='<div class="row"><button onclick="newCounter()">+ Custom counter</button></div>';else h+='<p class="hint" style="text-align:left;margin:0">All 4 slots used.</p>';
 return h+'</div>';}
function back(i){if(kind!='p'&&open>=0&&tab!='setup')sheet(i);else closeS();}
function nameSheet(i){open=i;kind='n';const p=S.players[i];
 const go=()=>`(function(){const v=$('nmi').value.trim();if(v)act('p=${i}&name='+encodeURIComponent(v)).then(()=>back(${i}));})()`;
 let h=`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Name for seat ${i+1}</b><button onclick="back(${i})">Back</button></div>
 <div class="row"><input id="nmi" maxlength="15" value="${esc(p.name)}" style="flex:1"><button class="go" onclick="${go()}">Save</button></div>`;
 const nm=(LI&&LI.names)||[];
 if(nm.length)h+='<h3>Saved names</h3><div class="row">'+nm.map(n=>`<button onclick="act('p=${i}&name='+encodeURIComponent(${JSON.stringify(n).replace(/"/g,'&quot;')})).then(()=>back(${i}))">${esc(n)}</button>`).join('')+'</div>';
 showS(h);if(!LI)lists().then(()=>{if(kind=='n'&&open==i){const v=$('nmi').value;nameSheet(i);$('nmi').value=v;}});}
/* commander (and partner) card names for seat i: shown on the table, tap = Scryfall */
function cmdrSheet(i,fresh){open=i;kind='k';const p=S.players[i],cm=p.cm||['',''];CMF=0;
 if(!fresh){CMV=[cm[0]||'',cm[1]||''];CMS=[null,null];CMT.forEach(clearTimeout);}
 const box=(k,ph)=>`<input id="cmi${k}" maxlength="39" value="${esc(cm[k])}" placeholder="${ph}" autocomplete="off" autocapitalize="words" style="flex:1;min-width:0" onfocus="CMF=${k}" oninput="cmType(${k})" onkeydown="if(event.key=='Enter')cmdrSave(${i})">`;
 let h=`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Commander for ${esc(p.name)}</b><button onclick="back(${i})">Back</button></div>
 <div class="row">${box(0,'Type a few letters, then pick')}</div><div class="cmr" id="cmr0"></div>`;
 h+=p.pt?`<div class="row">${box(1,'Partner: type, then pick')}</div><div class="cmr" id="cmr1"></div>`:`<p class="hint" style="text-align:left;margin:0 0 6px">Two commanders? Turn Partner on in the seat's sheet first.</p>`;
 /* commanders this player used before (the board remembers them by name, newest first): tap = into the box */
 const hi=cmdHist(p.name);
 if(hi.length)h+=`<h3>Played before</h3><div class="row">`+hi.map(c=>`<span class="chp"><button onclick="cmPick(this)" data-c="${esc(c)}">${esc(c)}</button><button class="x" onclick="cmForget(${i},this)" data-c="${esc(c)}" aria-label="Forget">✕</button></span>`).join('')+`</div>`;
 h+=`<p id="cmmsg" style="color:#ffb74d;font-size:14px;margin:4px 0"></p><div class="row"><button class="go" onclick="cmdrSave(${i})">Save</button><button onclick="[0,1].forEach(k=>{if($('cmi'+k)){$('cmi'+k).value='';cmType(k);}})">Clear</button></div>
 <p class="hint" style="text-align:left;margin:0">Shown at the bottom of the seat on the table. Tap the name there to look the card up on Scryfall.${isDef(p.name)?'':' Commanders saved here are offered again next time '+esc(p.name)+' plays.'}</p>`;
 showS(h);[0,1].forEach(cmDraw);
 if(!fresh){setTimeout(()=>{const e=$('cmi0');if(e&&!cm[0]&&!hi.length)e.focus();},50);
  /* redraw only if the "Played before" list really changed, and keep the typing and the cursor's box (a redraw took the keyboard away and lost a quick Enter) */
  lists().then(()=>{if(kind=='k'&&open==i&&cmdHist(p.name).join('\n')!=hi.join('\n')){const v=[0,1].map(k=>$('cmi'+k)?$('cmi'+k).value:null),f=CMF,a=document.activeElement.id;cmdrSheet(i,true);v.forEach((x,k)=>{if(x!=null&&$('cmi'+k))$('cmi'+k).value=x;});[0,1].forEach(cmDraw);if(/^cmi/.test(a)&&$(a))$(a).focus();CMF=f;}});}}
let CMF=0;   /* the commander box a "Played before" tap fills: the last one tapped into */
function cmdHist(n){if(!LI||!LI.cmdh||isDef(n))return [];const l=n.toLowerCase(),e=LI.cmdh.find(x=>x[0].toLowerCase()==l);return e?e.slice(1):[];}
function cmPick(b){const c=b.dataset.c;let k=CMF;if(!$('cmi'+k))k=0;cmSet(k,c);
 if(k==0&&$('cmi1'))CMF=1;}   /* with Partner on, the next tap fills the partner box */
function cmForget(i,b){const c=b.dataset.c;if(!confirm(`Forget ${c} for ${S.players[i].name}?`))return;
 const v=[0,1].map(k=>$('cmi'+k)?$('cmi'+k).value:null),f=CMF;
 fetch('/act?chdel='+encodeURIComponent(S.players[i].name)+'&card='+encodeURIComponent(c)).then(()=>lists()).then(()=>{if(kind=='k'&&open==i){cmdrSheet(i,true);v.forEach((x,k)=>{if(x!=null&&$('cmi'+k))$('cmi'+k).value=x;});[0,1].forEach(cmDraw);CMF=f;}});}
/* Commanders come from Scryfall's list, so a typo can't be saved: typing searches it
   (this phone asks Scryfall itself, so it needs internet) and a tap picks the card.
   Fine to save: an empty box, a picked card, a "Played before" one, the one already set
   (CMV holds the accepted text of each box). Without internet, or for a card that isn't
   listed, "Use as typed" accepts it. Scryfall allows 2 searches a second (30 s pause
   after a "too many" answer) and asks for answers to be kept. */
let CMV=['',''],CMS=[null,null],CMT=[0,0],CMC={},CMP=Promise.resolve(),CMN=0,CMX=0;
const cmKey=t=>t.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^\p{L}\p{N}]+/gu,' ').trim();
/* what the board stores: the front face's name, 39 bytes at most, cut after a whole word */
function cmCut(n){n=n.split(' // ')[0];const b=t=>new TextEncoder().encode(t).length;
 while(b(n)>39)n=n.includes(' ')?n.slice(0,n.lastIndexOf(' ')).replace(/[ ,&-]+$/,''):n.slice(0,-1);return n;}
function cmOk(k){const e=$('cmi'+k),v=e?e.value.trim():'';return !v||v==CMV[k];}
/* all=1 (Tools > Card lookup): any card, not only commanders. all=2: q is a whole Scryfall search */
function cmAsk(q,all){const key=(all==2?'#':all?'*':'')+q;if(CMC[key])return Promise.resolve(CMC[key]);
 const off={st:'off',list:[]};
 const go=()=>{if(CMC[key])return CMC[key];if(Date.now()<CMX)return off;CMN=Date.now()+600;
  const c=new AbortController(),t=setTimeout(()=>c.abort(),8000);
  const u=all==2?q:(all?'':'(is:commander or t:background) ')+q.split(' ').map(w=>'name:"'+w+'"').join(' ');
  return F0('https://api.scryfall.com/cards/search?unique=cards&order=edhrec&q='+encodeURIComponent(u),{signal:c.signal}).then(r=>{
   if(r.status==404)return {data:[]};             /* Scryfall's answer for no matches */
   if(r.status==429)CMX=Date.now()+30000;
   if(!r.ok)throw 0;return r.json();}).then(j=>{
   const l=(j.data||[]).map(x=>({n:String(x.name||''),t:String(x.type_line||'').split(' // ')[0],u:String(x.scryfall_uri||''),c:cvCard(x)})).filter(x=>x.n);
   if(all!=2)l.forEach(x=>CVN[x.n]=x);
   /* names that start with the typing first, then the most played */
   const a=l.filter(x=>cmKey(x.n).startsWith(q)),b=l.filter(x=>!cmKey(x.n).startsWith(q));
   if(all==1)a.sort((x,y)=>clSame(y,q)-clSame(x,q));   /* the exact name on top: "Opt" before "Opt..." */
   return CMC[key]={st:l.length?'list':'none',list:a.concat(b)};}).catch(()=>off).finally(()=>clearTimeout(t));};
 return CMP=CMP.then(()=>new Promise(d=>setTimeout(d,Math.max(0,CMN-Date.now())))).then(go);}
function cmFind(k){const q=cmKey($('cmi'+k).value);if(!q){CMS[k]={st:'none',list:[]};cmDraw(k);return Promise.resolve();}
 CMS[k]={st:'wait',list:[]};cmDraw(k);
 return cmAsk(q).then(r=>{const e=$('cmi'+k);if(kind!='k'||!e||cmOk(k)||cmKey(e.value)!=q)return;   /* typed on, or closed */
  CMS[k]=r;cmDraw(k);});}
function cmType(k){clearTimeout(CMT[k]);CMS[k]=null;$('cmmsg').textContent='';
 if(!cmOk(k)&&cmKey($('cmi'+k).value).length>2){CMS[k]={st:'wait',list:[]};CMT[k]=setTimeout(()=>{if(kind=='k'&&$('cmi'+k)&&!cmOk(k))cmFind(k);},500);}
 cmDraw(k);}
function cmSet(k,n){clearTimeout(CMT[k]);n=cmCut(n);$('cmi'+k).value=n;CMV[k]=n;CMS[k]={st:'sel',list:[]};$('cmmsg').textContent='';cmDraw(k);}
function cmTake(k,b){cmSet(k,b.dataset.c);if(k==0&&$('cmi1'))CMF=1;}
function cmTyped(k,ask){const v=$('cmi'+k).value.trim();
 if(ask&&!confirm(`Use "${v}" exactly as typed? It wasn't picked from Scryfall's list.`))return;cmSet(k,v);}
function cmDraw(k){const e=$('cmr'+k),s=CMS[k];if(!e)return;const typed=(t,a)=>`<button onclick="cmTyped(${k},${a})">${t}</button>`;let h='';
 if(s&&s.st=='wait')h='<p>Searching Scryfall…</p>';
 else if(s&&s.st=='sel'&&$('cmi'+k).value)h='<p class="ok">✓ Selected</p>';
 else if(s&&s.st=='off')h="<p>Can't reach Scryfall. This phone needs internet: mobile data on, or the house Wi-Fi.</p>"+`<button onclick="cmFind(${k})">Try again</button>`+typed('Use as typed',0);
 else if(s&&s.st=='none')h='<p>No commander with that name on Scryfall. Check the spelling.</p>'+typed('Use as typed anyway',1);
 else if(s&&s.st=='list'){const m=s.list.length-6;
  h='<p>Pick the card:</p>'+s.list.slice(0,6).map(x=>`<button onclick="cmTake(${k},this)" data-c="${esc(x.n)}">${esc(x.n)}<small>${esc(x.t)}</small></button>`).join('')+
   (m>0?`<p>${m} more: type more of the name.</p>`:'')+typed('Not listed? Use as typed',1);}
 e.innerHTML=h;}
/* a name typed out in full counts as picked (with Scryfall's spelling); anything else waits for a pick */
function cmdrSave(i){const bad=[0,1].filter(k=>$('cmi'+k)&&!cmOk(k));
 if(!bad.length){const q=[0,1].filter(k=>$('cmi'+k)).map(k=>act('p='+i+'&ck='+k+'&cmdr='+encodeURIComponent($('cmi'+k).value.trim())));
  Promise.all(q).then(()=>back(i));return;}
 Promise.all(bad.map(k=>{clearTimeout(CMT[k]);const q=cmKey($('cmi'+k).value);return cmFind(k).then(()=>{const s=CMS[k];
  if(kind!='k'||open!=i||!$('cmi'+k)||cmKey($('cmi'+k).value)!=q||!s)return;
  const x=s.list.find(x=>[x.n,x.n.split(' // ')[0],cmCut(x.n)].some(n=>cmKey(n)==q));if(x)cmSet(k,x.n);});})).then(()=>{
  if(kind!='k'||open!=i)return;
  if([0,1].every(cmOk))cmdrSave(i);else $('cmmsg').textContent='Not saved yet: pick the card from the list first.';});}
/* ---------- a card over the game: picture and text from Scryfall, so nobody leaves the page (or full screen) ----------
   Used by Card lookup, commander names (kind 'c') and Planechase (kind 'p'). Cards already found by a search
   are kept (CVN), so they need no second request. The link itself still goes to Scryfall if held. */
let CVN={},CVK=0,CVD=null,CVR=[];
const cvU=x=>x.u.startsWith('https://scryfall.com/')?x.u:SF(x.n);
const cvA=(k,n,u,c,t)=>`<a href="${esc(u)}" target="_blank" rel="noopener" data-k="${k}" data-c="${esc(n)}"${c} onclick="return cvTap(event,this)">${t}</a>`;
function cvTap(e,a){e.stopPropagation();cvOpen(a.dataset.k,a.dataset.c,a.href);return false;}
/* what's kept of Scryfall's answer: pictures (its own only) and each face's text */
function cvCard(x){const f=x.card_faces&&x.card_faces.length?x.card_faces:[x],im=(x.image_uris?[x]:f).map(y=>y.image_uris&&String(y.image_uris.normal||'')).filter(u=>/^https:\/\/[a-z0-9-]+\.scryfall\.(io|com)\//.test(u));
 return {im,f:f.map(y=>({n:String(y.name||''),m:String(y.mana_cost||''),t:String(y.type_line||x.type_line||''),o:String(y.oracle_text||''),
  p:y.power!=null?y.power+'/'+y.toughness:y.loyalty!=null?'Loyalty '+y.loyalty:y.defense!=null?'Defense '+y.defense:''}))};}
function cvFind(k,n){if(k=='p')return cmAsk(PSQ(n),2).then(r=>r.st=='list'?r.list[0]:r.st);
 if(CVN[n])return Promise.resolve(CVN[n]);
 const q=cmKey(n);if(!q)return Promise.resolve('none');
 /* a commander's saved name can be cut short or typed by hand: the exact card, else one that starts that way */
 return cmAsk(q,1).then(r=>r.st!='list'?r.st:r.list.find(x=>clSame(x,q))||r.list.find(x=>cmKey(x.n).startsWith(q))||'none');}
function cvClose(){CVK++;CVD=null;$('cdv').style.display='none';$('cvb').innerHTML='';}
function cvOpen(k,n,u){const id=++CVK,link=(u,t)=>`<p><a href="${esc(u)}" target="_blank" rel="noopener" style="color:#80cbc4">${t}</a></p>`;
 const show=(t,h)=>{$('cvb').innerHTML=`<div id="cvh"><b>${esc(t)}</b><button onclick="cvClose()">Close</button></div>`+h;$('cdv').style.display='block';$('cdv').scrollTop=0;};
 show(n,'<p>Getting the card from Scryfall…</p>');
 cvFind(k,n).then(x=>{if(id!=CVK)return;                /* closed, or another card opened */
  if(x=='off'){CVD=[k,n,u];return show(n,'<p>Can\'t get the card from Scryfall. This phone needs internet: mobile data on, or the house Wi-Fi.</p><button class="go" onclick="cvOpen(...CVD)">Try again</button>');}
  if(typeof x=='string')return show(n,'<p>Scryfall has no card with that name.</p>'+link(u,'Search on Scryfall'));
  CVR=[];
  show(x.n,x.c.im.map((s,j)=>`<div class="cvi" id="cvi${j}" style="display:none"><img alt="" src="${esc(s)}" onload="cvPic(${j})"></div>`).join('')+
   (x.c.im.length?'<div class="row" style="justify-content:center"><button onclick="cvTurn()">Rotate card</button></div>':'')+
   x.c.f.map(f=>`<div class="cvt"><b>${esc(f.n)}</b> ${esc(f.m)}<i>${esc(f.t)}${f.p?' · '+esc(f.p):''}</i><div>${esc(f.o)}</div></div>`).join('')+link(cvU(x),'Open on Scryfall'));
 });}
/* Planes are printed sideways: an upright picture of one is turned. "Rotate card" turns any card a quarter */
function cvPic(j,t){const b=$('cvi'+j),i=b&&b.firstChild;if(!i||!i.naturalWidth)return;const w=i.naturalWidth,h=i.naturalHeight;
 if(CVR[j]==null)CVR[j]=h>w&&/^(Plane|Phenomenon)\b/.test($('cvb').querySelector('.cvt i').textContent)?1:0;
 if(t)CVR[j]=(CVR[j]+1)%4;
 const s=CVR[j]%2,W=s?h:w,H=s?w:h;b.style.cssText=`max-width:${W>H?496:340}px;aspect-ratio:${W}/${H}`;
 i.style.width=(s?100*w/h:100)+'%';i.style.transform=`translate(-50%,-50%) rotate(${90*CVR[j]}deg)`;}
function cvTurn(){document.querySelectorAll('.cvi').forEach((b,j)=>cvPic(j,1));}
/* Tools > Card lookup: up to 6 matching cards while typing (same search as the commander
   box), each opens over the game (cvOpen), and always last a plain Scryfall search for the text */
let CLT=0;
const clSame=(x,q)=>x.n.split(' // ').concat(x.n).some(n=>cmKey(n)==q)?1:0;
function clType(){clearTimeout(CLT);const q=cmKey($('cardq').value);if(q.length<3){clDraw(null);return;}
 clDraw({st:'wait'});CLT=setTimeout(clFind,500);}
function clClear(){clearTimeout(CLT);$('cardq').value='';clDraw(null);$('cardq').focus();}
function clFind(){const q=cmKey($('cardq').value);if(!q)return;clDraw({st:'wait'});
 cmAsk(q,1).then(r=>{if(cmKey($('cardq').value)==q)clDraw(r);});}   /* else: typed on */
function clDraw(s){const v=$('cardq').value.trim(),st=s&&s.st,to=(u,c,t)=>`<a href="${esc(u)}" target="_blank" rel="noopener"${c}>${t}</a>`;let h='';
 if(st=='wait')h='<p>Searching Scryfall…</p>';
 else if(st=='off')h='<p>Can\'t get the list from Scryfall. This phone needs internet: mobile data on, or the house Wi-Fi.</p><button onclick="clFind()">Try again</button>';
 else if(st=='none')h='<p>No card with that name.</p>';
 else if(st=='list')h=s.list.slice(0,6).map(x=>cvA('c',x.n,cvU(x),'',esc(x.n)+`<small>${esc(x.t)}</small>`)).join('');
 if(v)h+=to(SF(v),' class="all"',`Search Scryfall for “${esc(v)}”`);
 $('clr').innerHTML=h;$('cardx').style.display=$('cardq').value?'block':'none';}
function colorSheet(i){open=i;kind='c';const p=S.players[i];
 let h=`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Colour for ${esc(p.name)}</b><button onclick="back(${i})">Back</button></div>
 <div class="row"><button class="${p.ci<0&&!p.lc?'sel':''}" onclick="act('p=${i}&color=-1').then(()=>back(${i}))">Seat default</button>
 <button class="${p.lc?'sel':''}" onclick="act('p=${i}&color=-2').then(()=>back(${i}))">Life colour</button></div>`;
 if(LI){h+='<div class="pal">'+LI.pal.map((c,k)=>`<button class="${p.ci==k?'sel':''}" style="background:${c[1]}" onclick="act('p=${i}&color=${k}').then(()=>back(${i}))">${esc(c[0])}</button>`).join('')+'</div>';
  const made=LI.pal.map((c,k)=>[c,k]).filter(x=>x[0][2]);
  if(made.length)h+='<h3>Your colours</h3><div class="row">'+made.map(([c,k])=>`<button style="background:${c[1]};text-shadow:0 0 3px #000" onclick="delColor(${i},${k})">${esc(c[0])} ✕</button>`).join('')+'</div>';
  h+=`<h3>New colour</h3><div class="row"><input type="range" min="0" max="350" step="10" value="${HU}" style="flex:1" oninput="HU=+this.value;$('nsw').style.background=hsv(HU,SH)"><span id="nsw" class="sw" style="display:inline-block;background:${hsv(HU,SH)}"></span></div>
  <div class="row">${SHD.map((d,k)=>`<button class="${SH==k?'sel':''}" onclick="SH=${k};colorSheet(${i})">${d[0]}</button>`).join('')}
  <button class="go" onclick="newColor(${i})">Save &amp; use</button></div>
  <p class="hint" style="text-align:left;margin:2px 0" id="ncres">Up to 8 of your own colours.</p>`;}
 else{h+='<p class="hint">Loading colours…</p>';lists().then(()=>{if(kind=='c'&&open==i)colorSheet(i);});}
 showS(h,true);}
/* same shades and maths as the display's colour maker */
const SHD=[['Vivid',90,95],['Pastel',45,100],['Deep',100,60]];
function hsv(hue,k){const s=SHD[k][1],v=SHD[k][2],h=((hue%360)+360)%360,reg=Math.floor(h/60),rem=Math.floor((h%60)*255/60),vv=Math.floor(v*255/100);
 const p=Math.floor(vv*(100-s)/100),q=Math.floor(vv*(100-Math.floor(s*rem/255))/100),t=Math.floor(vv*(100-Math.floor(s*(255-rem)/255))/100);
 const c=[[vv,t,p],[q,vv,p],[p,vv,t],[p,q,vv],[t,p,vv],[vv,p,q]][Math.min(reg,5)];
 return '#'+c.map(x=>x.toString(16).padStart(2,'0')).join('');}
function newColor(i){fetch('/act?p='+i+'&newcolor='+HU+'&shade='+SH).then(r=>r.json()).then(j=>{
 if(j.text=='full'){$('ncres').textContent='8 colours saved already: delete one above first.';return;}
 lists().then(()=>{load();back(i);});});}
function delColor(i,k){if(!confirm('Delete this colour? Players using it go back to their seat colour.'))return;
 fetch('/act?delcolor='+k).then(()=>lists()).then(()=>{load();colorSheet(i);});}

/* ---------- main loop ---------- */
function draw(){meFollow();if(S.active!==GWA){GWA=S.active;GW=-1;}   /* the turn moved: Group life change follows it */
 $('gsw').innerHTML=S.two?['A','B'].map((x,k)=>`<button class="${G==k?'on':''}" onclick="pickGame(${k})">Game ${x}</button>`).join(''):'';
 document.querySelectorAll('#nav button').forEach(b=>b.classList.toggle('on',b.dataset.t==tab));
 ['table','me','game','tools','setup'].forEach(t=>$('p-'+t).style.display=t==tab?'block':'none');
 $('p-turn').style.display=(tab=='table'||tab=='me')?'block':'none';
 const pcOn=tab=='table'&&S.pce;$('p-plane').style.display=pcOn?'block':'none';if(pcOn&&!PC)plane();$('p-ota').style.display=tab=='setup'&&!window.APP?'block':'none';
 $('pz').textContent=S.paused?'Resume':'Pause';$('trk').textContent='Turn Tracker: '+(S.tracker?'ON':'OFF');
 if(tab=='table')drawTable();else if(tab=='me')drawMe();else if(tab=='game')drawGame();else if(tab=='setup')drawSetup();
 if(open>=0&&kind=='p')sheet(open,true);if(kind=='w')seatWiz(true);}
/* one request at a time; after a tap (now=1) with one already on its way, ask again
   when it's back, since that answer may be from before the tap */
let again=0;
function load(now){if(busy){if(now)again=1;return;}busy=true;again=0;const g0=G;fetch('/state').then(r=>r.json()).then(s=>{busy=false;if(again)setTimeout(load,0);
 if(G!=g0)return;                     /* switched games while this was on its way */
 if(s.g!=G){setGame(s.g);if(s.two||location.pathname!='/')gUrl();}   /* Game B is off: back to A (and /game/A) */
 else if(s.two)gUrl();                /* two games: the address shows which one */
 S=s;if(me>=S.players.length)me=-1;
 const a=document.activeElement;if(a&&a.tagName=='INPUT')return;draw();}).catch(()=>{busy=false;again=0;});}
function chart(){Promise.all([fetch('/chart').then(r=>r.json()),fetch('/state').then(r=>r.json())]).then(([c,s])=>{
 const cv=$('cv'),x=cv.getContext('2d'),W=cv.width,H=cv.height,N=40,n=s.players.length;let span=60000;
 c.ev.forEach(e=>{if(e[0]<n)span=Math.max(span,e[2]);});
 let lines=[],mn=1e9,mx=-1e9;
 for(let p=0;p<n;p++){let pts=[];for(let k=0;k<N;k++){const before=span*(N-1-k)/(N-1);let life=s.players[p].life;
  for(const e of c.ev){if(e[2]<=before){if(e[0]==p)life-=e[1];}else break;}pts.push(life);mn=Math.min(mn,life);mx=Math.max(mx,life);}lines.push(pts);}
 if(mx-mn<10){const m=(mx+mn)/2;mn=m-5;mx=m+5;}mn-=2;mx+=2;
 x.clearRect(0,0,W,H);x.strokeStyle='#333';x.lineWidth=1;for(let g=0;g<=4;g++){const y=H*g/4;x.beginPath();x.moveTo(0,y);x.lineTo(W,y);x.stroke();}
 x.fillStyle='#888';x.font='20px sans-serif';x.fillText(Math.round(mx),4,20);x.fillText(Math.round(mn),4,H-6);
 lines.forEach((pts,p)=>{x.strokeStyle=s.players[p].color;x.lineWidth=4;x.beginPath();pts.forEach((v,k)=>{const X=W*k/(N-1),Y=H-(v-mn)/(mx-mn)*H;k?x.lineTo(X,Y):x.moveTo(X,Y);});x.stroke();});
 $('leg').innerHTML=s.players.map(p=>`<span style="color:${p.color}">■ ${esc(p.name)} ${p.life}</span>`).join('')+`<span style="opacity:.6">last ${Math.ceil(span/60000)} min</span>`;});}
addEventListener('resize',()=>S&&draw());
if(!['table','me','game','tools','setup'].includes(tab))tab='table';
if(window.APP){$('wl').textContent='Join';$('wl').href='/join';
 /* the host's own screen (the app marks itself): the app asks before stopping */
 if(navigator.userAgent.includes('MTGESPHost'))$('hl').innerHTML+='<a href="mtgesp://stop" style="color:#ff8a80">Stop hosting</a>';}
/* the app, playing in a game that a board or another phone hosts */
if(navigator.userAgent.includes('MTGESPJoin'))$('hl').innerHTML+='<a href="mtgesp://leave" style="color:#ff8a80">Leave</a>';
/* Full screen (hides the browser's address bar). Android and iPad: a tap switches it. iPhones can't, so the
   tap explains Add to Home Screen. Not shown in the app's own screen or when opened from a home screen icon. */
const FE=document.documentElement,FR=FE.requestFullscreen||FE.webkitRequestFullscreen,fsOn=()=>document.fullscreenElement||document.webkitFullscreenElement;
function fsTap(){if(fsOn())return void(document.exitFullscreen||document.webkitExitFullscreen).call(document);
 if(FR){const r=FR.call(FE);if(r&&r.catch)r.catch(()=>{});return;}
 open=-1;kind='fs';showS(`<div class="row" style="justify-content:space-between"><b style="font-size:18px">Hide the address bar</b><button onclick="closeS()">Close</button></div>
 <p style="line-height:1.5">iPhones only allow this from a home screen icon:</p><ol style="line-height:1.6;padding-left:22px"><li>Open <b>${esc(location.host)}</b> in Safari.</li><li>Tap <b>Share</b>, then <b>Add to Home Screen</b>.</li><li>Open the game from the new icon.</li></ol>
 <p class="hint" style="text-align:left">The icon always opens this address. If the game's address changes, add it again. You may have to pick your seat again on the Me tab the first time.</p>`);}
function fsDraw(){const app=/MTGESP(Host|Join)/.test(navigator.userAgent),own=navigator.standalone||matchMedia('(display-mode:standalone)').matches;
 $('fs').style.display=!app&&!own&&(FR||/iPhone|iPod/.test(navigator.userAgent))?'':'none';$('fs').textContent=fsOn()?'Exit full':'Full screen';}
['fullscreenchange','webkitfullscreenchange'].forEach(e=>document.addEventListener(e,fsDraw));fsDraw();
drawMana();load();setTab(tab);setInterval(load,1000);setInterval(()=>{if(tab=='table'&&S&&S.pce)plane();if(tab=='setup')dset();},5000);
</script></body></html>)HTML";

#endif
