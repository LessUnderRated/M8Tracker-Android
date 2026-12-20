package org.ax8.tracker;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Insets;
import android.graphics.Rect;
import android.hardware.input.InputManager;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.Choreographer;
import android.view.HapticFeedbackConstants;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.window.OnBackInvokedDispatcher;

import java.io.File;
import java.util.ArrayList;
import java.util.Collections;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class MainActivity extends Activity implements InputManager.InputDeviceListener {
    private static final int REQ_IMPORT = 1, REQ_MIC = 2, REQ_NOTIFY = 3;

    GLSurfaceView view;
    Pads pads;
    Midi midi;
    private File root;
    private volatile int status = 1;
    private volatile long activeUntil;
    private boolean resumed, micWanted, playingNow;
    private AudioFocusRequest focus;
    private long lastVsync;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        root = contentRoot(this);
        Sounds.unpack(this, root);
        Native.init(this, root.getAbsolutePath());
        pads = new Pads(this);
        midi = new Midi(this);
        view = new GLSurfaceView(this);
        view.setEGLContextClientVersion(3);
        view.setPreserveEGLContextOnPause(true);
        view.setRenderer(new Renderer());
        view.setRenderMode(GLSurfaceView.RENDERMODE_WHEN_DIRTY);
        view.setOnTouchListener((v, e) -> onTouch(e));
        view.setFocusable(true);
        view.setDefaultFocusHighlightEnabled(false);  // otherwise Android tints the whole screen while a controller is used
        view.setOnApplyWindowInsetsListener((v, in) -> { layoutInsets(); return in; });
        view.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> layoutInsets());
        setContentView(view);
        getWindow().getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        getWindow().setDecorFitsSystemWindows(false);
        if (android.os.Build.VERSION.SDK_INT >= 33)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::goBack);
        getSystemService(InputManager.class).registerInputDeviceListener(this, null);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        applySettings();
        handleIntent(getIntent());
    }

    static File contentRoot(android.content.Context c) {
        File f = c.getExternalFilesDir(null);
        return f != null ? f : c.getFilesDir();
    }

    @Override
    protected void onNewIntent(Intent i) { super.onNewIntent(i); setIntent(i); handleIntent(i); }

    private void handleIntent(Intent i) {
        if (i == null || i.getAction() == null) return;
        ArrayList<Uri> uris = new ArrayList<>();
        if (Intent.ACTION_VIEW.equals(i.getAction()) && i.getData() != null) uris.add(i.getData());
        else if (Intent.ACTION_SEND.equals(i.getAction())) { Uri u = i.getParcelableExtra(Intent.EXTRA_STREAM); if (u != null) uris.add(u); }
        else if (Intent.ACTION_SEND_MULTIPLE.equals(i.getAction())) { ArrayList<Uri> l = i.getParcelableArrayListExtra(Intent.EXTRA_STREAM); if (l != null) uris.addAll(l); }
        if (!uris.isEmpty()) Importer.run(this, root, uris);
    }

    // ------------------------------------------------------------ lifecycle
    @Override
    protected void onResume() {
        super.onResume();
        resumed = true;
        PlaybackService.stop(this);
        hideBars();
        view.onResume();
        Native.audio(true);
        if (Native.settings()[4] != 0) setMic(true);
        wake();
        lastVsync = 0;
        Choreographer.getInstance().postFrameCallback(vsync);
    }

    @Override
    protected void onPause() {
        resumed = false;
        Choreographer.getInstance().removeFrameCallback(vsync);
        CountDownLatch done = new CountDownLatch(1);  // the GL thread owns the song, so let it finish saving first
        view.queueEvent(() -> { Native.releaseAll(); Native.save(); done.countDown(); });
        try { done.await(800, TimeUnit.MILLISECONDS); } catch (InterruptedException e) { Thread.currentThread().interrupt(); }
        view.onPause();
        boolean keep = Native.playing() && Native.settings()[2] != 0 && !isFinishing();
        if (keep) { Native.mic(false); PlaybackService.start(this); } else { Native.transport(0); Native.audio(false); dropFocus(); }
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        getSystemService(InputManager.class).unregisterInputDeviceListener(this);
        midi.close();
        if (isFinishing()) { Native.transport(0); Native.audio(false); PlaybackService.stop(this); }
        super.onDestroy();
    }

    @Override
    public void onWindowFocusChanged(boolean has) { super.onWindowFocusChanged(has); if (has) hideBars(); else view.queueEvent(Native::releaseAll); }

    private void hideBars() {
        WindowInsetsController c = getWindow().getInsetsController();
        if (c == null) return;
        c.hide(WindowInsets.Type.systemBars());
        c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
    }

    private static float[] holeAt;
    private static boolean holeRead;

    /** Samsung phones report the camera only as a box up to the edge. The exact centre, as a part of the screen, is in a system file. */
    private static float[] samsungHole() {
        if (holeRead) return holeAt;
        holeRead = true;
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader("/system/etc/floating_feature.xml"))) {
            java.util.regex.Pattern p = java.util.regex.Pattern.compile("CONFIG_PUNCHHOLE_VI>[^<]*pos:([0-9.]+):([0-9.]+)[^<]*type:circle");
            for (String l; (l = r.readLine()) != null; ) {
                java.util.regex.Matcher m = p.matcher(l);
                if (!m.find()) continue;
                float x = Float.parseFloat(m.group(1)), y = Float.parseFloat(m.group(2));
                if (x > 0 && x < 1 && y > 0 && y < 0.1f) holeAt = new float[]{x, y};
                break;
            }
        } catch (java.io.IOException | NumberFormatException e) { android.util.Log.i("AX8", "no camera position in the system files", e); }
        return holeAt;
    }

    private void layoutInsets() {
        int w = view.getWidth(), h = view.getHeight();
        if (w == 0 || h == 0) return;
        WindowInsets in = view.getRootWindowInsets();
        Insets c = in == null ? Insets.NONE : in.getInsetsIgnoringVisibility(WindowInsets.Type.displayCutout());
        int l = c.left, r = c.right;
        if (w > h) l = r = Math.max(l, r);  // keep the display centred around the camera hole
        final int fl = l, fr = r;
        float d = getResources().getDisplayMetrics().density;
        view.queueEvent(() -> Native.resize(w, h, d, fl, c.top, fr, c.bottom));
        float hx = 0, hy = 0, hr = 0;  // a round camera hole. Its box reaches to the edge of the screen, so the radius comes from the short side
        android.view.DisplayCutout dc = in == null ? null : in.getDisplayCutout();
        if (dc != null && dc.getBoundingRects().size() == 1) {
            Rect b = dc.getBoundingRects().get(0);
            if (Math.min(b.width(), b.height()) < 48 * d && Math.max(b.width(), b.height()) < 64 * d) { hx = b.exactCenterX(); hy = b.exactCenterY(); hr = Math.min(b.width(), b.height()) / 2f; }
        }
        float[] at = samsungHole();
        if (hr > 0 && h > w && at != null) { hx = at[0] * w; hy = at[1] * h; }
        final float hfx = hx, hfy = hy, hfr = hr;
        view.queueEvent(() -> Native.hole(hfx, hfy, hfr));
        // the stick sits at the edge, so keep the system back gesture away from it
        int band = (int) (200 * d), edge = (int) (48 * d), top = w > h ? (int) (h * 0.08f) : Math.min(h - band, (int) (h * 0.68f));
        view.setSystemGestureExclusionRects(fast ? java.util.Collections.emptyList() : java.util.Arrays.asList(new Rect(0, top, edge, top + band), new Rect(w - edge, top, w, top + band)));
        wake();
    }

    // ------------------------------------------------------------- drawing
    void wake() { activeUntil = System.nanoTime() + 700_000_000L; }

    private volatile boolean fast;

    private void frameRate() {
        Surface s = view.getHolder().getSurface();
        if (s != null && s.isValid()) s.setFrameRate(fast ? 120f : 60f, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
    }

    private final Choreographer.FrameCallback vsync = new Choreographer.FrameCallback() {
        @Override
        public void doFrame(long t) {
            if (!resumed) return;
            Choreographer.getInstance().postFrameCallback(this);
            int st = status;
            boolean waves = (st & 4) != 0;
            if (waves != fast) { fast = waves; frameRate(); layoutInsets(); }
            if (!fast && t - lastVsync < 12_000_000L) return;  // 60 updates a second are plenty, except for the waveforms
            lastVsync = t;
            if ((st & 1) != 0 || System.nanoTime() < activeUntil) view.requestRender();
            boolean p = (st & 2) != 0;
            if (p != playingNow) { playingNow = p; if (p) takeFocus(); else dropFocus(); }
        }
    };

    private final class Renderer implements GLSurfaceView.Renderer {
        private long last;

        @Override
        public void onSurfaceCreated(GL10 gl, EGLConfig c) { Native.surface(); }

        @Override
        public void onSurfaceChanged(GL10 gl, int w, int h) {
            frameRate();
            runOnUiThread(MainActivity.this::layoutInsets);
        }

        @Override
        public void onDrawFrame(GL10 gl) {
            long n = System.nanoTime();
            double dt = last == 0 ? 0.016 : Math.min(0.1, (n - last) / 1e9);
            last = n;
            status = Native.frame(dt);
        }
    }

    // --------------------------------------------------------------- input
    void post(Runnable r) { wake(); view.queueEvent(r); view.requestRender(); }

    void sendKey(int key, boolean down, boolean pad) { post(() -> Native.key(key, down, pad)); }

    private boolean onTouch(MotionEvent e) {
        int a = e.getActionMasked(), i = e.getActionIndex();
        if (a == MotionEvent.ACTION_MOVE) {
            int n = e.getPointerCount();
            int[] id = new int[n];
            float[] x = new float[n], y = new float[n];
            for (int k = 0; k < n; k++) { id[k] = e.getPointerId(k); x[k] = e.getX(k); y[k] = e.getY(k); }
            post(() -> { for (int k = 0; k < n; k++) Native.touch(id[k], 1, x[k], y[k]); });
        } else if (a == MotionEvent.ACTION_CANCEL) {
            int n = e.getPointerCount();
            int[] id = new int[n];
            for (int k = 0; k < n; k++) id[k] = e.getPointerId(k);
            post(() -> { for (int k : id) Native.touch(k, 3, 0, 0); });
        } else {
            int id = e.getPointerId(i), ph = a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN ? 0 : 2;
            float x = e.getX(i), y = e.getY(i);
            post(() -> Native.touch(id, ph, x, y));
        }
        return true;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) { return pads.onKey(e) || super.dispatchKeyEvent(e); }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) { return pads.onMotion(e) || super.dispatchGenericMotionEvent(e); }

    @Override
    public void onBackPressed() { goBack(); }

    void goBack() { post(() -> { if (!Native.back()) runOnUiThread(() -> moveTaskToBack(true)); }); }

    @Override public void onInputDeviceAdded(int id) {
        InputDevice d = InputDevice.getDevice(id);
        if (d != null && Pads.isPad(d)) post(() -> Native.say("CONTROLLER CONNECTED"));
    }
    @Override public void onInputDeviceRemoved(int id) { if (pads.removed(id)) post(Native::padGone); }
    @Override public void onInputDeviceChanged(int id) {}

    // --------------------------------------------------- calls from native
    @SuppressWarnings("unused")
    void fromNative(int op, int arg, String s) {
        runOnUiThread(() -> {
            switch (op) {
                case 0: view.performHapticFeedback(arg == 0 ? HapticFeedbackConstants.KEYBOARD_TAP : HapticFeedbackConstants.LONG_PRESS); break;
                case 1: setMic(arg != 0); break;
                case 2: openPicker(); break;
                case 3: Importer.share(this, new File(s)); break;
                case 4: applySettings(); break;
                case 5: midi.dialog(); break;
                case 6: pads.dialog(); break;
                default:
            }
        });
    }

    private boolean lowLatency = true;

    private void applySettings() {
        int[] v = Native.settings();
        WindowManager.LayoutParams p = getWindow().getAttributes();
        p.screenBrightness = v[0] >= 255 ? WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE : Math.max(0.02f, v[0] / 255f);
        getWindow().setAttributes(p);
        if (v[1] != 0) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (lowLatency != (v[3] != 0)) { lowLatency = v[3] != 0; if (resumed) Native.reopen(); }
        if (resumed && (v[4] != 0) != micWanted) setMic(v[4] != 0);
    }

    private void setMic(boolean on) {
        micWanted = on;
        if (!on) { Native.mic(false); return; }
        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) Native.mic(true);
        else requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO}, REQ_MIC);
    }

    @Override
    public void onRequestPermissionsResult(int req, String[] p, int[] res) {
        if (req == REQ_MIC) {
            if (res.length > 0 && res[0] == PackageManager.PERMISSION_GRANTED) { if (micWanted) Native.mic(true); }
            else post(() -> Native.say("NO MICROPHONE PERMISSION"));
        } else if (req == Midi.REQ_BT) midi.onPermission(res);
    }

    private void openPicker() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        try { startActivityForResult(i, REQ_IMPORT); } catch (android.content.ActivityNotFoundException e) { post(() -> Native.say("NO FILE PICKER")); }
    }

    @Override
    protected void onActivityResult(int req, int res, Intent d) {
        super.onActivityResult(req, res, d);
        if (req != REQ_IMPORT || res != RESULT_OK || d == null) return;
        ArrayList<Uri> u = new ArrayList<>();
        if (d.getClipData() != null) for (int i = 0; i < d.getClipData().getItemCount(); i++) u.add(d.getClipData().getItemAt(i).getUri());
        else if (d.getData() != null) u.addAll(Collections.singletonList(d.getData()));
        Importer.run(this, root, u);
    }

    // --------------------------------------------------------- audio focus
    /** The lock screen controls need this. Asked once, the first time something plays. */
    private void askNotifications() {
        if (android.os.Build.VERSION.SDK_INT < 33 || Native.settings()[2] == 0 || getPreferences(0).getBoolean("askedNotify", false) || checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED) return;
        getPreferences(0).edit().putBoolean("askedNotify", true).apply();
        requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, REQ_NOTIFY);
    }

    private void takeFocus() {
        askNotifications();
        if (focus != null) return;
        focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setWillPauseWhenDucked(false)
                .setOnAudioFocusChangeListener(c -> { if (c == AudioManager.AUDIOFOCUS_LOSS || c == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) Native.transport(0); })
                .build();
        getSystemService(AudioManager.class).requestAudioFocus(focus);
    }

    private void dropFocus() {
        if (focus == null) return;
        getSystemService(AudioManager.class).abandonAudioFocusRequest(focus);
        focus = null;
    }
}
