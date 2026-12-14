// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.content.Context;

// Notification channels exist on API 26+. This class is loaded only then.
final class AndroidDownloadsN {
    static final String PROGRESS = "xanatoo.download-progress";
    static final String DONE = "xanatoo.downloads";

    private AndroidDownloadsN() {}

    static void ensure(Context ctx) {
        NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
        if (nm.getNotificationChannel(PROGRESS) == null) {
            NotificationChannel progress = new NotificationChannel(
                    PROGRESS, "Download progress", NotificationManager.IMPORTANCE_LOW);
            nm.createNotificationChannel(progress);
        }
        if (nm.getNotificationChannel(DONE) == null) {
            NotificationChannel done = new NotificationChannel(
                    DONE, "Downloads", NotificationManager.IMPORTANCE_DEFAULT);
            done.setDescription("Files xanatoo has saved");
            nm.createNotificationChannel(done);
        }
    }

    static Notification.Builder progress(Context ctx) {
        ensure(ctx);
        return new Notification.Builder(ctx, PROGRESS);
    }

    static Notification.Builder done(Context ctx) {
        ensure(ctx);
        return new Notification.Builder(ctx, DONE);
    }
}
