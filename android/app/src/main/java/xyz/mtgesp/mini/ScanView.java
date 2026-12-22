package xyz.mtgesp.mini;

import android.content.Context;
import android.hardware.Camera;
import android.view.Display;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.WindowManager;

import java.io.IOException;
import java.util.function.Consumer;

/**
 * The camera's picture, looking for a join code. Uses Android's older camera
 * interface: it still works on every phone, and it's far less code.
 */
@SuppressWarnings("deprecation")
final class ScanView extends SurfaceView implements SurfaceHolder.Callback {
    private final Consumer<JoinCode> found;
    private final Runnable failed;
    private Camera camera;
    private int id, facing, turn = -1, picW = 4, picH = 3;     /* turn: how far the picture is turned, in degrees */
    private boolean done;

    /** Both are called on the main thread, once. */
    ScanView(Context c, Consumer<JoinCode> found, Runnable failed) {
        super(c);
        this.found = found;
        this.failed = failed;
        getHolder().addCallback(this);
    }

    void stop() {
        done = true;
        release();
    }

    private void release() {
        if (camera == null) return;
        camera.setOneShotPreviewCallback(null);
        camera.stopPreview();
        camera.release();
        camera = null;
    }

    @Override public void surfaceCreated(SurfaceHolder h) {
        if (done) return;
        try {
            Camera.CameraInfo info = new Camera.CameraInfo();
            id = 0;
            for (int k = 0; k < Camera.getNumberOfCameras(); k++) {
                Camera.getCameraInfo(k, info);
                if (info.facing == Camera.CameraInfo.CAMERA_FACING_BACK) { id = k; break; }
            }
            camera = Camera.open(id);
            Camera.getCameraInfo(id, info);
            facing = info.facing;
            Camera.Parameters p = camera.getParameters();
            Camera.Size best = null;           /* about 1280 wide: sharp enough, and quick to read */
            for (Camera.Size s : p.getSupportedPreviewSizes())
                if (best == null || Math.abs(s.width - 1280) < Math.abs(best.width - 1280)
                        || s.width == best.width && s.height > best.height) best = s;
            if (best != null) p.setPreviewSize(best.width, best.height);
            for (String f : new String[] {Camera.Parameters.FOCUS_MODE_CONTINUOUS_PICTURE, Camera.Parameters.FOCUS_MODE_CONTINUOUS_VIDEO, Camera.Parameters.FOCUS_MODE_AUTO})
                if (p.getSupportedFocusModes() != null && p.getSupportedFocusModes().contains(f)) { p.setFocusMode(f); break; }
            camera.setParameters(p);
            picW = camera.getParameters().getPreviewSize().width;
            picH = camera.getParameters().getPreviewSize().height;
            turn = -1;
            upright();
            camera.setPreviewDisplay(h);
            camera.startPreview();
            next();
        } catch (IOException | RuntimeException e) {   /* no camera, or another app has it */
            stop();
            post(failed);                      /* not from inside the screen's own drawing */
        }
    }

    @Override public void surfaceChanged(SurfaceHolder h, int format, int w, int hh) { upright(); }

    @Override public void surfaceDestroyed(SurfaceHolder h) { release(); }

    /** Turns the picture the way the phone is held. */
    private void upright() {
        if (camera == null) return;
        Camera.CameraInfo info = new Camera.CameraInfo();
        Camera.getCameraInfo(id, info);
        Display d = ((WindowManager) getContext().getSystemService(Context.WINDOW_SERVICE)).getDefaultDisplay();
        int r = d.getRotation(), deg = r == Surface.ROTATION_90 ? 90 : r == Surface.ROTATION_180 ? 180 : r == Surface.ROTATION_270 ? 270 : 0;
        int t = facing == Camera.CameraInfo.CAMERA_FACING_FRONT ? (360 - (info.orientation + deg) % 360) % 360 : (info.orientation - deg + 360) % 360;
        if (t == turn) return;
        turn = t;
        camera.setDisplayOrientation(t);
        requestLayout();
    }

    /** As large as fits, without stretching the picture. */
    @Override protected void onMeasure(int ws, int hs) {
        int w = MeasureSpec.getSize(ws), h = MeasureSpec.getSize(hs);
        boolean tall = turn < 0 ? h > w : turn % 180 != 0;
        int pw = tall ? picH : picW, ph = tall ? picW : picH;
        if ((long) w * ph > (long) h * pw) w = (int) ((long) h * pw / ph);
        else h = (int) ((long) w * ph / pw);
        setMeasuredDimension(w, h);
    }

    /** Reads one picture at a time, off the main thread. */
    private void next() {
        Camera c = camera;
        if (c == null || done) return;
        int w = picW, h = picH;
        c.setOneShotPreviewCallback((data, cam) -> new Thread(() -> {
            JoinCode code = data == null ? null : JoinCode.read(data, w, h);
            post(() -> {
                if (done || camera != c) return;
                if (code == null) { next(); return; }
                stop();
                found.accept(code);
            });
        }, "scan").start());
    }
}
