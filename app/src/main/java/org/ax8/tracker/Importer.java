package org.ax8.tracker;

import android.content.ClipData;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.media.AudioFormat;
import android.media.MediaCodec;
import android.media.MediaExtractor;
import android.media.MediaFormat;
import android.net.Uri;
import android.provider.OpenableColumns;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

/** Copies shared or picked files into the content folder, converts compressed audio to WAV, and shares files back out. */
final class Importer {
    private static final long MAX_UNZIPPED = 2L << 30;

    private Importer() {}

    static void run(MainActivity act, File root, List<Uri> uris) {
        new Thread(() -> {
            String last = null, err = null;
            int n = 0;
            for (Uri u : uris) {
                try { last = one(act, root, u); n++; } catch (Exception e) { err = e.getMessage(); android.util.Log.w("ax8", "import failed", e); }
            }
            final String open = uris.size() == 1 ? last : null, msg = n == 0 ? "IMPORT FAILED" + (err == null ? "" : ": " + err.toUpperCase(Locale.ROOT)) : "IMPORTED " + n + " FILES";
            act.runOnUiThread(() -> act.post(() -> { if (open != null) Native.open(open); else Native.say(msg); }));
        }, "import").start();
    }

    private static String displayName(ContentResolver r, Uri u) {
        try (Cursor c = r.query(u, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst() && c.getString(0) != null) return clean(c.getString(0));
        } catch (RuntimeException ignored) { }
        String p = u.getLastPathSegment();
        return clean(p == null ? "FILE" : p);
    }

    private static String clean(String n) {
        n = n.substring(n.lastIndexOf('/') + 1).replaceAll("[^A-Za-z0-9 ._()#-]", "_");
        while (n.startsWith(".")) n = n.substring(1);
        return n.isEmpty() ? "FILE" : n.length() > 60 ? n.substring(n.length() - 60) : n;
    }

    private static File fresh(File dir, String name) {
        if (!dir.isDirectory() && !dir.mkdirs()) android.util.Log.w("ax8", "cannot create " + dir);
        File f = new File(dir, name);
        int dot = name.lastIndexOf('.');
        String a = dot < 0 ? name : name.substring(0, dot), b = dot < 0 ? "" : name.substring(dot);
        for (int i = 2; f.exists(); i++) f = new File(dir, a + "_" + i + b);
        return f;
    }

    private static String one(MainActivity act, File root, Uri u) throws IOException {
        ContentResolver r = act.getContentResolver();
        String name = displayName(r, u), low = name.toLowerCase(Locale.ROOT);
        if (low.endsWith(".zip")) return unzip(r, root, u, name.substring(0, name.length() - 4));
        String dir = low.endsWith(".m8s") ? "Songs" : low.endsWith(".m8i") ? "Instruments/Imported" : low.endsWith(".m8n") ? "Scales" : low.endsWith(".m8t") ? "Themes" : low.endsWith(".wav") ? "Samples/Imported" : null;
        if (dir == null && isWav(r, u)) { dir = "Samples/Imported"; name += ".wav"; }  // some apps share without a usable name
        if (dir != null) {
            File f = fresh(new File(root, dir), name);
            try (InputStream in = r.openInputStream(u); OutputStream out = new FileOutputStream(f)) { copy(in, out, Long.MAX_VALUE); }
            return f.getAbsolutePath();
        }
        int dot = name.lastIndexOf('.');
        File f = fresh(new File(root, "Samples/Imported"), (dot > 0 ? name.substring(0, dot) : name) + ".wav");
        decode(act, u, f);
        return f.getAbsolutePath();
    }

    private static boolean isWav(ContentResolver r, Uri u) throws IOException {
        try (InputStream in = r.openInputStream(u)) {
            byte[] h = new byte[12];
            return in != null && in.readNBytes(h, 0, 12) == 12 && new String(h, 0, 4, java.nio.charset.StandardCharsets.US_ASCII).equals("RIFF") && new String(h, 8, 4, java.nio.charset.StandardCharsets.US_ASCII).equals("WAVE");
        }
    }

    private static long copy(InputStream in, OutputStream out, long max) throws IOException {
        if (in == null) throw new IOException("cannot read file");
        byte[] b = new byte[65536];
        long t = 0;
        for (int n; (n = in.read(b)) > 0; ) { t += n; if (t > max) throw new IOException("file too large"); out.write(b, 0, n); }
        return t;
    }

    /** Bundles and sample packs. Entries that try to escape the target folder are refused. */
    private static String unzip(ContentResolver r, File root, Uri u, String name) throws IOException {
        File base = fresh(new File(root, "Bundles"), name);
        String canon = base.getCanonicalPath() + File.separator, song = null;
        long left = MAX_UNZIPPED;
        try (ZipInputStream z = new ZipInputStream(new BufferedInputStream(r.openInputStream(u)))) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                File f = new File(base, e.getName());
                if (!f.getCanonicalPath().startsWith(canon)) throw new IOException("unsafe zip entry");
                if (e.isDirectory()) continue;
                File p = f.getParentFile();
                if (p != null && !p.isDirectory() && !p.mkdirs()) throw new IOException("cannot create folder");
                try (OutputStream out = new FileOutputStream(f)) { left -= copy(z, out, left); }
                if (song == null && f.getName().toLowerCase(Locale.ROOT).endsWith(".m8s")) song = f.getAbsolutePath();
            }
        }
        return song != null ? song : base.getAbsolutePath();
    }

    private static void decode(MainActivity act, Uri u, File out) throws IOException {
        MediaExtractor x = new MediaExtractor();
        MediaCodec c = null;
        try {
            x.setDataSource(act, u, null);
            MediaFormat f = null;
            for (int i = 0; i < x.getTrackCount(); i++) { MediaFormat q = x.getTrackFormat(i); String m = q.getString(MediaFormat.KEY_MIME); if (m != null && m.startsWith("audio/")) { f = q; x.selectTrack(i); break; } }
            if (f == null) throw new IOException("not an audio file");
            c = MediaCodec.createDecoderByType(f.getString(MediaFormat.KEY_MIME));
            c.configure(f, null, null, 0);
            c.start();
            ByteArrayOutputStream pcm = new ByteArrayOutputStream();
            MediaCodec.BufferInfo bi = new MediaCodec.BufferInfo();
            int rate = f.getInteger(MediaFormat.KEY_SAMPLE_RATE), ch = f.getInteger(MediaFormat.KEY_CHANNEL_COUNT), enc = AudioFormat.ENCODING_PCM_16BIT;
            boolean fed = false;
            while (true) {
                if (!fed) {
                    int i = c.dequeueInputBuffer(10000);
                    if (i >= 0) { int n = x.readSampleData(c.getInputBuffer(i), 0); if (n < 0) { c.queueInputBuffer(i, 0, 0, 0, MediaCodec.BUFFER_FLAG_END_OF_STREAM); fed = true; } else { c.queueInputBuffer(i, 0, n, x.getSampleTime(), 0); x.advance(); } }
                }
                int o = c.dequeueOutputBuffer(bi, 10000);
                if (o == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) { MediaFormat q = c.getOutputFormat(); rate = q.getInteger(MediaFormat.KEY_SAMPLE_RATE); ch = q.getInteger(MediaFormat.KEY_CHANNEL_COUNT); enc = q.getInteger(MediaFormat.KEY_PCM_ENCODING, AudioFormat.ENCODING_PCM_16BIT); }
                if (o < 0) continue;
                byte[] b = new byte[bi.size];
                ByteBuffer ob = c.getOutputBuffer(o);
                if (ob != null) { ob.position(bi.offset); ob.get(b); }
                c.releaseOutputBuffer(o, false);
                pcm.write(b);
                if (pcm.size() > 400_000_000) throw new IOException("audio too long");
                if ((bi.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) break;
            }
            if (ch > 2) throw new IOException("more than two channels");
            boolean fl = enc == AudioFormat.ENCODING_PCM_FLOAT;
            int bits = fl ? 32 : 16, len = pcm.size();
            ByteBuffer h = ByteBuffer.allocate(44).order(ByteOrder.LITTLE_ENDIAN);
            h.put("RIFF".getBytes()).putInt(36 + len).put("WAVEfmt ".getBytes()).putInt(16).putShort((short) (fl ? 3 : 1)).putShort((short) ch).putInt(rate).putInt(rate * ch * bits / 8).putShort((short) (ch * bits / 8)).putShort((short) bits).put("data".getBytes()).putInt(len);
            try (OutputStream os = new FileOutputStream(out)) { os.write(h.array()); pcm.writeTo(os); }
        } finally {
            if (c != null) c.release();
            x.release();
        }
    }

    static void share(MainActivity act, File f) {
        new Thread(() -> {
            try {
                File send = f;
                if (f.isDirectory()) {
                    send = new File(act.getCacheDir(), f.getName() + ".zip");
                    try (ZipOutputStream z = new ZipOutputStream(new FileOutputStream(send))) { zip(z, f, ""); }
                }
                Uri u = FilesProvider.shareUri(act, send);
                String type = send.getName().endsWith(".wav") ? "audio/wav" : send.getName().endsWith(".zip") ? "application/zip" : "application/octet-stream";
                Intent i = new Intent(Intent.ACTION_SEND).setType(type).putExtra(Intent.EXTRA_STREAM, u).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                i.setClipData(ClipData.newRawUri(send.getName(), u));
                act.runOnUiThread(() -> act.startActivity(Intent.createChooser(i, "Share " + f.getName())));
            } catch (IOException e) { act.runOnUiThread(() -> act.post(() -> Native.say("SHARE FAILED"))); }
        }, "share").start();
    }

    private static void zip(ZipOutputStream z, File d, String pre) throws IOException {
        File[] l = d.listFiles();
        if (l == null) return;
        for (File f : l) {
            if (f.isDirectory()) { zip(z, f, pre + f.getName() + "/"); continue; }
            z.putNextEntry(new ZipEntry(pre + f.getName()));
            try (InputStream in = new FileInputStream(f)) { copy(in, z, Long.MAX_VALUE); }
            z.closeEntry();
        }
    }
}
