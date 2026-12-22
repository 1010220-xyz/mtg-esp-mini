package xyz.mtgesp.mini;

import com.google.zxing.BarcodeFormat;
import com.google.zxing.BinaryBitmap;
import com.google.zxing.DecodeHintType;
import com.google.zxing.PlanarYUVLuminanceSource;
import com.google.zxing.ReaderException;
import com.google.zxing.Result;
import com.google.zxing.common.HybridBinarizer;
import com.google.zxing.multi.qrcode.QRCodeMultiReader;
import com.google.zxing.qrcode.QRCodeReader;

import java.util.Collections;
import java.util.EnumMap;
import java.util.Map;

/**
 * A host's join code: its Wi-Fi, or the game's address. read() finds one in a
 * camera picture. No Android code, so test/test_app.py runs it on a PC.
 */
final class JoinCode {
    final String ssid, pass;                   /* a Wi-Fi code; pass "" = open */
    final String[] address;                    /* an address: {host, port or ""} */

    private JoinCode(String ssid, String pass, String[] address) {
        this.ssid = ssid; this.pass = pass; this.address = address;
    }

    /** What a scanned text means, or null if it isn't a join code. */
    static JoinCode of(String text) {
        if (text.regionMatches(true, 0, "WIFI:", 0, 5)) {
            String s = field(text, 'S'), p = field(text, 'P');
            return s.isEmpty() ? null : new JoinCode(s, p, null);
        }
        if (!text.regionMatches(true, 0, "http://", 0, 7)) return null;
        String[] a = GameFinder.typed(text);
        return a == null ? null : new JoinCode("", "", a);
    }

    /** WIFI:T:WPA;S:name;P:password;; where \ comes before a ; , : " or \ that's part of a value. */
    private static String field(String t, char key) {
        int at = 5;
        while (at < t.length()) {
            char k = t.charAt(at);
            StringBuilder v = new StringBuilder();
            boolean named = at + 1 < t.length() && t.charAt(at + 1) == ':';
            at += named ? 2 : 0;
            for (; at < t.length() && t.charAt(at) != ';'; at++) {
                if (t.charAt(at) == '\\' && at + 1 < t.length()) at++;
                v.append(t.charAt(at));
            }
            at++;
            if (named && Character.toUpperCase(k) == key) return v.toString();
        }
        return "";
    }

    /** The join code in a picture (one brightness byte per dot first, as cameras give it), or null. */
    static JoinCode read(byte[] grey, int w, int h) {
        BinaryBitmap b = new BinaryBitmap(new HybridBinarizer(new PlanarYUVLuminanceSource(grey, w, h, 0, 0, w, h, false)));
        Map<DecodeHintType, Object> hints = new EnumMap<>(DecodeHintType.class);
        hints.put(DecodeHintType.TRY_HARDER, Boolean.TRUE);
        hints.put(DecodeHintType.POSSIBLE_FORMATS, Collections.singletonList(BarcodeFormat.QR_CODE));
        try {
            return of(new QRCodeReader().decode(b, hints).getText());
        } catch (ReaderException | RuntimeException e) { /* none, or two at once */ }
        JoinCode found = null;                 /* both codes in view: the Wi-Fi comes first */
        try {
            for (Result r : new QRCodeMultiReader().decodeMultiple(b, hints)) {
                JoinCode c = of(r.getText());
                if (c != null && (found == null || !c.ssid.isEmpty())) found = c;
            }
        } catch (ReaderException | RuntimeException e) { /* none */ }
        return found;
    }
}
