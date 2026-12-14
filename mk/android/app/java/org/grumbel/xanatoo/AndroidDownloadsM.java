// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.Manifest;
import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.util.Log;

// Loaded only on API 23–28. checkSelfPermission and requestPermissions are
// not on Android 5, so they stay out of classes that device loads.
final class AndroidDownloadsM {
    private AndroidDownloadsM() {}

    static String storageAccess(Context ctx, int decision) {
        if (ctx.checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE)
                == PackageManager.PERMISSION_GRANTED)
            return "ready";
        return decision == 2 ? "denied" : "ask";
    }

    static void requestStorage(Activity activity) {
        try {
            if (activity.checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE)
                    == PackageManager.PERMISSION_GRANTED)
                return;
            activity.requestPermissions(
                    new String[] {Manifest.permission.WRITE_EXTERNAL_STORAGE},
                    AndroidDownloads.REQUEST_STORAGE);
        } catch (RuntimeException e) {
            Log.w("xanatoo", "could not ask for download storage", e);
        }
    }
}
