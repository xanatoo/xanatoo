// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.content.Intent;
import android.os.Build;
import android.util.Log;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.inputmethod.InputMethodManager;
import org.libsdl.app.SDLActivity;

public class XanatooActivity extends SDLActivity {
    private final AndroidUpdater updater = new AndroidUpdater(this);

    private AndroidSpeech speech;

    private synchronized AndroidSpeech speechEngine() {
        if (isDestroyed()) return null;
        if (speech == null) speech = new AndroidSpeech(this);
        return speech;
    }

    public byte[] synthesizeSpeech(long sequence, byte[] text, byte[] voice, int rate) {
        AndroidSpeech systemSpeech = speechEngine();
        return systemSpeech == null ? null : systemSpeech.synthesize(sequence, text, voice, rate);
    }

    public byte[][] listSpeechVoices() {
        AndroidSpeech systemSpeech = speechEngine();
        return systemSpeech == null ? null : systemSpeech.listVoices();
    }

    private boolean mediaActive;
    private boolean mediaServiceRequested;

    public synchronized void setMediaActive(boolean active) {
        mediaActive = active;
        syncMediaService();
    }

    @Override public void onResume() {
        super.onResume();
        updater.resume();
        synchronized (this) {
            // A playback request can race Android moving this activity out
            // of the foreground. Retry if the system denied the start.
            syncMediaService();
        }
    }

    private void syncMediaService() {
        if (mediaActive == mediaServiceRequested) return;
        Intent service = new Intent(this, MediaPlaybackService.class);
        if (mediaActive) {
            try {
                if (Build.VERSION.SDK_INT >= 26) startForegroundService(service);
                else startService(service);
            } catch (IllegalStateException e) {
                Log.w("xanatoo", "Android deferred the media playback service", e);
                return;
            }
        } else {
            stopService(service);
        }
        mediaServiceRequested = mediaActive;
    }

    // An input connection can still accept text while the keyboard is hidden.
    // Reuse SDL's editor so composition and text events keep their normal path.
    public void retrySoftKeyboard() {
        runOnUiThread(() -> {
            View editor = mTextEdit;
            if (editor == null || !editor.hasWindowFocus()
                    || !editor.isShown() || editor.getLayoutParams().height == 0) return;
            if (Build.VERSION.SDK_INT >= 30) {
                WindowInsets insets = editor.getRootWindowInsets();
                if (insets != null && insets.isVisible(WindowInsets.Type.ime())) return;
            }
            if (!editor.requestFocus()) return;
            if (Build.VERSION.SDK_INT >= 30) {
                WindowInsetsController controller = editor.getWindowInsetsController();
                if (controller != null) {
                    controller.show(WindowInsets.Type.ime());
                    return;
                }
            }
            InputMethodManager imm = (InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
            imm.showSoftInput(editor, 0);
        });
    }

    @Override public void onPause() {
        updater.pause();
        super.onPause();
    }

    @Override public void onDestroy() {
        synchronized (this) {
            if (speech != null) speech.close();
        }
        updater.destroy();
        super.onDestroy();
    }

    @Override public void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        updater.activityResult(request);
    }

    @Override public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
        AndroidDownloads.onPermissionResult(request, results);
        super.onRequestPermissionsResult(request, permissions, results);
    }

    public String downloadStorageAccess() {
        return AndroidDownloads.storageAccess(this);
    }

    public void requestDownloadStorage() {
        runOnUiThread(() -> AndroidDownloads.requestStorage(this));
    }

    public String publishDownload(byte[] src, byte[] name, byte[] mime, byte[] url) {
        return AndroidDownloads.publish(this, src, name, mime, url);
    }

    public void showDownloadProgress(byte[] name, byte[] detail, int perMille) {
        AndroidDownloads.showProgress(this, name, detail, perMille);
    }

    public void hideDownloadProgress() {
        AndroidDownloads.hideProgress(this);
    }

    public void setAutoUpdates(boolean enabled) {
        runOnUiThread(() -> updater.setAutomatic(enabled));
    }

    public void checkForUpdate() {
        runOnUiThread(updater::checkNow);
    }
}
