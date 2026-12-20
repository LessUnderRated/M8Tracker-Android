package org.ax8.tracker;

import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.DocumentsContract.Root;
import android.provider.DocumentsProvider;
import android.webkit.MimeTypeMap;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.util.Locale;

/** Shows the content folder (songs, samples, instruments, themes, renders) in Android's Files app. */
public final class FilesProvider extends DocumentsProvider {
    static final String AUTHORITY = "org.ax8.tracker.documents";
    private static final String CACHE = "cache:";
    private static final String[] ROOT_COLS = {Root.COLUMN_ROOT_ID, Root.COLUMN_FLAGS, Root.COLUMN_ICON, Root.COLUMN_TITLE, Root.COLUMN_DOCUMENT_ID, Root.COLUMN_AVAILABLE_BYTES};
    private static final String[] DOC_COLS = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_MIME_TYPE, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_LAST_MODIFIED, Document.COLUMN_FLAGS, Document.COLUMN_SIZE};
    private File base;

    @Override
    public boolean onCreate() { return true; }

    private File base() { if (base == null) base = MainActivity.contentRoot(getContext()); return base; }

    static Uri shareUri(Context c, File f) throws IOException {
        String b = MainActivity.contentRoot(c).getCanonicalPath(), p = f.getCanonicalPath();
        return DocumentsContract.buildDocumentUri(AUTHORITY, p.startsWith(b) ? "/" + p.substring(b.length()).replaceFirst("^/", "") : CACHE + f.getName());
    }

    private File file(String id) throws FileNotFoundException {
        try {
            boolean c = id.startsWith(CACHE);
            File b = c ? getContext().getCacheDir() : base(), f = c ? new File(b, id.substring(CACHE.length())) : new File(b, id);
            String cb = b.getCanonicalPath(), cf = f.getCanonicalPath();
            if (!cf.equals(cb) && !cf.startsWith(cb + File.separator)) throw new FileNotFoundException("outside of the content folder");
            return f;
        } catch (FileNotFoundException e) { throw e; } catch (IOException e) { throw new FileNotFoundException(e.getMessage()); }
    }

    private String id(File f) { String b = base().getAbsolutePath(), p = f.getAbsolutePath(); return p.length() <= b.length() ? "/" : p.substring(b.length()); }

    private static String mime(File f) {
        if (f.isDirectory()) return Document.MIME_TYPE_DIR;
        int d = f.getName().lastIndexOf('.');
        String m = d < 0 ? null : MimeTypeMap.getSingleton().getMimeTypeFromExtension(f.getName().substring(d + 1).toLowerCase(Locale.ROOT));
        return m == null ? "application/octet-stream" : m;
    }

    private void row(MatrixCursor c, File f, String id) {
        int fl = f.isDirectory() ? Document.FLAG_DIR_SUPPORTS_CREATE : Document.FLAG_SUPPORTS_WRITE;
        if (!id.equals("/")) fl |= Document.FLAG_SUPPORTS_DELETE | Document.FLAG_SUPPORTS_RENAME;
        c.newRow().add(Document.COLUMN_DOCUMENT_ID, id).add(Document.COLUMN_DISPLAY_NAME, id.equals("/") ? "AX8" : f.getName()).add(Document.COLUMN_SIZE, f.length()).add(Document.COLUMN_MIME_TYPE, mime(f)).add(Document.COLUMN_LAST_MODIFIED, f.lastModified()).add(Document.COLUMN_FLAGS, fl);
    }

    @Override
    public Cursor queryRoots(String[] p) {
        MatrixCursor c = new MatrixCursor(p == null ? ROOT_COLS : p);
        c.newRow().add(Root.COLUMN_ROOT_ID, "ax8").add(Root.COLUMN_DOCUMENT_ID, "/").add(Root.COLUMN_TITLE, "AX8 Tracker").add(Root.COLUMN_FLAGS, Root.FLAG_SUPPORTS_CREATE | Root.FLAG_LOCAL_ONLY | Root.FLAG_SUPPORTS_IS_CHILD).add(Root.COLUMN_ICON, R.drawable.ic_launcher_fg).add(Root.COLUMN_AVAILABLE_BYTES, base().getFreeSpace());
        return c;
    }

    @Override
    public Cursor queryDocument(String id, String[] p) throws FileNotFoundException {
        File f = file(id);
        if (!f.exists()) throw new FileNotFoundException(id);
        MatrixCursor c = new MatrixCursor(p == null ? DOC_COLS : p);
        row(c, f, id);
        return c;
    }

    @Override
    public Cursor queryChildDocuments(String id, String[] p, String sort) throws FileNotFoundException {
        MatrixCursor c = new MatrixCursor(p == null ? DOC_COLS : p);
        File[] l = file(id).listFiles();
        if (l != null) for (File f : l) row(c, f, id(f));
        c.setNotificationUri(getContext().getContentResolver(), DocumentsContract.buildChildDocumentsUri(AUTHORITY, id));
        return c;
    }

    private void changed(File dir) { getContext().getContentResolver().notifyChange(DocumentsContract.buildChildDocumentsUri(AUTHORITY, id(dir)), null); }

    @Override
    public ParcelFileDescriptor openDocument(String id, String mode, CancellationSignal s) throws FileNotFoundException { return ParcelFileDescriptor.open(file(id), ParcelFileDescriptor.parseMode(mode)); }

    @Override
    public boolean isChildDocument(String parent, String id) { return parent.equals("/") ? id.startsWith("/") : id.startsWith(parent + "/"); }

    @Override
    public String createDocument(String parent, String mime, String name) throws FileNotFoundException {
        File d = file(parent), f = file((parent.equals("/") ? "" : parent) + "/" + name.replace('/', '_'));
        try { if (!(Document.MIME_TYPE_DIR.equals(mime) ? f.mkdir() : f.createNewFile())) throw new FileNotFoundException("already exists"); } catch (FileNotFoundException e) { throw e; } catch (IOException e) { throw new FileNotFoundException(e.getMessage()); }
        changed(d);
        return id(f);
    }

    @Override
    public void deleteDocument(String id) throws FileNotFoundException {
        File f = file(id);
        if (id.equals("/") || !remove(f)) throw new FileNotFoundException("cannot delete " + id);
        changed(f.getParentFile());
    }

    private static boolean remove(File f) { File[] l = f.listFiles(); if (l != null) for (File c : l) if (!remove(c)) return false; return f.delete(); }

    @Override
    public String renameDocument(String id, String name) throws FileNotFoundException {
        File f = file(id), t = new File(f.getParentFile(), name.replace('/', '_'));
        if (t.exists() || !f.renameTo(t)) throw new FileNotFoundException("cannot rename " + id);
        changed(f.getParentFile());
        return id(t);
    }
}
