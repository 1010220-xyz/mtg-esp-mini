package xyz.mtgesp.mini;

import java.net.InetSocketAddress;
import java.net.Socket;
import java.util.Arrays;

/** PC test of joining a game (GameFinder.java, Relay.java); run by test_app.py.
    find IP...      prints the games found
    probe IP PORT   prints the game there, or "none"
    typed TEXT      prints how a typed address is read
    code TEXT       prints what a scanned text means
    read FILE W H   prints the join code in a picture (one byte per dot)
    relay IP PORT   prints the relay's port, then "lost true/false" as it changes; ends with its input */
public class JoinHost {
    static Socket dial(String ip, int port, int ms) throws java.io.IOException {
        Socket s = new Socket();
        s.connect(new InetSocketAddress(ip, port), ms);
        return s;
    }

    static String line(GameFinder.Game g) { return g == null ? "none" : g.label().replace("\n", " | "); }

    static String code(JoinCode c) { return c == null ? "none" : c.address != null ? "address " + Arrays.toString(c.address) : "wifi " + c.ssid + " " + c.pass; }

    public static void main(String[] a) throws Exception {
        if (a[0].equals("find")) {
            GameFinder.scan(JoinHost::dial, Arrays.asList(a).subList(1, a.length), () -> false, g -> System.out.println(line(g)));
        } else if (a[0].equals("probe")) {
            System.out.println(line(GameFinder.probe(JoinHost::dial, a[1], Integer.parseInt(a[2]))));
        } else if (a[0].equals("typed")) {
            System.out.println(Arrays.toString(GameFinder.typed(a[1])));
        } else if (a[0].equals("code")) {
            System.out.println(code(JoinCode.of(a[1])));
        } else if (a[0].equals("read")) {
            System.out.println(code(JoinCode.read(java.nio.file.Files.readAllBytes(java.nio.file.Paths.get(a[1])), Integer.parseInt(a[2]), Integer.parseInt(a[3]))));
        } else {
            Relay[] r = new Relay[1];
            r[0] = new Relay(GameFinder.probe(JoinHost::dial, a[1], Integer.parseInt(a[2])), JoinHost::dial, () -> System.out.println("lost " + r[0].lost));
            System.out.println(r[0].port);
            while (System.in.read() >= 0) { }
            r[0].close();
        }
    }
}
