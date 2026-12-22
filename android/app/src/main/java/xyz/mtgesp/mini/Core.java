package xyz.mtgesp.mini;

/** The game and web server (cpp/app_core.cpp). */
final class Core {
    static { System.loadLibrary("mini"); }

    private Core() {}

    /** Returns the port in use, 0 if it couldn't start. */
    static native int start(String dir, int port);
    static native void stop();
    static native void setNet(String ssid, String pass, String ip);
}
