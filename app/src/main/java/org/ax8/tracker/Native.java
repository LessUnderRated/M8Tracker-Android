package org.ax8.tracker;

import android.media.midi.MidiDevice;

/** Entry points into libax8. Methods marked GL must run on the GL thread, which owns the UI state. */
final class Native {
    static { System.loadLibrary("ax8"); }

    private Native() {}

    static native void init(MainActivity act, String root);
    static native void surface();                                            // GL
    static native void resize(int w, int h, float density, int l, int t, int r, int b); // GL
    static native void hole(float x, float y, float r);                      // GL, camera hole in pixels, r 0 when there is none
    static native int frame(double dt);                                      // GL
    static native void touch(int id, int phase, float x, float y);           // GL
    static native void key(int key, boolean down, boolean pad);              // GL
    static native void releaseAll();                                         // GL
    static native void padGone();                                            // GL
    static native boolean back();                                            // GL
    static native void open(String path);                                    // GL
    static native void say(String text);                                     // GL
    static native void save();                                               // GL
    static native void audio(boolean on);
    static native void reopen();
    static native void mic(boolean on);
    static native void transport(int op);                                    // 0 stop, 1 play, 2 toggle
    static native boolean playing();
    static native String title();
    static native int[] settings();
    static native void midiAdd(int id, MidiDevice dev, boolean launchpad);
    static native void midiRemove(int id);
}
