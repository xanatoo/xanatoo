// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.app.Notification;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Environment;
import android.provider.MediaStore;
import android.util.Log;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.io.OutputStream;

// MediaStore.Downloads exists on API 29+. Loaded only then, so Android 5
// never resolves this class.
final class AndroidDownloadsQ {
    private AndroidDownloadsQ() {}

    static String publish(Context ctx, String src, String name, String mime, String url) {
        File source = new File(src);
        if (!source.isFile()) return "error:downloaded file is missing";
        ContentResolver resolver = ctx.getContentResolver();
        ContentValues values = new ContentValues();
        String display = AndroidDownloads.shown(name);
        String type = AndroidDownloads.mimeType(mime);
        values.put(MediaStore.Downloads.DISPLAY_NAME, display);
        values.put(MediaStore.Downloads.MIME_TYPE, type);
        values.put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS);
        values.put(MediaStore.Downloads.IS_PENDING, 1);
        Uri collection = MediaStore.Downloads.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY);
        Uri item;
        try {
            item = resolver.insert(collection, values);
        } catch (RuntimeException e) {
            Log.w("xanatoo", "could not create a Downloads entry", e);
            return "error:" + AndroidDownloads.message(e);
        }
        if (item == null) return "error:could not create a Downloads entry";
        try {
            OutputStream out = resolver.openOutputStream(item);
            if (out == null) throw new java.io.IOException("no output stream");
            try {
                InputStream in = new FileInputStream(source);
                try {
                    byte[] buf = new byte[65536];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                } finally {
                    in.close();
                }
            } finally {
                out.close();
            }
            values.clear();
            values.put(MediaStore.Downloads.IS_PENDING, 0);
            if (resolver.update(item, values, null, null) < 1)
                throw new java.io.IOException("could not finish the Downloads entry");
        } catch (Exception e) {
            try {
                resolver.delete(item, null, null);
            } catch (RuntimeException ignored) {
            }
            Log.w("xanatoo", "could not write the Downloads entry", e);
            return "error:" + AndroidDownloads.message(e);
        }
        AndroidDownloads.hideProgress(ctx);
        notifyComplete(ctx, item, display, type, url);
        String path = readablePath(resolver, item);
        return path == null ? "keep" : "path:" + path;
    }

    private static String readablePath(ContentResolver resolver, Uri item) {
        Cursor cursor = null;
        try {
            cursor = resolver.query(item, new String[] {MediaStore.MediaColumns.DATA},
                    null, null, null);
            if (cursor == null || !cursor.moveToFirst()) return null;
            String data = cursor.getString(0);
            if (data != null && new File(data).canRead()) return data;
        } catch (RuntimeException e) {
            Log.w("xanatoo", "Downloads entry has no readable path", e);
        } finally {
            if (cursor != null) cursor.close();
        }
        return null;
    }

    private static void notifyComplete(Context ctx, Uri item, String name, String mime, String url) {
        try {
            Intent view = new Intent(Intent.ACTION_VIEW);
            view.setDataAndType(item, mime);
            view.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
            int flags = PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE;
            PendingIntent pending = PendingIntent.getActivity(ctx, item.hashCode(), view, flags);
            String text = url == null || url.isEmpty() ? "Download complete" : AndroidDownloads.clip(url, 180);
            Notification notification = AndroidDownloadsN.done(ctx)
                    .setSmallIcon(android.R.drawable.stat_sys_download_done)
                    .setContentTitle(name)
                    .setContentText(text)
                    .setAutoCancel(true)
                    .setCategory(Notification.CATEGORY_PROGRESS)
                    .setContentIntent(pending)
                    .build();
            NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
            nm.notify(item.hashCode(), notification);
        } catch (RuntimeException e) {
            Log.w("xanatoo", "download complete notification hidden", e);
        }
    }
}
