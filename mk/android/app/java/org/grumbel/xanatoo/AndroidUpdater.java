// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageInfo;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import android.util.Log;
import android.widget.Toast;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.UUID;
import org.json.JSONObject;

final class AndroidUpdater {
    private static final String DOWNLOADS = "https://xanatoo.github.io/downloads/";
    private static final String LAST_CHECK = "update_check";
    private static final long INTERVAL = 24L * 60 * 60 * 1000;
    private static final int ALLOW_INSTALLS = 702;

    // UI thread owns the attempt and installer callbacks. Workers only read
    // cancellation and post their results back to the UI thread.
    private static final class Attempt {
        boolean manual;
        volatile boolean cancelled;
        int sessionId = -1;
        String file;
        boolean waitingForSettings;
        Runnable foregroundAction;
        BroadcastReceiver receiver;
        PendingIntent callback;
    }

    private final Activity activity;
    private boolean automatic;
    private boolean resumed;
    private boolean destroyed;
    private Attempt attempt;

    AndroidUpdater(Activity activity) {
        this.activity = activity;
    }

    void setAutomatic(boolean enabled) {
        automatic = enabled;
        if (enabled) check(false);
        else if (attempt != null && !attempt.manual) finish(attempt);
    }

    void checkNow() {
        check(true);
    }

    void resume() {
        resumed = true;
        continueInForeground();
    }

    void pause() {
        resumed = false;
    }

    void destroy() {
        destroyed = true;
        if (attempt != null) finish(attempt);
    }

    private void check(boolean manual) {
        if (destroyed || activity.isFinishing()) return;
        if (attempt != null) {
            if (manual) {
                attempt.manual = true;
                message("An update check or installation is already in progress.");
            }
            return;
        }
        long last = activity.getPreferences(Context.MODE_PRIVATE).getLong(LAST_CHECK, 0);
        long now = System.currentTimeMillis();
        if (!manual && (!automatic || (now >= last && now - last < INTERVAL))) return;

        Attempt current = new Attempt();
        current.manual = manual;
        attempt = current;
        if (manual) message("Checking for updates…");
        new Thread(() -> {
            try {
                JSONObject release = readRelease();
                long available = release.getLong("lastModified");
                PackageInfo installed = activity.getPackageManager()
                        .getPackageInfo(activity.getPackageName(), 0);
                long installedCode = Build.VERSION.SDK_INT >= 28
                        ? installed.getLongVersionCode() : installed.versionCode;
                String file = release.getString("file");
                if (!file.matches("xanatoo[A-Za-z0-9._+-]*\\.apk") || available <= 0) {
                    throw new IOException("Invalid Android release metadata");
                }
                activity.runOnUiThread(() -> checked(current, available > installedCode ? file : null));
            } catch (Exception e) {
                activity.runOnUiThread(() -> failed(current, "Could not check for updates.", e));
            }
        }, "xanatoo-update-check").start();
    }

    private static JSONObject readRelease() throws Exception {
        HttpURLConnection connection = open(DOWNLOADS + "versions/android.json");
        try (InputStream input = response(connection)) {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] buffer = new byte[1024];
            int count;
            while ((count = input.read(buffer)) != -1) {
                if (bytes.size() + count > 8192) throw new IOException("Release metadata too large");
                bytes.write(buffer, 0, count);
            }
            return new JSONObject(bytes.toString("UTF-8"));
        } finally {
            connection.disconnect();
        }
    }

    private void checked(Attempt current, String file) {
        if (attempt != current) return;
        activity.getPreferences(Context.MODE_PRIVATE).edit()
                .putLong(LAST_CHECK, System.currentTimeMillis()).apply();
        if (file == null) {
            if (current.manual) message("xanatoo is up to date.");
            finish(current);
            return;
        }
        current.file = file;
        current.foregroundAction = () -> requestInstallAccess(current);
        continueInForeground();
    }

    private void requestInstallAccess(Attempt current) {
        try {
            if (Build.VERSION.SDK_INT >= 26
                    && !activity.getPackageManager().canRequestPackageInstalls()) {
                message("Allow xanatoo to install app updates in Android Settings.");
                Intent settings = new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                        Uri.fromParts("package", activity.getPackageName(), null));
                activity.startActivityForResult(settings, ALLOW_INSTALLS);
                current.waitingForSettings = true;
            } else {
                download(current);
            }
        } catch (RuntimeException e) {
            failed(current, "Could not prepare the update installation.", e);
        }
    }

    void activityResult(int request) {
        Attempt current = attempt;
        if (request != ALLOW_INSTALLS || current == null || !current.waitingForSettings) return;
        current.waitingForSettings = false;
        if (Build.VERSION.SDK_INT >= 26 && activity.getPackageManager().canRequestPackageInstalls()) {
            current.foregroundAction = () -> download(current);
            continueInForeground();
        } else {
            message("Android did not allow xanatoo to install updates.");
            finish(current);
        }
    }

    private void download(Attempt current) {
        message("Downloading the xanatoo update…");
        new Thread(() -> {
            int id = -1;
            try {
                if (current.cancelled) return;
                PackageInstaller installer = installer();
                PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(
                        PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                params.setAppPackageName(activity.getPackageName());
                id = installer.createSession(params);
                stage(current, installer, id);
                int stagedId = id;
                activity.runOnUiThread(() -> staged(current, stagedId));
            } catch (Exception e) {
                if (id >= 0) abandon(id);
                activity.runOnUiThread(() -> failed(current, "Could not download the update.", e));
            }
        }, "xanatoo-update-download").start();
    }

    private static void stage(Attempt current, PackageInstaller installer, int id) throws IOException {
        HttpURLConnection connection = open(DOWNLOADS + current.file);
        try (InputStream input = response(connection);
             PackageInstaller.Session session = installer.openSession(id)) {
            long length = connection.getContentLength();
            try (OutputStream output = session.openWrite("base.apk", 0, length)) {
                byte[] buffer = new byte[65536];
                long received = 0;
                int count;
                while (!current.cancelled && (count = input.read(buffer)) != -1) {
                    output.write(buffer, 0, count);
                    received += count;
                }
                if (current.cancelled || received == 0 || (length >= 0 && received != length)) {
                    throw new IOException("Incomplete APK download");
                }
                session.fsync(output);
            }
        } finally {
            connection.disconnect();
        }
    }

    private void staged(Attempt current, int id) {
        if (attempt != current) {
            abandon(id);
            return;
        }
        current.sessionId = id;
        current.foregroundAction = () -> commit(current);
        continueInForeground();
    }

    private void commit(Attempt current) {
        try (PackageInstaller.Session session = installer().openSession(current.sessionId)) {
            // Scope the mutable callback to this app. The per-session action
            // also keeps the dynamic receiver private on pre-API 33 devices.
            String action = activity.getPackageName() + ".UPDATE." + UUID.randomUUID();
            BroadcastReceiver receiver = new BroadcastReceiver() {
                @Override public void onReceive(Context context, Intent intent) {
                    installStatus(current, intent);
                }
            };
            IntentFilter filter = new IntentFilter(action);
            if (Build.VERSION.SDK_INT >= 33) {
                activity.registerReceiver(receiver, filter, Context.RECEIVER_NOT_EXPORTED);
            } else {
                activity.registerReceiver(receiver, filter);
            }
            current.receiver = receiver;
            Intent callback = new Intent(action).setPackage(activity.getPackageName());
            int flags = Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0;
            current.callback = PendingIntent.getBroadcast(activity, 0, callback, flags);
            session.commit(current.callback.getIntentSender());
        } catch (Exception e) {
            failed(current, "Could not start Android's installer.", e);
        }
    }

    private void installStatus(Attempt current, Intent result) {
        if (attempt != current) return;
        int status = result.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent confirmation = result.getParcelableExtra(Intent.EXTRA_INTENT);
            current.foregroundAction = () -> {
                try {
                    activity.startActivity(confirmation);
                } catch (RuntimeException e) {
                    failed(current, "Could not open Android's installer.", e);
                }
            };
            continueInForeground();
            return;
        }
        current.sessionId = -1;
        if (status == PackageInstaller.STATUS_FAILURE_ABORTED) {
            message("Update installation cancelled.");
        } else if (status != PackageInstaller.STATUS_SUCCESS) {
            String detail = result.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE);
            Log.w("xanatoo", "Android rejected the update: " + detail);
            message("Android could not install the update.");
        }
        finish(current);
    }

    private void continueInForeground() {
        if (!resumed || activity.isFinishing() || attempt == null) return;
        Runnable action = attempt.foregroundAction;
        attempt.foregroundAction = null;
        if (action != null) action.run();
    }

    private void failed(Attempt current, String text, Exception error) {
        if (attempt != current) return;
        Log.w("xanatoo", text, error);
        if (current.manual || current.file != null) message(text);
        finish(current);
    }

    private void finish(Attempt current) {
        attempt = null;
        current.cancelled = true;
        if (current.callback != null) current.callback.cancel();
        if (current.receiver != null) activity.unregisterReceiver(current.receiver);
        if (current.sessionId >= 0) abandon(current.sessionId);
    }

    private PackageInstaller installer() {
        return activity.getPackageManager().getPackageInstaller();
    }

    private void abandon(int id) {
        try {
            installer().abandonSession(id);
        } catch (RuntimeException e) {
            Log.w("xanatoo", "Could not discard the update session", e);
        }
    }

    private void message(String text) {
        Toast.makeText(activity, text, Toast.LENGTH_LONG).show();
    }

    private static HttpURLConnection open(String address) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(address).openConnection();
        connection.setConnectTimeout(10000);
        connection.setReadTimeout(10000);
        connection.setUseCaches(false);
        connection.setInstanceFollowRedirects(false);
        connection.setRequestProperty("Cache-Control", "no-cache");
        return connection;
    }

    private static InputStream response(HttpURLConnection connection) throws IOException {
        int status = connection.getResponseCode();
        if (status != HttpURLConnection.HTTP_OK) throw new IOException("HTTP " + status);
        return connection.getInputStream();
    }
}
