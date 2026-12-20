package org.ax8.tracker;

import android.content.Context;
import android.content.res.AssetManager;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/** Copies the bundled sounds, if the app was built with any, into the content folder once, so the tracker can open them like any other file. */
final class Sounds {
    private static final String MARK = "System/SAMPLES.v2";

    private Sounds() {}

    static void unpack(Context c, File root) {
        File mark = new File(root, MARK);
        if (mark.exists()) return;
        try {
            String[] packs = c.getAssets().list("Samples");
            if (packs == null || packs.length == 0) return;
            copy(c.getAssets(), "Samples", new File(root, "Samples"), new byte[1 << 16]);
            File d = mark.getParentFile();
            if (d != null && !d.isDirectory() && !d.mkdirs()) return;
            try (OutputStream o = new FileOutputStream(mark)) { o.write(1); }
        } catch (IOException e) { Log.e("AX8", "sounds not unpacked, trying again next start", e); }
    }

    private static void copy(AssetManager am, String from, File to, byte[] buf) throws IOException {
        String[] kids = am.list(from);
        if (kids != null && kids.length > 0) {
            if (!to.isDirectory() && !to.mkdirs()) throw new IOException("cannot create " + to);
            for (String k : kids) copy(am, from + "/" + k, new File(to, k), buf);
            return;
        }
        if (to.exists()) return;  // never replaces a file the user may have changed
        File part = new File(to.getPath() + ".part");
        try (InputStream in = am.open(from); OutputStream out = new FileOutputStream(part)) { for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n); }
        if (!part.renameTo(to)) throw new IOException("cannot write " + to);
    }
}
