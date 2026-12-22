package xyz.mtgesp.mini;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.wifi.SoftApConfiguration;
import android.net.wifi.WifiConfiguration;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.util.Log;

import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.util.Collections;
import java.util.HashSet;
import java.util.Set;

/**
 * Hosts the game. A foreground service (with a notification), so players
 * stay connected while the host locks the phone or uses another app.
 * Everything here runs on the main thread.
 */
public class HostService extends Service {
    static final String START = "xyz.mtgesp.mini.START", STOP = "xyz.mtgesp.mini.STOP", HOTSPOT = "hotspot";
    private static final String TAG = "MTG-ESP Mini", CHANNEL = "hosting";
    private static final int NOTE_ID = 1, PORT = 8080;

    /* what the screen shows */
    static boolean running;
    static int port;
    static String ip = "", ssid = "", message = "";
    static Runnable listener;

    private final Handler main = new Handler(Looper.getMainLooper());
    private WifiManager.LocalOnlyHotspotReservation hotspot;
    private boolean wantHotspot;
    private String pass = "";
    private PowerManager.WakeLock wake;
    private WifiManager.WifiLock wifiLock;

    @Override public IBinder onBind(Intent i) { return null; }

    @Override public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent == null || STOP.equals(intent.getAction())) {
            stopSelf();
            return START_NOT_STICKY;
        }
        try {
            if (Build.VERSION.SDK_INT >= 29)
                startForeground(NOTE_ID, note(), ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
            else startForeground(NOTE_ID, note());
        } catch (RuntimeException e) {         /* Android wouldn't let it start from the background */
            Log.w(TAG, "can't host", e);
            stopSelf();
            return START_NOT_STICKY;
        }
        if (running) return START_REDELIVER_INTENT;

        message = "";
        port = Core.start(getFilesDir().getAbsolutePath(), PORT);
        if (port == 0) {
            message = "Couldn't start hosting. Close other apps that share files over Wi-Fi and try again.";
            stopSelf();
            changed();
            return START_NOT_STICKY;
        }
        running = true;
        holdLocks();
        wantHotspot = intent.getBooleanExtra(HOTSPOT, false);
        if (wantHotspot) startHotspot();
        main.post(watch);
        return START_REDELIVER_INTENT;
    }

    @Override public void onDestroy() {
        main.removeCallbacksAndMessages(null);
        if (hotspot != null) hotspot.close();
        hotspot = null;
        if (running) Core.stop();              /* saves first */
        running = false;
        ip = ssid = pass = "";
        if (wake != null && wake.isHeld()) wake.release();
        if (wifiLock != null && wifiLock.isHeld()) wifiLock.release();
        changed();
        super.onDestroy();
    }

    /** Keeps answering while the screen is off. */
    private void holdLocks() {
        wake = ((PowerManager) getSystemService(POWER_SERVICE)).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "mtgesp:host");
        wake.acquire();
        wifiLock = wifi().createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "mtgesp:host");
        wifiLock.acquire();
    }

    private WifiManager wifi() { return (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE); }

    /* ---------- this phone's own hotspot ---------- */
    private void startHotspot() {
        try {
            wifi().startLocalOnlyHotspot(new WifiManager.LocalOnlyHotspotCallback() {
                @Override public void onStarted(WifiManager.LocalOnlyHotspotReservation r) {
                    if (!running) { r.close(); return; }
                    hotspot = r;
                    readHotspot(r);
                    refresh(true);
                }
                @Override public void onStopped() {
                    hotspot = null;
                    hotspotFailed("The hotspot was turned off.");
                }
                @Override public void onFailed(int reason) {
                    Log.w(TAG, "hotspot failed: " + reason);
                    hotspotFailed("This phone couldn't start its own hotspot.");
                }
            }, main);
        } catch (RuntimeException e) {         /* no permission, location off, or one is already running */
            Log.w(TAG, "hotspot", e);
            hotspotFailed(Build.VERSION.SDK_INT < 33 ? "Couldn't start a hotspot. Check that Location is on."
                                                     : "Couldn't start a hotspot.");
        }
    }

    /** Keep hosting: a hotspot turned on in Android's settings works too. */
    private void hotspotFailed(String why) {
        if (!running) return;
        wantHotspot = false;
        ssid = pass = "";
        message = why + " Turn on the normal hotspot in your phone's settings, or join a Wi-Fi network.";
        refresh(true);
    }

    @SuppressWarnings("deprecation")
    private void readHotspot(WifiManager.LocalOnlyHotspotReservation r) {
        String s = null, p = null;
        if (Build.VERSION.SDK_INT >= 30) {
            SoftApConfiguration c = r.getSoftApConfiguration();
            s = c.getSsid();
            p = c.getPassphrase();
        } else {
            WifiConfiguration c = r.getWifiConfiguration();
            if (c != null) { s = c.SSID; p = c.preSharedKey; }
        }
        ssid = s == null ? "" : s;
        pass = p == null ? "" : p;
    }

    /* ---------- this phone's address ---------- */
    private final Runnable watch = new Runnable() {
        @Override public void run() {
            refresh(false);
            main.postDelayed(this, 3000);
        }
    };

    private void refresh(boolean force) {
        if (!running) return;
        String now = findIp();
        if (!force && now.equals(ip)) return;
        ip = now;
        Core.setNet(ssid, pass, ip);
        ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).notify(NOTE_ID, note());
        changed();
    }

    /** The address players use: on the hotspot if it's on, else on Wi-Fi. "" if neither. */
    @SuppressWarnings("deprecation")
    private String findIp() {
        String wifiIp = "";
        Set<String> joined = new HashSet<>();  /* networks this phone is a guest on */
        try {
            ConnectivityManager cm = (ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE);
            for (Network n : cm.getAllNetworks()) {
                LinkProperties lp = cm.getLinkProperties(n);
                NetworkCapabilities nc = cm.getNetworkCapabilities(n);
                if (lp == null || nc == null) continue;
                if (lp.getInterfaceName() != null) joined.add(lp.getInterfaceName());
                boolean lan = nc.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) || nc.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET);
                if (!lan || nc.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) continue;
                for (LinkAddress a : lp.getLinkAddresses())
                    if (a.getAddress() instanceof Inet4Address && wifiIp.isEmpty()) wifiIp = a.getAddress().getHostAddress();
            }
            if (!wantHotspot && !wifiIp.isEmpty()) return wifiIp;
            if (wantHotspot && hotspot == null) return "";     /* still starting */
            for (NetworkInterface f : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                String name = f.getName();
                if (!f.isUp() || f.isLoopback() || joined.contains(name)) continue;
                if (!name.matches("(ap|swlan|wlan|softap|wifi|wl).*")) continue;
                for (InetAddress a : Collections.list(f.getInetAddresses()))
                    if (a instanceof Inet4Address && a.isSiteLocalAddress()) return a.getHostAddress();
            }
        } catch (Exception e) {
            Log.w(TAG, "address", e);
        }
        return "";
    }

    /* ---------- notification ---------- */
    private Notification note() {
        NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        nm.createNotificationChannel(new NotificationChannel(CHANNEL, "Hosting a game", NotificationManager.IMPORTANCE_LOW));
        PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class), PendingIntent.FLAG_IMMUTABLE);
        PendingIntent stop = PendingIntent.getService(this, 1, new Intent(this, HostService.class).setAction(STOP), PendingIntent.FLAG_IMMUTABLE);
        return new Notification.Builder(this, CHANNEL)
                .setSmallIcon(R.drawable.ic_note)
                .setContentTitle("Hosting the game")
                .setContentText(ip.isEmpty() ? "Waiting for a network" : "http://" + ip + ":" + port)
                .setContentIntent(open)
                .setOngoing(true)
                .addAction(new Notification.Action.Builder(null, "Stop hosting", stop).build())
                .build();
    }

    private void changed() { if (listener != null) listener.run(); }
}
