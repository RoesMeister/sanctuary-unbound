package io.github.roesmeister.sanctuaryunbound.experimental;

import android.app.Application;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.FileObserver;
import android.provider.MediaStore;
import android.util.Log;
import java.io.*;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.regex.Pattern;

/** Only completed LAN diagnostics leave the private files directory. */
public final class LanLogs extends Application {
    // Called from the SDL recording thread, which has no app ClassLoader.
    public Object newRecorder() { return new GameplayRecorder(this); }
    private static final Pattern TRACE = Pattern.compile("lan-(host|guest)-[0-9]+-[0-9]+\\.log");
    private static final String TAG = "SanctuaryLAN";
    private final ExecutorService exports = Executors.newSingleThreadExecutor();
    private FileObserver observer;

    @Override public void onCreate() {
        super.onCreate();
        // Earlier Android versions keep private logs without broad storage access.
        if (Build.VERSION.SDK_INT < 29) return;
        File dir = getFilesDir();
        observer = new FileObserver(dir, FileObserver.CLOSE_WRITE) {
            @Override public void onEvent(int event, String name) {
                if (name != null && TRACE.matcher(name).matches())
                    exports.execute(() -> publish(new File(dir, name)));
            }
        };
        observer.startWatching();
        // Retry failed transfers, including existing traces from older builds.
        exports.execute(() -> {
            File[] files = dir.listFiles((d, name) -> TRACE.matcher(name).matches());
            if (files != null) for (File file : files) publish(file);
        });
    }

    private void publish(File file) {
        if (!file.isFile()) return;
        ContentResolver resolver = getContentResolver();
        Uri pending = null;
        try {
            // A startup scan may overlap writing or follow an interrupted session.
            try (RandomAccessFile check = new RandomAccessFile(file, "r")) {
                String footer = "LAN trace end";
                if (check.length() < footer.length()+1) return;
                check.seek(check.length()-footer.length()-1);
                if (!footer.equals(check.readLine())) return;
            }
            ContentValues values = new ContentValues();
            String name = file.getName().replace(".log", ".txt");
            values.put(MediaStore.MediaColumns.DISPLAY_NAME, name);
            values.put(MediaStore.MediaColumns.MIME_TYPE, "text/plain");
            values.put(MediaStore.MediaColumns.RELATIVE_PATH,
                    Environment.DIRECTORY_DOWNLOADS + "/Sanctuary Unbound/LAN/");
            values.put(MediaStore.MediaColumns.IS_PENDING, 1);
            pending = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values);
            if (pending == null) throw new IOException("Downloads unavailable");
            try (InputStream in = new FileInputStream(file);
                 OutputStream out = resolver.openOutputStream(pending, "w")) {
                if (out == null) throw new IOException("Cannot open Downloads");
                byte[] buf = new byte[32768];
                for (int n; (n = in.read(buf)) != -1;) out.write(buf, 0, n);
            }
            values.clear();
            values.put(MediaStore.MediaColumns.IS_PENDING, 0);
            if (resolver.update(pending, values, null, null) != 1)
                throw new IOException("Cannot publish LAN trace");
            pending = null;
            if (!file.delete()) Log.w(TAG, "Could not remove private copy of " + name);
            Log.i(TAG, "Exported " + name);
        } catch (IOException | RuntimeException e) {
            Log.w(TAG, "Keeping private LAN trace for retry", e);
            if (pending != null) {
                try { resolver.delete(pending, null, null); }
                catch (RuntimeException ignored) { /* Pending rows expire. */ }
            }
        }
    }
}
