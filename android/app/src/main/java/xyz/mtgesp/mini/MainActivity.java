package xyz.mtgesp.mini;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import java.util.ArrayList;
import java.util.List;

/**
 * Start screen (how should players join?), then the same page every
 * player gets. Join codes and "Stop hosting" are links at the top of the
 * page; a line above it shows only when something needs attention.
 */
public class MainActivity extends Activity {
    private static final int BG = 0xFF0D0D12, ASK_WIFI = 1, ASK_HOTSPOT = 2;

    private LinearLayout root, start;
    private TextView status, startMsg;
    private WebView web;
    private boolean showing;                   /* the game page is loaded */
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
        TextView sub = text("This phone runs the game. Everyone else joins in their browser.", 16);
        sub.setGravity(Gravity.CENTER);
        sub.setPadding(0, dp(8), 0, dp(24));
        start.addView(sub);
        start.addView(button("Host on this Wi-Fi", v -> ask(false)), wide());
        start.addView(button("No Wi-Fi: use this phone's hotspot", v -> ask(true)), wide());
        startMsg = text("", 14);
        startMsg.setTextColor(0xFFFFD54F);
        startMsg.setPadding(0, dp(16), 0, 0);
        start.addView(startMsg);
        root.addView(start, fill());

        makeWeb();
        setContentView(root);
    }

    @Override protected void onStart() {
        super.onStart();
        HostService.listener = this::show;
        show();
        web.onResume();
    }

    @Override protected void onStop() {
        web.onPause();
        HostService.listener = null;
        super.onStop();
    }

    @Override protected void onDestroy() {
        web.destroy();
        super.onDestroy();
    }

    /** Back goes to the table first (from the join codes, another tab or an open window). */
    private static final String BACK = "(function(){if(location.pathname=='/join'){try{localStorage.setItem('knobbyTab','table')}catch(e){}"
            + "location.replace('/');return 1}return window.appBack?appBack():0})()";

    @SuppressWarnings("deprecation")
    @Override public void onBackPressed() {
        if (HostService.running) web.evaluateJavascript(BACK, r -> { if (!"1".equals(r)) backTwice(); });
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
        boolean on = HostService.running;
        String s = HostService.message;
        if (HostService.ip.isEmpty()) s = (s.isEmpty() ? "" : s + "\n") + "Waiting for a network…";
        status.setText(s);
        status.setVisibility(on && !s.isEmpty() ? View.VISIBLE : View.GONE);
        web.setVisibility(on ? View.VISIBLE : View.GONE);
        start.setVisibility(on ? View.GONE : View.VISIBLE);
        startMsg.setText(HostService.message);
        if (on) {
            if (!showing) { web.clearHistory(); web.loadUrl(local("/join")); }
        } else if (showing) web.loadUrl("about:blank");
        showing = on;
    }

    private static String local(String path) { return "http://127.0.0.1:" + HostService.port + path; }

    private void askStop() {
        new AlertDialog.Builder(this)
                .setMessage("Stop hosting? Everyone is disconnected. The game is saved.")
                .setPositiveButton("Stop hosting", (d, w) -> stopService(new Intent(this, HostService.class)))
                .setNegativeButton("Cancel", null)
                .show();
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
        if (code == ASK_HOTSPOT && checkSelfPermission(hotspotPermission()) != PackageManager.PERMISSION_GRANTED) {
            startMsg.setText(Build.VERSION.SDK_INT >= 33
                    ? "Android needs the Nearby devices permission to start a hotspot. You can allow it in the phone's settings for this app."
                    : "Android needs the Location permission to start a hotspot. The app doesn't use your location.");
            return;
        }
        host(code == ASK_HOTSPOT);             /* works without notifications too */
    }

    private void host(boolean hotspot) {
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
        web.getSettings().setUserAgentString(web.getSettings().getUserAgentString() + " MTGESPHost");   /* page.h adds "Stop hosting" */
        web.setWebChromeClient(new WebChromeClient());         /* the page's questions (confirm, prompt) */
        web.setWebViewClient(new WebViewClient() {
            @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) {
                Uri u = r.getUrl();
                if ("127.0.0.1".equals(u.getHost())) return false;
                if ("mtgesp".equals(u.getScheme())) { askStop(); return true; }
                if ("http".equals(u.getScheme()) || "https".equals(u.getScheme())) {
                    try { startActivity(new Intent(Intent.ACTION_VIEW, u)); }      /* card lookup: the real browser */
                    catch (RuntimeException e) { startMsg.setText(""); }
                }
                return true;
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
