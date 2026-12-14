// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.util.Log;

// POST_NOTIFICATIONS is a runtime permission on API 33. Loaded only then.
final class AndroidDownloadsT {
    private static volatile boolean requested;

    private AndroidDownloadsT() {}

    static void requestNotifications(Activity activity) {
        if (requested) return;
        requested = true;
        try {
            if (activity.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                    == PackageManager.PERMISSION_GRANTED)
                return;
            activity.requestPermissions(
                    new String[] {Manifest.permission.POST_NOTIFICATIONS},
                    4402);
        } catch (RuntimeException e) {
            Log.w("xanatoo", "could not ask for download notifications", e);
        }
    }
}
