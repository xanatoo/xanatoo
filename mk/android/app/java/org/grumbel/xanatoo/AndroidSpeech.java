// SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
package org.grumbel.xanatoo;

import android.content.Context;
import android.os.Bundle;
import android.speech.tts.TextToSpeech;
import android.speech.tts.UtteranceProgressListener;
import android.speech.tts.Voice;
import android.util.Log;

import java.io.DataInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

final class AndroidSpeech {
    private final Context context;
    private final ConcurrentHashMap<String, Request> requests = new ConcurrentHashMap<>();
    private final CountDownLatch initialized = new CountDownLatch(1);
    private TextToSpeech engine;
    private volatile boolean ready;
    private boolean closed;
    private long latest;
    private String activeId;

    private final UtteranceProgressListener listener = new UtteranceProgressListener() {
        @Override public void onStart(String id) {}
        @Override public void onDone(String id) { finish(id, true); }
        @Override public void onError(String id) { finish(id, false); }
    };

    private static final class Request {
        final CountDownLatch done = new CountDownLatch(1);
        volatile boolean success;
    }

    AndroidSpeech(Context context) {
        this.context = context.getApplicationContext();
    }

    private synchronized boolean start() {
        if (closed) return false;
        if (engine != null) return true;
        engine = new TextToSpeech(context, status -> {
            ready = status == TextToSpeech.SUCCESS;
            initialized.countDown();
        });
        return true;
    }

    private void finish(String id, boolean success) {
        Request request = requests.get(id);
        if (request == null) return;
        request.success = success;
        request.done.countDown();
    }

    private synchronized boolean submit(long sequence, String text, File output, String id,
                                        String voiceName, int rate) {
        if (closed || sequence <= latest) return false;
        latest = sequence;
        // A seek can replace an outstanding request. Flush it before
        // submitting the new sentence so rapid seeks do not build a queue.
        if (activeId != null && requests.containsKey(activeId)) {
            engine.stop();
            finish(activeId, false);
        }
        Voice selected = engine.getDefaultVoice();
        if (!voiceName.isEmpty()) {
            selected = null;
            Set<Voice> voices = engine.getVoices();
            if (voices != null) {
                for (Voice voice : voices) {
                    if (voiceName.equals(voice.getName())) {
                        selected = voice;
                        break;
                    }
                }
            }
            if (selected == null) return false;
        }
        if (selected != null && engine.setVoice(selected) != TextToSpeech.SUCCESS) return false;
        if (engine.setSpeechRate(rate / 100.0f) != TextToSpeech.SUCCESS) return false;
        activeId = id;
        return engine.setOnUtteranceProgressListener(listener) == TextToSpeech.SUCCESS
                && engine.synthesizeToFile(text, new Bundle(), output, id) == TextToSpeech.SUCCESS;
    }

    // Called from a native worker. The engine writes into the private cache.
    byte[] synthesize(long sequence, byte[] utf8, byte[] voiceUtf8, int rate) {
        String text = new String(utf8, StandardCharsets.UTF_8);
        String voice = new String(voiceUtf8, StandardCharsets.UTF_8);
        String id = Long.toString(sequence);
        File output = null;
        try {
            if (!start() || !initialized.await(10, TimeUnit.SECONDS) || !ready) return null;
            output = File.createTempFile("speech-", ".wav", context.getCacheDir());
            Request request = new Request();
            requests.put(id, request);
            if (!submit(sequence, text, output, id, voice, rate) || !request.done.await(20, TimeUnit.SECONDS)
                    || !request.success) return null;
            long size = output.length();
            if (size <= 0 || size > 16 * 1024 * 1024) return null;
            byte[] bytes = new byte[(int) size];
            try (DataInputStream stream = new DataInputStream(new FileInputStream(output))) {
                stream.readFully(bytes);
            }
            return bytes;
        } catch (IOException | RuntimeException e) {
            Log.w("xanatoo", "Speech synthesis failed", e);
            return null;
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return null;
        } finally {
            requests.remove(id);
            if (output != null) output.delete();
        }
    }

    byte[][] listVoices() {
        try {
            if (!start() || !initialized.await(10, TimeUnit.SECONDS) || !ready) return null;
            synchronized (this) {
                if (closed) return null;
                Set<Voice> voices = engine.getVoices();
                if (voices == null) return null;
                ArrayList<byte[]> names = new ArrayList<>();
                for (Voice voice : voices)
                    names.add(voice.getName().getBytes(StandardCharsets.UTF_8));
                return names.toArray(new byte[0][]);
            }
        } catch (RuntimeException e) {
            Log.w("xanatoo", "Cannot list speech voices", e);
            return null;
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return null;
        }
    }

    synchronized void close() {
        closed = true;
        if (engine != null) engine.shutdown();
        initialized.countDown();
        for (String id : requests.keySet()) finish(id, false);
    }
}
