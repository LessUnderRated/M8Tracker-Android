package org.ax8.tracker;

import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * Game controllers (Xbox over Bluetooth, USB pads) and hardware keyboards.
 * Several buttons may drive the same tracker key, so keys are released only when the last one lifts.
 */
final class Pads {
    static final int LEFT = 0, UP = 1, DOWN = 2, RIGHT = 3, SHIFT = 4, PLAY = 5, OPT = 6, EDIT = 7, HELP = 100;
    private static final int NAV = 200;  // right stick: changes view directly, like SHIFT+direction
    private static final String[] NAMES = {"LEFT", "UP", "DOWN", "RIGHT", "SHIFT", "PLAY", "OPTION", "EDIT"};
    private static final int[][] DEFAULT_PAD = {
            {KeyEvent.KEYCODE_BUTTON_A, EDIT}, {KeyEvent.KEYCODE_BUTTON_B, OPT}, {KeyEvent.KEYCODE_BUTTON_X, SHIFT}, {KeyEvent.KEYCODE_BUTTON_Y, PLAY},
            {KeyEvent.KEYCODE_BUTTON_START, PLAY}, {KeyEvent.KEYCODE_BUTTON_SELECT, HELP}, {KeyEvent.KEYCODE_BUTTON_L1, SHIFT}, {KeyEvent.KEYCODE_BUTTON_R1, OPT},
            {KeyEvent.KEYCODE_BUTTON_L2, SHIFT}, {KeyEvent.KEYCODE_BUTTON_R2, EDIT}, {KeyEvent.KEYCODE_BUTTON_THUMBL, PLAY}, {KeyEvent.KEYCODE_BUTTON_THUMBR, PLAY}};
    private static final int[][] DEFAULT_KEYS = {
            {KeyEvent.KEYCODE_SHIFT_LEFT, SHIFT}, {KeyEvent.KEYCODE_SHIFT_RIGHT, SHIFT}, {KeyEvent.KEYCODE_SPACE, PLAY}, {KeyEvent.KEYCODE_Z, OPT}, {KeyEvent.KEYCODE_ALT_LEFT, OPT},
            {KeyEvent.KEYCODE_X, EDIT}, {KeyEvent.KEYCODE_CTRL_LEFT, EDIT}, {KeyEvent.KEYCODE_ENTER, EDIT}, {KeyEvent.KEYCODE_DEL, OPT}, {KeyEvent.KEYCODE_F1, HELP}};

    private final MainActivity act;
    private final SharedPreferences prefs;
    private final Map<Integer, Integer> map = new HashMap<>();
    private final Map<Integer, Set<Integer>> holding = new HashMap<>();  // tracker key -> sources holding it
    private final Set<Integer> devices = new HashSet<>();
    private final boolean[] axis = new boolean[10];
    private AlertDialog capture;
    private int captureKey = -1;

    Pads(MainActivity a) { act = a; prefs = a.getSharedPreferences("pads", 0); load(); }

    private void load() {
        map.clear();
        for (int[] d : DEFAULT_KEYS) map.put(d[0], d[1]);
        for (int[] d : DEFAULT_PAD) map.put(d[0], d[1]);
        for (Map.Entry<String, ?> e : prefs.getAll().entrySet()) map.put(Integer.parseInt(e.getKey()), (Integer) e.getValue());
    }

    static boolean isPad(InputDevice d) {
        int s = d.getSources();
        return (s & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD || (s & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
    }

    private void set(int key, int source, boolean down, boolean pad) {
        if (key < 0) return;
        Set<Integer> h = holding.computeIfAbsent(key, k -> new HashSet<>());
        boolean was = !h.isEmpty();
        if (down) h.add(source); else h.remove(source);
        boolean now = !h.isEmpty();
        if (was != now) act.sendKey(key, now, pad);
    }

    boolean onKey(KeyEvent e) {
        int c = e.getKeyCode();
        InputDevice dev = e.getDevice();
        boolean pad = KeyEvent.isGamepadButton(c) || (dev != null && isPad(dev) && c >= KeyEvent.KEYCODE_DPAD_UP && c <= KeyEvent.KEYCODE_DPAD_CENTER);
        if (c == KeyEvent.KEYCODE_BACK || c == KeyEvent.KEYCODE_ESCAPE) {
            if (dev != null && isPad(dev)) return true;  // pads send BACK as a fallback for B, which is handled above
            if (e.getAction() == KeyEvent.ACTION_UP) act.goBack();
            return true;
        }
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        int k;
        switch (c) {
            case KeyEvent.KEYCODE_DPAD_LEFT: k = LEFT; break;
            case KeyEvent.KEYCODE_DPAD_RIGHT: k = RIGHT; break;
            case KeyEvent.KEYCODE_DPAD_UP: k = UP; break;
            case KeyEvent.KEYCODE_DPAD_DOWN: k = DOWN; break;
            default: Integer m = map.get(c); k = m == null ? -1 : m;
        }
        if (k < 0) return pad;  // swallow unmapped pad buttons so they do not trigger system fallbacks
        if (dev != null) devices.add(dev.getId());
        if (e.getRepeatCount() == 0) set(k, c, down, pad);
        return true;
    }

    boolean onMotion(MotionEvent e) {
        if ((e.getSource() & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK || e.getAction() != MotionEvent.ACTION_MOVE) return false;
        devices.add(e.getDeviceId());
        float hx = e.getAxisValue(MotionEvent.AXIS_HAT_X), hy = e.getAxisValue(MotionEvent.AXIS_HAT_Y);
        float lx = e.getAxisValue(MotionEvent.AXIS_X), ly = e.getAxisValue(MotionEvent.AXIS_Y);
        if (Math.abs(lx) > Math.abs(ly)) ly = 0; else lx = 0;  // one direction at a time, diagonals would jitter
        dir(0, LEFT, Math.max(-hx, 0), -lx);
        dir(1, RIGHT, Math.max(hx, 0), lx);
        dir(2, UP, Math.max(-hy, 0), -ly);
        dir(3, DOWN, Math.max(hy, 0), ly);
        float rx = e.getAxisValue(MotionEvent.AXIS_Z), ry = e.getAxisValue(MotionEvent.AXIS_RZ);
        if (Math.abs(rx) > Math.abs(ry)) ry = 0; else rx = 0;
        nav(4, LEFT, -rx); nav(5, RIGHT, rx); nav(6, UP, -ry); nav(7, DOWN, ry);
        float lt = Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE));
        float rt = Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS));
        trigger(8, KeyEvent.KEYCODE_BUTTON_L2, lt);
        trigger(9, KeyEvent.KEYCODE_BUTTON_R2, rt);
        return true;
    }

    private boolean edge(int slot, float v) {
        boolean on = axis[slot] ? v > 0.35f : v > 0.55f;  // hysteresis
        if (on == axis[slot]) return false;
        axis[slot] = on;
        return true;
    }

    private void dir(int slot, int key, float hat, float stick) { if (edge(slot, Math.max(hat, stick))) set(key, 1000 + slot, axis[slot], true); }

    private void nav(int slot, int key, float v) { if (edge(slot, v) && axis[slot]) act.sendKey(NAV + key, true, true); }

    private void trigger(int slot, int code, float v) {
        if (!edge(slot, v)) return;
        if (axis[slot] && captured(code)) return;
        Integer k = map.get(code);
        if (k != null) set(k, 1000 + slot, axis[slot], true);
    }

    boolean removed(int id) {
        if (!devices.remove(id)) return false;
        holding.clear();
        java.util.Arrays.fill(axis, false);
        return true;
    }

    // ------------------------------------------------------------ remapping
    private String bound(int key) {
        StringBuilder b = new StringBuilder();
        for (Map.Entry<Integer, Integer> e : map.entrySet())
            if (e.getValue() == key) { if (b.length() > 0) b.append(", "); b.append(KeyEvent.keyCodeToString(e.getKey()).replace("KEYCODE_", "").replace("BUTTON_", "").replace('_', ' ')); }
        return b.length() == 0 ? "not set" : b.toString();
    }

    void dialog() {
        String[] items = new String[6];
        int[] keys = {EDIT, OPT, SHIFT, PLAY, HELP};
        for (int i = 0; i < keys.length; i++) items[i] = (keys[i] == HELP ? "HELP" : NAMES[keys[i]]) + ":  " + bound(keys[i]);
        items[5] = "Reset to defaults";
        new AlertDialog.Builder(act).setTitle("Controller and keyboard buttons").setItems(items, (d, i) -> {
            if (i == 5) { prefs.edit().clear().apply(); load(); dialog(); } else listen(keys[i]);
        }).setNegativeButton("Close", null).show();
    }

    private void listen(int key) {
        captureKey = key;
        capture = new AlertDialog.Builder(act).setTitle("Press a button for " + (key == HELP ? "HELP" : NAMES[key])).setMessage("It will be added to the buttons already used for it.").setNegativeButton("Cancel", null).create();
        capture.setOnKeyListener((d, c, e) -> {
            if (c == KeyEvent.KEYCODE_BACK || c == KeyEvent.KEYCODE_ESCAPE || (c >= KeyEvent.KEYCODE_DPAD_UP && c <= KeyEvent.KEYCODE_DPAD_CENTER) || e.getAction() != KeyEvent.ACTION_DOWN) return false;
            return captured(c);
        });
        capture.setOnDismissListener(d -> { capture = null; captureKey = -1; });
        capture.show();
    }

    private boolean captured(int code) {
        if (capture == null || captureKey < 0) return false;
        prefs.edit().putInt(String.valueOf(code), captureKey).apply();
        map.put(code, captureKey);
        capture.dismiss();
        dialog();
        return true;
    }
}
