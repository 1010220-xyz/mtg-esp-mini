package xyz.mtgesp.mini;

import android.Manifest;
import android.annotation.SuppressLint;
import android.annotation.TargetApi;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Insets;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.RouteInfo;
import android.net.Uri;
import android.net.wifi.WifiNetworkSpecifier;
import android.os.Build;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.IOException;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.NetworkInterface;
import java.net.Socket;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

/**
 * Start screen (host a game, or join one), then the same page every
 * player gets. Join codes and "Stop hosting" are links at the top of the
 * page; a line above it shows only when something needs attention.
 */
public class MainActivity extends Activity {
    private static final int BG = 0xFF0D0D12, ASK_WIFI = 1, ASK_HOTSPOT = 2, ASK_CAMERA = 3;
    private static final String BLANK = "about:blank";

    private LinearLayout root, start, joinBox, games, scanBox;
    private ScanView scan;
    private ScrollView startView;
    private TextView status, startMsg, joinMsg;
    private WebView web;
    private String userAgent, loaded = BLANK;  /* loaded: the page's address */
    private Relay relay;                       /* a joined game */
    private volatile int search;               /* counts up: an older search stops */
    private boolean searching;
    private ConnectivityManager.NetworkCallback hostWifi;      /* the host's hotspot, joined with its code */
    private volatile Network hostNet;
    private long lastBack;
    private Toast toast;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        root = column();
        root.setBackgroundColor(BG);
        root.setOnApplyWindowInsetsListener((v, in) -> {      /* keep clear of the camera, system bars and keyboard */
            pad(v, in);
            return in;
        });

        status = text("", 13);
        status.setTextColor(0xFFFFD54F);
        status.setPadding(dp(10), dp(6), dp(10), dp(6));
        root.addView(status);

        start = column();
        start.setGravity(Gravity.CENTER);
        start.setPadding(dp(24), dp(24), dp(24), dp(24));
        TextView title = text("MTG-ESP Mini", 28);
        title.setGravity(Gravity.CENTER);
        start.addView(title);
        TextView sub = text("Host: this phone runs the game and everyone else joins it.\nJoin: play in a game that's already running.", 16);
        sub.setGravity(Gravity.CENTER);
        sub.setPadding(0, dp(8), 0, dp(24));
        start.addView(sub);
        start.addView(button("Host on this Wi-Fi", v -> ask(false)), wide());
        start.addView(button("No Wi-Fi: use this phone's hotspot", v -> ask(true)), wide());
        start.addView(button("Join a game", v -> openJoin()), wide());
        startMsg = text("", 14);
        startMsg.setTextColor(0xFFFFD54F);
        startMsg.setPadding(0, dp(16), 0, 0);
        start.addView(startMsg);
        makeJoin();
        startView = new ScrollView(this);      /* small screens, and phones on their side */
        startView.setFillViewport(true);
        startView.addView(start);
        root.addView(startView, fill());
        scanBox = column();
        scanBox.setGravity(Gravity.CENTER_HORIZONTAL);
        scanBox.setVisibility(View.GONE);
        root.addView(scanBox, fill());

        makeWeb();
        setContentView(root);
    }

    @Override protected void onStart() {
        super.onStart();
        HostService.listener = this::show;
        show();
        web.onResume();
        /* back from the Wi-Fi settings: look again */
        if (relay == null && !HostService.running && joinBox.getVisibility() == View.VISIBLE && !searching && games.getChildCount() == 0 && hostWifi == null) look(false);
    }

    @Override protected void onStop() {
        closeScan();
        web.onPause();
        HostService.listener = null;
        super.onStop();
    }

    @Override protected void onDestroy() {
        search++;
        dropRelay();
        dropHostWifi();
        web.destroy();
        super.onDestroy();
    }

    /** Back goes to the table first (from the join codes, Wi-Fi settings, another tab or an open window). */
    private static final String BACK = "(function(){if(location.pathname=='/join'||location.pathname=='/wifi'){try{localStorage.setItem('knobbyTab','table')}catch(e){}"
            + "location.replace('/');return 1}return window.appBack?appBack():0})()";

    /** A joined game's page comes from its host, and pages before 0.1.22 have no Leave link: add it (and hide Full screen, which the app doesn't need). */
    private static final String LEAVE = "(function(){if(document.querySelector('a[href=\"mtgesp://leave\"]'))return;"
            + "var h=document.getElementById('hl')||document.querySelector('header')||document.body,a=document.createElement('a'),f=document.getElementById('fs');"
            + "a.href='mtgesp://leave';a.textContent='Leave';a.style.color='#ff8a80';h.appendChild(a);"
            + "if(f)f.style.setProperty('display','none','important')})()";

    @SuppressWarnings("deprecation")
    @Override public void onBackPressed() {
        if (HostService.running) web.evaluateJavascript(BACK, r -> { if (!"1".equals(r)) backTwice(); });
        else if (relay != null) web.evaluateJavascript(BACK, r -> { if (!"1".equals(r)) askLeave(); });
        else if (scan != null) closeScan();
        else if (joinBox.getVisibility() == View.VISIBLE) closeJoin();
        else backTwice();
    }

    /** Leaving takes two presses, so a stray one mid-game does nothing. */
    private void backTwice() {
        long now = SystemClock.elapsedRealtime();
        if (now - lastBack < 2000) {
            lastBack = 0;
            if (toast != null) toast.cancel();
            moveTaskToBack(true);              /* hosting carries on */
            return;
        }
        lastBack = now;
        toast = Toast.makeText(this, HostService.running ? "Press back again to leave. Hosting keeps running." : "Press back again to leave", Toast.LENGTH_SHORT);
        toast.show();
    }

    private void show() {
        if (isDestroyed()) return;
        boolean hosting = HostService.running;
        if (hosting) { dropRelay(); dropHostWifi(); }
        boolean on = hosting || relay != null;
        String s;
        if (hosting) {
            s = HostService.message;
            if (HostService.ip.isEmpty()) s = (s.isEmpty() ? "" : s + "\n") + "Waiting for a network…";
        } else s = relay != null && relay.lost ? "Can't reach the game. Trying again… Check that this phone is still on the game's Wi-Fi." : "";
        status.setText(s);
        status.setVisibility(on && !s.isEmpty() ? View.VISIBLE : View.GONE);
        web.setVisibility(on ? View.VISIBLE : View.GONE);
        startView.setVisibility(on || scan != null ? View.GONE : View.VISIBLE);
        scanBox.setVisibility(on || scan == null ? View.GONE : View.VISIBLE);
        startMsg.setText(HostService.message);
        String page = hosting ? local("/join") : relay != null ? game("/") : BLANK;
        if (page.equals(loaded)) return;
        loaded = page;
        /* page.h looks for these: "Stop hosting" or "Leave" at the top */
        web.getSettings().setUserAgentString(userAgent + (hosting ? " MTGESPHost" : " MTGESPJoin"));
        web.clearHistory();
        web.loadUrl(page);
    }

    private static String local(String path) { return "http://127.0.0.1:" + HostService.port + path; }

    private String game(String path) { return "http://127.0.0.1:" + relay.port + path; }

    private void askStop() {
        new AlertDialog.Builder(this)
                .setMessage("Stop hosting? Everyone is disconnected. The game is saved.")
                .setPositiveButton("Stop hosting", (d, w) -> stopService(new Intent(this, HostService.class)))
                .setNegativeButton("Cancel", null)
                .show();
    }

    /* ---------- joining a game on a board or another phone ---------- */
    private void makeJoin() {
        joinBox = column();
        joinBox.setVisibility(View.GONE);
        joinMsg = text("", 15);
        joinMsg.setPadding(0, 0, 0, dp(8));
        joinBox.addView(joinMsg);
        games = column();
        joinBox.addView(games);
        joinBox.addView(button("Scan the host's code", v -> askScan()), wide());
        joinBox.addView(button("Look again", v -> look(false)), wide());
        joinBox.addView(button("Type the address", v -> askAddress()), wide());
        joinBox.addView(button("Open Wi-Fi settings", v -> {
            try { startActivity(new Intent(Settings.ACTION_WIFI_SETTINGS)); }
            catch (RuntimeException e) { joinMsg.setText("Open this phone's Wi-Fi settings yourself, then come back."); }
        }), wide());
        start.addView(joinBox, wide());
    }

    private void openJoin() {
        startMsg.setText("");
        joinBox.setVisibility(View.VISIBLE);
        look(false);
    }

    private void closeJoin() {
        search++;
        searching = false;
        joinBox.setVisibility(View.GONE);
        if (relay == null) dropHostWifi();
    }

    /** first: join the first game found (the host's code was scanned, so it's the right one). */
    private void look(boolean first) {
        int id = ++search;
        games.removeAllViews();
        searching = true;
        joinMsg.setText("Looking for games on this network…");
        String last = getSharedPreferences("app", MODE_PRIVATE).getString("lastGame", "");
        new Thread(() -> {
            Set<String> likely = new LinkedHashSet<>(), all = new LinkedHashSet<>();
            List<String> mine = myAddresses(likely, first);        /* adds the routers: a host's own hotspot is one */
            if (!first && !last.isEmpty() && !mine.isEmpty()) all.add(last);
            all.addAll(likely);
            for (String ip : mine) all.addAll(GameFinder.around(ip));
            if (!mine.isEmpty()) GameFinder.scan(this::dial, all, () -> id != search, g -> runOnUiThread(() -> {
                if (id != search) return;
                if (first) join(g);
                else games.addView(button(g.label(), v -> join(g)), wide());
            }));
            runOnUiThread(() -> {
                if (id != search) return;
                searching = false;
                joinMsg.setText(games.getChildCount() > 0 ? "Tap a game to join it." : mine.isEmpty()
                        ? "This phone isn't on Wi-Fi. Join the same Wi-Fi as the game, or the host's own hotspot (a board's starts with MTG-Mini), then come back."
                        : "No games found. Check that this phone is on the same Wi-Fi as the game, or on the host's own hotspot. Some guest networks keep phones apart.");
            });
        }, "look").start();
    }

    private void askAddress() {
        EditText e = new EditText(this);
        e.setSingleLine(true);
        e.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        e.setHint("192.168.4.1");
        new AlertDialog.Builder(this)
                .setTitle("The game's address")
                .setMessage("As the host shows it, for example 192.168.4.1 or 192.168.1.20:8080")
                .setView(e)
                .setPositiveButton("Join", (d, w) -> tryAddress(e.getText().toString()))
                .setNegativeButton("Cancel", null)
                .show();
    }

    private void tryAddress(String s) {
        String[] a = GameFinder.typed(s);
        if (a == null) joinMsg.setText("That doesn't look like an address.");
        else tryAddress(a);
    }

    private void tryAddress(String[] a) {
        int id = ++search;                     /* ends a search that's still going */
        searching = true;
        joinMsg.setText("Trying " + a[0] + "…");
        new Thread(() -> {
            GameFinder.Game g = null;
            try {
                Network n = lan(null);         /* names like magic.local are known on the Wi-Fi only */
                String ip = (n != null ? n.getByName(a[0]) : InetAddress.getByName(a[0])).getHostAddress();
                if (!a[1].isEmpty()) g = GameFinder.probe(this::dial, ip, Integer.parseInt(a[1]));
                else for (int p : GameFinder.PORTS) if (g == null) g = GameFinder.probe(this::dial, ip, p);
            } catch (IOException | RuntimeException e) { /* no such name */ }
            GameFinder.Game found = g;
            runOnUiThread(() -> {
                if (id != search) return;
                searching = false;
                if (found != null) join(found);
                else joinMsg.setText("No game at " + a[0] + ". Is this phone on the same Wi-Fi as the game? If the host shows two codes, scan the Wi-Fi one first.");
            });
        }, "address").start();
    }

    private void join(GameFinder.Game g) {
        int id = ++search;
        searching = false;
        new Thread(() -> {
            try {
                Relay r = new Relay(g, this::dial, () -> runOnUiThread(this::show));
                runOnUiThread(() -> {
                    if (id != search || HostService.running || isDestroyed()) { r.close(); return; }
                    dropRelay();
                    relay = r;
                    getSharedPreferences("app", MODE_PRIVATE).edit().putString("lastGame", g.ip).apply();
                    joinBox.setVisibility(View.GONE);
                    show();
                });
            } catch (IOException e) {
                runOnUiThread(() -> joinMsg.setText("Couldn't join. Try again."));
            }
        }, "join").start();
    }

    private void dropRelay() {
        Relay r = relay;
        relay = null;
        if (r != null) new Thread(r::close, "leave").start();
    }

    private void askLeave() {
        new AlertDialog.Builder(this)
                .setMessage("Leave this game? It keeps running, and you can join it again.")
                .setPositiveButton("Leave", (d, w) -> { dropRelay(); dropHostWifi(); show(); })
                .setNegativeButton("Stay", null)
                .show();
    }

    /* ---------- the host's join codes ---------- */
    private void askScan() {
        if (checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) openScan();
        else requestPermissions(new String[] {Manifest.permission.CAMERA}, ASK_CAMERA);
    }

    private void openScan() {
        if (scan != null) return;
        search++;                              /* ends a search that's still going */
        searching = false;
        joinMsg.setText("");
        TextView t = text("Point the camera at the code on the host's Join page.", 16);
        t.setGravity(Gravity.CENTER);
        t.setPadding(dp(16), dp(12), dp(16), dp(12));
        scanBox.addView(t);
        scan = new ScanView(this, this::scanned, () -> {
            closeScan();
            joinMsg.setText("Couldn't open the camera. Close other apps that use it, or type the address.");
        });
        LinearLayout.LayoutParams p = fill();
        p.gravity = Gravity.CENTER_HORIZONTAL;
        scanBox.addView(scan, p);
        scanBox.addView(button("Cancel", v -> closeScan()), wide());
        show();
    }

    private void closeScan() {
        if (scan == null) return;
        scan.stop();
        scan = null;
        scanBox.removeAllViews();
        show();
    }

    private void scanned(JoinCode c) {
        closeScan();
        if (c.address != null) tryAddress(c.address);
        else if (Build.VERSION.SDK_INT >= 29) joinWifi(c);
        else joinMsg.setText("Join this Wi-Fi in the phone's settings, then come back:\n" + c.ssid + (c.pass.isEmpty() ? "" : "\nPassword: " + c.pass));
    }

    /** Joins the host's hotspot for this app only; Android asks first. Then finds the game on it. */
    @TargetApi(29)
    private void joinWifi(JoinCode c) {
        dropHostWifi();
        int id = ++search;
        searching = true;
        games.removeAllViews();
        joinMsg.setText("Joining " + c.ssid + "… Android asks first: tap Connect.");
        ConnectivityManager cm = (ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE);
        ConnectivityManager.NetworkCallback cb = new ConnectivityManager.NetworkCallback() {
            private boolean looked;

            @Override public void onLinkPropertiesChanged(Network n, LinkProperties lp) {
                boolean ready = false;         /* it has its address */
                for (LinkAddress a : lp.getLinkAddresses()) ready |= a.getAddress() instanceof Inet4Address;
                if (!ready) return;
                runOnUiThread(() -> {
                    if (hostWifi != this) return;
                    hostNet = n;
                    if (looked || id != search) return;
                    looked = true;
                    look(true);
                });
            }

            @Override public void onLost(Network n) {
                runOnUiThread(() -> { if (hostWifi == this && n.equals(hostNet)) hostNet = null; });
            }

            @Override public void onUnavailable() {        /* declined, wrong password or out of range */
                runOnUiThread(() -> {
                    if (hostWifi != this) return;
                    hostWifi = null;           /* Android has ended the request */
                    hostNet = null;
                    if (id != search) return;
                    searching = false;
                    joinMsg.setText("Couldn't join " + c.ssid + ". Try again, or join it in the Wi-Fi settings.");
                });
            }
        };
        try {
            WifiNetworkSpecifier.Builder w = new WifiNetworkSpecifier.Builder().setSsid(c.ssid);
            if (!c.pass.isEmpty()) w.setWpa2Passphrase(c.pass);
            hostWifi = cb;
            cm.requestNetwork(new NetworkRequest.Builder()
                    .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
                    .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
                    .setNetworkSpecifier(w.build())
                    .build(), cb);
        } catch (RuntimeException e) {         /* a password Android won't take, Wi-Fi off, ... */
            hostWifi = null;
            searching = false;
            joinMsg.setText("Couldn't join " + c.ssid + ". Join it in the Wi-Fi settings, then come back.");
        }
    }

    /** Lets go of the host's hotspot: the phone goes back to its usual Wi-Fi. */
    private void dropHostWifi() {
        ConnectivityManager.NetworkCallback cb = hostWifi;
        hostWifi = null;
        hostNet = null;
        if (cb == null) return;
        try { ((ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE)).unregisterNetworkCallback(cb); }
        catch (RuntimeException e) { /* already ended */ }
    }

    /** Over the network the game is on, even when Android prefers mobile data because that Wi-Fi has no internet. */
    private Socket dial(String ip, int port, int timeoutMs) throws IOException {
        InetAddress to = InetAddress.getByName(ip);
        Network n = lan(to);
        Socket s = n != null ? n.getSocketFactory().createSocket() : new Socket();
        try {
            s.connect(new InetSocketAddress(to, port), timeoutMs);
            return s;
        } catch (IOException | RuntimeException e) {
            s.close();
            throw e;
        }
    }

    /** The Wi-Fi (or cable) network that reaches this address directly; for null, any. */
    @SuppressWarnings("deprecation")
    private Network lan(InetAddress to) {
        ConnectivityManager cm = (ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE);
        for (Network n : networks(cm)) {
            LinkProperties lp = lanDetails(cm, n);
            if (lp == null) continue;
            if (to == null) return n;
            for (RouteInfo r : lp.getRoutes()) if (!r.isDefaultRoute() && r.matches(to)) return n;
        }
        return null;
    }

    /** The host's hotspot first, if this app joined it. */
    @SuppressWarnings("deprecation")
    private Set<Network> networks(ConnectivityManager cm) {
        Set<Network> l = new LinkedHashSet<>();
        Network h = hostNet;
        if (h != null) l.add(h);
        Collections.addAll(l, cm.getAllNetworks());
        return l;
    }

    private static LinkProperties lanDetails(ConnectivityManager cm, Network n) {
        NetworkCapabilities nc = cm.getNetworkCapabilities(n);
        if (nc == null || nc.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) return null;
        boolean lan = nc.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) || nc.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET);
        return lan ? cm.getLinkProperties(n) : null;
    }

    /** This phone's addresses on Wi-Fi, and on its own hotspot if that's on; the routers go into likely.
        hostOnly: only on the hotspot joined with the host's code. */
    @SuppressWarnings("deprecation")
    private List<String> myAddresses(Set<String> likely, boolean hostOnly) {
        Set<String> mine = new LinkedHashSet<>();
        try {
            ConnectivityManager cm = (ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE);
            for (Network n : networks(cm)) {
                if (hostOnly && !n.equals(hostNet)) continue;
                LinkProperties lp = lanDetails(cm, n);
                if (lp == null) continue;
                for (LinkAddress a : lp.getLinkAddresses())
                    if (a.getAddress() instanceof Inet4Address) mine.add(a.getAddress().getHostAddress());
                for (RouteInfo r : lp.getRoutes())
                    if (r.isDefaultRoute() && r.getGateway() instanceof Inet4Address && !r.getGateway().isAnyLocalAddress())
                        likely.add(r.getGateway().getHostAddress());
            }
            if (hostOnly) return new ArrayList<>(mine);
            for (NetworkInterface f : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!f.isUp() || f.isLoopback() || !f.getName().matches("(ap|swlan|wlan|softap|wifi|wl).*")) continue;
                for (InetAddress a : Collections.list(f.getInetAddresses()))
                    if (a instanceof Inet4Address && a.isSiteLocalAddress()) mine.add(a.getHostAddress());
            }
        } catch (IOException | RuntimeException e) { /* what was found so far */ }
        return new ArrayList<>(mine);
    }

    /* ---------- starting ---------- */
    private void ask(boolean hotspot) {
        List<String> need = new ArrayList<>();
        if (Build.VERSION.SDK_INT >= 33) need.add(Manifest.permission.POST_NOTIFICATIONS);
        if (hotspot) need.add(hotspotPermission());
        need.removeIf(p -> checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED);
        if (need.isEmpty()) host(hotspot);
        else requestPermissions(need.toArray(new String[0]), hotspot ? ASK_HOTSPOT : ASK_WIFI);
    }

    /** Android ties starting a hotspot to this permission; the app never looks up a location. */
    private static String hotspotPermission() {
        return Build.VERSION.SDK_INT >= 33 ? Manifest.permission.NEARBY_WIFI_DEVICES : Manifest.permission.ACCESS_FINE_LOCATION;
    }

    @Override public void onRequestPermissionsResult(int code, String[] p, int[] r) {
        super.onRequestPermissionsResult(code, p, r);
        if (p.length == 0) return;             /* interrupted */
        if (code == ASK_CAMERA) {
            if (r[0] == PackageManager.PERMISSION_GRANTED) openScan();
            else joinMsg.setText("Scanning needs the camera. You can allow it in the phone's settings for this app, or type the address.");
            return;
        }
        if (code == ASK_HOTSPOT && checkSelfPermission(hotspotPermission()) != PackageManager.PERMISSION_GRANTED) {
            startMsg.setText(Build.VERSION.SDK_INT >= 33
                    ? "Android needs the Nearby devices permission to start a hotspot. You can allow it in the phone's settings for this app."
                    : "Android needs the Location permission to start a hotspot. The app doesn't use your location.");
            return;
        }
        host(code == ASK_HOTSPOT);             /* works without notifications too */
    }

    private void host(boolean hotspot) {
        closeJoin();
        startMsg.setText("");
        startForegroundService(new Intent(this, HostService.class).setAction(HostService.START).putExtra(HostService.HOTSPOT, hotspot));
        askBattery();
    }

    /** Once, on the first game: some phones shut down hosting to save battery. */
    @SuppressLint("BatteryLife")
    private void askBattery() {
        SharedPreferences prefs = getSharedPreferences("app", MODE_PRIVATE);
        PowerManager pm = (PowerManager) getSystemService(POWER_SERVICE);
        if (prefs.getBoolean("askedBattery", false) || pm.isIgnoringBatteryOptimizations(getPackageName())) return;
        prefs.edit().putBoolean("askedBattery", true).apply();
        new AlertDialog.Builder(this)
                .setTitle("Keep the game running?")
                .setMessage("Android may stop hosting to save battery while the screen is off, which disconnects everyone. "
                        + "Tap Continue, then Allow, to prevent that. It only uses extra battery while you're hosting.")
                .setPositiveButton("Continue", (d, w) -> {
                    try {
                        startActivity(new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, Uri.parse("package:" + getPackageName())));
                    } catch (RuntimeException e) {     /* this phone has no such question: open the app's settings */
                        startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + getPackageName())));
                    }
                })
                .setNegativeButton("Not now", null)
                .show();
    }

    /* ---------- the page ---------- */
    @SuppressLint("SetJavaScriptEnabled")
    private void makeWeb() {
        web = new WebView(this);
        web.setBackgroundColor(BG);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setDomStorageEnabled(true);          /* remembers "This is me" */
        userAgent = web.getSettings().getUserAgentString();
        web.setWebChromeClient(new WebChromeClient());         /* the page's questions (confirm, prompt) */
        web.setWebViewClient(new WebViewClient() {
            @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) {
                Uri u = r.getUrl();
                if ("127.0.0.1".equals(u.getHost())) return false;
                if ("mtgesp".equals(u.getScheme())) {
                    if (relay != null) askLeave(); else askStop();
                    return true;
                }
                if (relay != null && relay.game.ip.equals(u.getHost())) {       /* the board sends lost pages to its own address */
                    v.loadUrl(game("/"));
                    return true;
                }
                if ("http".equals(u.getScheme()) || "https".equals(u.getScheme())) {
                    try { startActivity(new Intent(Intent.ACTION_VIEW, u)); }      /* card lookup: the real browser */
                    catch (RuntimeException e) { startMsg.setText(""); }
                }
                return true;
            }

            @Override public void onPageFinished(WebView v, String url) {
                if (relay != null && url.startsWith(game("/"))) v.evaluateJavascript(LEAVE, null);
            }

            @Override public void onReceivedError(WebView v, WebResourceRequest r, WebResourceError e) {
                if (!r.isForMainFrame() || relay == null) return;
                Relay now = relay;             /* a joined game that isn't answering: keep trying */
                v.postDelayed(() -> { if (relay == now) v.loadUrl(game("/")); }, 2000);
            }
        });
        root.addView(web, fill());
    }

    /* ---------- layout helpers ---------- */
    @SuppressWarnings("deprecation")
    private static void pad(View v, WindowInsets in) {
        if (Build.VERSION.SDK_INT >= 30) {
            Insets i = in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
            v.setPadding(i.left, i.top, i.right, i.bottom);
        } else v.setPadding(in.getSystemWindowInsetLeft(), in.getSystemWindowInsetTop(), in.getSystemWindowInsetRight(), in.getSystemWindowInsetBottom());
    }

    private int dp(int n) { return Math.round(n * getResources().getDisplayMetrics().density); }

    private LinearLayout column() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }

    private TextView text(String s, int sp) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(Color.WHITE);
        return t;
    }

    private Button button(String s, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(s);
        b.setAllCaps(false);
        b.setOnClickListener(l);
        return b;
    }

    private static LinearLayout.LayoutParams wide() {
        return new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    }

    private static LinearLayout.LayoutParams fill() {
        return new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1);
    }
}
