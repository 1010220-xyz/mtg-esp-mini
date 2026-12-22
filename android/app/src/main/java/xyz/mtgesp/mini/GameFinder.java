package xyz.mtgesp.mini;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collection;
import java.util.HashSet;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;
import java.util.function.Consumer;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Finds games to join: asks every address on this network for /settings,
 * which boards and hosting phones both answer. No Android code, so
 * test/test_app.py runs it on a PC.
 */
final class GameFinder {
    static final int[] PORTS = {8080, 80};     /* a hosting phone, a board */
    private static final int CONNECT_MS = 800, ANSWER_MS = 4000, MAX_ANSWER = 8192, AT_ONCE = 48;

    /** Opens a connection; the app picks the right network for it. */
    interface Dialer { Socket dial(String ip, int port, int timeoutMs) throws IOException; }

    static final class Game {
        final String ip, name;
        final int port, players;
        final boolean phone;

        Game(String ip, int port, String name, int players, boolean phone) {
            this.ip = ip; this.port = port; this.name = name; this.players = players; this.phone = phone;
        }

        String address() { return port == 80 ? ip : ip + ":" + port; }

        String label() {
            return (phone ? "Hosted by a phone" : name.isEmpty() ? "Board" : "Board: " + name)
                    + "\n" + players + (players == 1 ? " player" : " players") + " · " + address();
        }
    }

    private GameFinder() { }

    /** The game at this address, or null if there isn't one. */
    static Game probe(Dialer d, String ip, int port) {
        try (Socket s = d.dial(ip, port, CONNECT_MS)) {
            long end = System.nanoTime() + ANSWER_MS * 1000000L;
            s.setSoTimeout(ANSWER_MS);
            s.getOutputStream().write(("GET /settings HTTP/1.1\r\nHost: " + ip + "\r\nConnection: close\r\n\r\n").getBytes(StandardCharsets.US_ASCII));
            InputStream in = s.getInputStream();
            ByteArrayOutputStream got = new ByteArrayOutputStream();
            byte[] b = new byte[2048];
            int n;
            while (got.size() < MAX_ANSWER && System.nanoTime() < end && (n = in.read(b)) > 0) got.write(b, 0, n);
            return read(ip, port, new String(got.toByteArray(), StandardCharsets.UTF_8));
        } catch (IOException | RuntimeException e) {
            return null;
        }
    }

    static Game read(String ip, int port, String answer) {
        int at = answer.indexOf("\r\n\r\n");
        if (at < 0 || !answer.matches("(?s)HTTP/1\\.[01] 200 .*")) return null;
        String j = answer.substring(at + 4);
        Matcher p = Pattern.compile("\\{\"players\":(\\d{1,2}),").matcher(j);
        if (!p.find() || !j.contains("\"releases\":")) return null;
        String name = value(j, "mdns");
        return new Game(ip, port, name.isEmpty() ? value(j, "hotspot") : name, Integer.parseInt(p.group(1)), j.contains("\"app\":1"));
    }

    private static String value(String j, String key) {
        Matcher m = Pattern.compile("\"" + key + "\":\"((?:[^\"\\\\]|\\\\.)*)\"").matcher(j);
        return m.find() ? m.group(1).replaceAll("\\\\(.)", "$1") : "";
    }

    /** Every address that shares this one's first three numbers. */
    static List<String> around(String ip) {
        List<String> l = new ArrayList<>();
        String net = ip.substring(0, ip.lastIndexOf('.') + 1);
        for (int k = 1; k < 255; k++) if (!ip.equals(net + k)) l.add(net + k);
        return l;
    }

    /** Tries the addresses, the likely ones first. Returns when all have been tried; found() runs on other threads. */
    static void scan(Dialer d, Collection<String> addresses, BooleanSupplier stop, Consumer<Game> found) {
        ExecutorService pool = Executors.newFixedThreadPool(AT_ONCE);
        Set<String> seen = new HashSet<>();
        for (String ip : new LinkedHashSet<>(addresses))
            for (int port : PORTS)
                pool.execute(() -> {
                    if (stop.getAsBoolean()) return;
                    Game g = probe(d, ip, port);
                    if (g == null || stop.getAsBoolean()) return;
                    synchronized (seen) { if (!seen.add(g.address())) return; }
                    found.accept(g);
                });
        pool.shutdown();
        try {
            pool.awaitTermination(40, TimeUnit.SECONDS);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
        pool.shutdownNow();
    }

    /** A typed address: {host, port}, port "" if not given; null if it isn't one. */
    static String[] typed(String s) {
        Matcher m = Pattern.compile("(?i)\\s*(?:http://)?([a-z0-9][a-z0-9.-]*)(?::(\\d{1,5}))?(?:/\\S*)?\\s*").matcher(s);
        if (!m.matches()) return null;
        String port = m.group(2) == null ? "" : m.group(2);
        if (!port.isEmpty() && (Integer.parseInt(port) < 1 || Integer.parseInt(port) > 65535)) return null;
        return new String[] {m.group(1), port};
    }
}
