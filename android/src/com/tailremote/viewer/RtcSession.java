package com.tailremote.viewer;

import android.os.Handler;

import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;

/**
 * The video connection to one viewer. The work happens in tailrtc, see android/native/tailremote_jni.c.
 *
 * <p>tailrtc reports events on its own thread. They reach the listener on the handler's thread, and none
 * after {@link #close()}.
 */
final class RtcSession {
    interface Listener {
        void onConnected(RtcSession session);

        void onDisconnected(RtcSession session);

        void onKeyframeWanted(RtcSession session);

        void onTargetBitrate(RtcSession session, int bitsPerSecond);

        void onChannelOpen(RtcSession session, String label);

        void onMessage(RtcSession session, byte[] data);
    }

    static final int MIN_BITRATE = 300_000;

    static {
        System.loadLibrary("tailremote");
    }

    private final Handler handler;
    private final Listener listener;
    private long handle;
    private volatile boolean closed;

    RtcSession(Handler handler, Listener listener, int maxBitrate) {
        this.handler = handler;
        this.listener = listener;
        handle = nativeCreate(maxBitrate, MIN_BITRATE);
        if (handle == 0) throw new IllegalStateException("tailrtc did not start");
    }

    /** Returns the answer to the offer of the browser, or null if there is no common ground. */
    synchronized String answer(String offer, String[] hostAddresses) {
        return handle == 0 ? null : nativeAnswer(handle, offer, hostAddresses);
    }

    /** The agreed H.264 profile and level as six hex digits, for example 42e01f. */
    synchronized String profile() {
        return handle == 0 ? "" : nativeProfile(handle);
    }

    synchronized void sendFrame(ByteBuffer frame, int offset, int size, int rtpTime, boolean keyframe) {
        if (handle != 0) nativeSendFrame(handle, frame, offset, size, rtpTime, keyframe);
    }

    synchronized void send(byte[] message) {
        if (handle != 0) nativeSend(handle, message, true);
    }

    synchronized void sendAudio(byte[] packet, long timeUs) {
        if (handle != 0) nativeSendAudio(handle, packet, (int) Math.max(0, Math.min(0x7fffffffL,
                timeUs * 48L / 1000L)));
    }

    synchronized void setMaxBitrate(int maxBitrate) {
        if (handle != 0) nativeSetBitrateLimits(handle, MIN_BITRATE, maxBitrate);
    }

    void close() {
        closed = true;
        long old;
        synchronized (this) {
            old = handle;
            handle = 0;
        }
        // Waits for the thread of tailrtc, which can wait for this object. So not inside the lock.
        if (old != 0) nativeDestroy(old);
    }

    private void report(Runnable event) {
        handler.post(() -> {
            if (!closed) event.run();
        });
    }

    // Called from native code.

    private void onConnected() {
        report(() -> listener.onConnected(this));
    }

    private void onDisconnected() {
        report(() -> listener.onDisconnected(this));
    }

    private void onKeyframeWanted() {
        report(() -> listener.onKeyframeWanted(this));
    }

    private void onTargetBitrate(int bitsPerSecond) {
        report(() -> listener.onTargetBitrate(this, bitsPerSecond));
    }

    private void onChannelOpen(byte[] label) {
        report(() -> listener.onChannelOpen(this, new String(label, StandardCharsets.UTF_8)));
    }

    private void onMessage(byte[] data) {
        if (data.length == 0) return;
        report(() -> listener.onMessage(this, data));
    }

    private native long nativeCreate(int maxBitrate, int minBitrate);

    private static native void nativeDestroy(long handle);

    private static native String nativeAnswer(long handle, String offer, String[] hostAddresses);

    private static native int nativeSendFrame(
            long handle, ByteBuffer frame, int offset, int size, int rtpTime, boolean keyframe);

    private static native int nativeSend(long handle, byte[] message, boolean binary);

    private static native int nativeSendAudio(long handle, byte[] packet, int rtpTime);

    private static native void nativeSetBitrateLimits(long handle, int minBitrate, int maxBitrate);

    private static native String nativeProfile(long handle);
}
