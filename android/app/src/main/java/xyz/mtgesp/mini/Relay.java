package xyz.mtgesp.mini;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.util.Collections;
import java.util.HashSet;
import java.util.Set;

/**
 * A joined game, passed on to the page through this phone's own address.
 * Android sends the page's requests over mobile data when the Wi-Fi has no
 * internet (a board's hotspot), so the game would be out of reach; the relay
 * always uses the game's network, and card lookup can still use mobile data.
 * No Android code, so test/test_app.py runs it on a PC.
 */
final class Relay {
    private static final int CONNECT_MS = 4000, IDLE_MS = 60000, LOST_AFTER = 3;

    final GameFinder.Game game;
    final int port;                            /* on 127.0.0.1 */
    volatile boolean lost;                     /* the game hasn't answered several times in a row */

    private final GameFinder.Dialer dialer;
    private final Runnable changed;
    private final ServerSocket server;
    private final Set<Socket> open = Collections.synchronizedSet(new HashSet<>());
    private int fails;
    private volatile boolean closed;

    Relay(GameFinder.Game game, GameFinder.Dialer dialer, Runnable changed) throws IOException {
        this.game = game;
        this.dialer = dialer;
        this.changed = changed;
        server = listen(game.address());
        port = server.getLocalPort();
        thread(this::accept);
    }

    /** The same port for the same game each time: the page remembers "This is me" per address. */
    private static ServerSocket listen(String address) throws IOException {
        InetAddress me = InetAddress.getByAddress(new byte[] {127, 0, 0, 1});
        int first = 20000 + (address.hashCode() & 0x7fffffff) % 10000;
        for (int k = 0; k < 10; k++) {
            try { return new ServerSocket(first + k, 50, me); } catch (IOException e) { /* taken: the next one */ }
        }
        return new ServerSocket(0, 50, me);
    }

    void close() {
        closed = true;
        quiet(server);
        synchronized (open) { for (Socket s : open) quiet(s); }
    }

    private void accept() {
        while (!closed) {
            try {
                Socket s = server.accept();
                thread(() -> serve(s));
            } catch (IOException e) {
                if (closed) return;
            }
        }
    }

    private void serve(Socket page) {
        Socket host = null;
        open.add(page);
        try {
            /* browsers open spare connections: bother the board only once there's a request */
            page.setSoTimeout(IDLE_MS);
            byte[] b = new byte[8192];
            int n = page.getInputStream().read(b);
            if (n <= 0) return;
            try {
                host = dialer.dial(game.ip, game.port, CONNECT_MS);
            } catch (IOException e) {
                answered(false);
                return;
            }
            open.add(host);
            if (closed) return;
            host.setSoTimeout(IDLE_MS);
            host.getOutputStream().write(b, 0, n);
            Socket h = host;
            thread(() -> {
                try {
                    copy(page.getInputStream(), h.getOutputStream());
                    h.shutdownOutput();
                } catch (IOException e) { /* the answer's side closes both */ }
            });
            InputStream in = host.getInputStream();
            n = in.read(b);
            answered(n > 0);
            if (n > 0) {
                page.getOutputStream().write(b, 0, n);
                copy(in, page.getOutputStream());
            }
        } catch (IOException e) {
            /* the page asks again */
        } finally {
            quiet(page);
            open.remove(page);
            if (host != null) { quiet(host); open.remove(host); }
        }
    }

    private synchronized void answered(boolean ok) {
        fails = ok ? 0 : fails + 1;
        boolean now = fails >= LOST_AFTER;
        if (now == lost || closed) return;
        lost = now;
        changed.run();
    }

    private static void copy(InputStream in, OutputStream out) throws IOException {
        byte[] b = new byte[8192];
        for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
    }

    private static void quiet(java.io.Closeable c) { try { c.close(); } catch (IOException e) { /* gone already */ } }

    private static void thread(Runnable r) {
        Thread t = new Thread(r, "relay");
        t.setDaemon(true);
        t.start();
    }
}
