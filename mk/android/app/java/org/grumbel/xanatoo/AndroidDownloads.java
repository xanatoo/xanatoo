// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.app.Activity;
import android.app.DownloadManager;
import android.app.Notification;
import android.app.NotificationManager;
import android.content.Context;
import android.os.Build;
import android.os.Environment;
import android.util.Log;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

// Publishes a file xanatoo already downloaded. Android 5.1–9 copy it into
// the public Downloads directory and register it with DownloadManager, which
// shows the system notification and lists it in the Downloads app. Android 10
// and later go through MediaStore (AndroidDownloadsQ) because scoped storage
// rejects a direct write. API 29 classes stay out of this file so Android 5
// can load it.
final class AndroidDownloads {
    static final int PROGRESS_ID = 0x584401;
    static final int REQUEST_STORAGE = 4401;
    static volatile int storageDecision; // 0 unknown, 2 denied

    private AndroidDownloads() {}

    static void onPermissionResult(int request, int[] results) {
        if (request != REQUEST_STORAGE) return;
        boolean granted = results.length > 0 && results[0] == android.content.pm.PackageManager.PERMISSION_GRANTED;
        storageDecision = granted ? 1 : 2;
    }

    static String storageAccess(Context ctx) {
        if (Build.VERSION.SDK_INT >= 29 || Build.VERSION.SDK_INT < 23) return "ready";
        return AndroidDownloadsM.storageAccess(ctx, storageDecision);
    }

    static void requestStorage(Activity activity) {
        if (Build.VERSION.SDK_INT >= 23 && Build.VERSION.SDK_INT < 29)
            AndroidDownloadsM.requestStorage(activity);
        if (Build.VERSION.SDK_INT >= 33)
            AndroidDownloadsT.requestNotifications(activity);
    }

    static String publish(Context ctx, byte[] src, byte[] name, byte[] mime, byte[] url) {
        if (Build.VERSION.SDK_INT >= 29)
            return AndroidDownloadsQ.publish(ctx, utf8(src), utf8(name), utf8(mime), utf8(url));
        return publishLegacy(ctx, utf8(src), utf8(name), utf8(mime), utf8(url));
    }

    static void showProgress(Context ctx, byte[] name, byte[] detail, int perMille) {
        if (Build.VERSION.SDK_INT >= 33 && ctx instanceof Activity)
            AndroidDownloadsT.requestNotifications((Activity) ctx);
        try {
            Notification.Builder builder = Build.VERSION.SDK_INT >= 26
                    ? AndroidDownloadsN.progress(ctx)
                    : new Notification.Builder(ctx);
            boolean unknown = perMille < 0;
            if (Build.VERSION.SDK_INT < 26)
                builder.setPriority(Notification.PRIORITY_LOW);
            builder.setSmallIcon(android.R.drawable.stat_sys_download)
                    .setContentTitle(shown(utf8(name)))
                    .setContentText(utf8(detail))
                    .setOngoing(true)
                    .setOnlyAlertOnce(true)
                    .setCategory(Notification.CATEGORY_PROGRESS)
                    .setProgress(1000, unknown ? 0 : Math.max(0, Math.min(perMille, 1000)), unknown);
            manager(ctx).notify(PROGRESS_ID, builder.build());
        } catch (RuntimeException e) {
            Log.w("xanatoo", "download progress notification hidden", e);
        }
    }

    static void hideProgress(Context ctx) {
        try {
            manager(ctx).cancel(PROGRESS_ID);
        } catch (RuntimeException e) {
            Log.w("xanatoo", "could not clear the download notification", e);
        }
    }

    private static String publishLegacy(Context ctx, String src, String name, String mime, String url) {
        if (!Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState()))
            return "error:shared storage is not available";
        File source = new File(src);
        if (!source.isFile()) return "error:downloaded file is missing";
        File dir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS);
        if (dir == null || (!dir.isDirectory() && !dir.mkdirs()))
            return "error:could not create the Downloads folder";
        String display = shown(name);
        File dest = uniqueFile(dir, display);
        if (source.getAbsolutePath().equals(dest.getAbsolutePath()))
            return "path:" + dest.getAbsolutePath();
        try {
            copy(source, dest);
        } catch (IOException e) {
            dest.delete();
            return "error:" + message(e);
        }
        dest.setReadable(true, false);
        hideProgress(ctx);
        try {
            DownloadManager manager = (DownloadManager) ctx.getSystemService(Context.DOWNLOAD_SERVICE);
            String description = url == null || url.isEmpty() ? "Saved by xanatoo" : clip(url, 180);
            manager.addCompletedDownload(display, description, true, mimeType(mime),
                    dest.getAbsolutePath(), Math.max(dest.length(), 0L), true);
        } catch (RuntimeException e) {
            // The file is already in the public folder. The system list is a bonus.
            Log.w("xanatoo", "DownloadManager did not list " + dest, e);
        }
        return "path:" + dest.getAbsolutePath();
    }

    static void copy(File src, File dest) throws IOException {
        InputStream in = new FileInputStream(src);
        try {
            OutputStream out = new FileOutputStream(dest);
            try {
                byte[] buf = new byte[65536];
                int n;
                while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            } finally {
                out.close();
            }
        } finally {
            in.close();
        }
    }

    static File uniqueFile(File dir, String name) {
        File dest = new File(dir, name);
        if (!dest.exists()) return dest;
        String base = name;
        String ext = "";
        int dot = name.lastIndexOf('.');
        if (dot > 0) {
            base = name.substring(0, dot);
            ext = name.substring(dot);
        }
        for (int i = 1; i < 10000; ++i) {
            dest = new File(dir, base + " (" + i + ")" + ext);
            if (!dest.exists()) return dest;
        }
        return new File(dir, base + "-" + System.currentTimeMillis() + ext);
    }

    static String mimeType(String mime) {
        if (mime == null) return "application/octet-stream";
        int semi = mime.indexOf(';');
        if (semi >= 0) mime = mime.substring(0, semi);
        mime = mime.trim();
        return mime.isEmpty() ? "application/octet-stream" : mime;
    }

    static String shown(String name) {
        if (name == null) return "download";
        name = name.trim();
        return name.isEmpty() ? "download" : name;
    }

    static String utf8(byte[] bytes) {
        if (bytes == null || bytes.length == 0) return "";
        try {
            return new String(bytes, "UTF-8");
        } catch (java.io.UnsupportedEncodingException e) {
            return "";
        }
    }

    static String message(Exception e) {
        String text = e.getMessage();
        if (text == null || text.isEmpty()) text = e.getClass().getSimpleName();
        return text.replace('\n', ' ');
    }

    static String clip(String text, int max) {
        return text.length() <= max ? text : text.substring(0, max);
    }

    private static NotificationManager manager(Context ctx) {
        return (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
    }
}
