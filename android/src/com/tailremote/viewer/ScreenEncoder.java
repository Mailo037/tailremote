package com.tailremote.viewer;

import android.hardware.display.DisplayManager;
import android.hardware.display.VirtualDisplay;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaFormat;
import android.media.projection.MediaProjection;
import android.os.Bundle;
import android.os.Handler;
import android.util.Log;
import android.view.Surface;

import java.io.IOException;
import java.nio.Buffer;
import java.nio.ByteBuffer;

/** Turns the screen into an H.264 stream. All calls and all results are on the handler's thread. */
final class ScreenEncoder {
    interface Sink {
        void onFrame(ByteBuffer data, int offset, int size, long timeUs, boolean keyframe);

        void onEncoderFailed();
    }

    private static final String TAG = "TailRemote";
    private static final String H264 = MediaFormat.MIMETYPE_VIDEO_AVC;
    private static final long REPEAT_STILL_PICTURE_US = 100_000;
    private static final long KEYFRAME_WAIT_MS = 250;
    private static final int KEYFRAME_TRIES = 8;

    private final int density;
    private final Handler handler;
    private final Sink sink;
    private final Runnable redraw = this::redraw;

    // Since Android 14 a permission is good for one virtual display, and only for a few minutes. So it
    // starts right away and stays until the sharing ends. Without a surface it does no work.
    private final VirtualDisplay display;
    private MediaCodec codec;
    private Surface surface;
    private byte[] parameterSets = new byte[0];
    private int keyframeTries;

    ScreenEncoder(MediaProjection projection, int width, int height, int density, Handler handler, Sink sink) {
        this.density = density;
        this.handler = handler;
        this.sink = sink;
        display = projection.createVirtualDisplay("TailRemote", width, height, density,
                DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR, null, null, handler);
        if (display == null) throw new IllegalStateException("no virtual display");
    }

    void start(StreamSize size, int fps, int bitrate, boolean highProfile) throws IOException {
        stop();
        // Half and quarter are for encoders that cannot do the size of the screen.
        IOException last = null;
        for (double scale = 1; scale >= 0.25; scale /= 2) {
            StreamSize next = StreamSize.scaled(size.width, size.height, scale);
            for (boolean high : highProfile ? new boolean[] {true, false} : new boolean[] {false}) {
                try {
                    open(next, fps, bitrate, high);
                    display.resize(next.width, next.height, density);
                    display.setSurface(surface);
                    return;
                } catch (IOException | RuntimeException e) {
                    Log.w(TAG, "encoder refused " + next.width + "x" + next.height + " high=" + high + ": " + e);
                    last = new IOException("no encoder for this screen", e);
                    stop();
                }
            }
        }
        throw last;
    }

    private void open(StreamSize size, int fps, int bitrate, boolean highProfile) throws IOException {
        codec = MediaCodec.createEncoderByType(H264);
        MediaCodecInfo.CodecCapabilities can = codec.getCodecInfo().getCapabilitiesForType(H264);
        MediaFormat format = MediaFormat.createVideoFormat(H264, size.width, size.height);
        format.setInteger(MediaFormat.KEY_COLOR_FORMAT, MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface);
        format.setInteger(MediaFormat.KEY_BIT_RATE, bitrate);
        format.setInteger(MediaFormat.KEY_FRAME_RATE, fps);
        // The same colours as all other hosts, whatever the encoder would choose for this size.
        format.setInteger(MediaFormat.KEY_COLOR_STANDARD, MediaFormat.COLOR_STANDARD_BT709);
        format.setInteger(MediaFormat.KEY_COLOR_TRANSFER, MediaFormat.COLOR_TRANSFER_SDR_VIDEO);
        format.setInteger(MediaFormat.KEY_COLOR_RANGE, MediaFormat.COLOR_RANGE_LIMITED);
        // The viewer asks when it needs a full picture.
        format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 3600);
        format.setLong(MediaFormat.KEY_REPEAT_PREVIOUS_FRAME_AFTER, REPEAT_STILL_PICTURE_US);
        format.setInteger(MediaFormat.KEY_PRIORITY, 0);
        format.setInteger(MediaFormat.KEY_LATENCY, 1);
        // Screens with 120 Hz would otherwise send 120 pictures.
        format.setFloat("max-fps-to-encoder", fps);
        if (can.getEncoderCapabilities().isBitrateModeSupported(
                MediaCodecInfo.EncoderCapabilities.BITRATE_MODE_CBR)) {
            format.setInteger(MediaFormat.KEY_BITRATE_MODE, MediaCodecInfo.EncoderCapabilities.BITRATE_MODE_CBR);
        }
        if (highProfile) {
            int level = highestLevel(can, MediaCodecInfo.CodecProfileLevel.AVCProfileHigh);
            if (level == 0) throw new IOException("no high profile");
            format.setInteger(MediaFormat.KEY_PROFILE, MediaCodecInfo.CodecProfileLevel.AVCProfileHigh);
            format.setInteger(MediaFormat.KEY_LEVEL, level);
            format.setInteger("max-bframes", 0);
        }
        parameterSets = new byte[0];
        codec.setCallback(new Output(), handler);
        codec.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
        surface = codec.createInputSurface();
        codec.start();
    }

    private static int highestLevel(MediaCodecInfo.CodecCapabilities can, int profile) {
        int best = 0;
        for (MediaCodecInfo.CodecProfileLevel entry : can.profileLevels) {
            if (entry.profile == profile) best = Math.max(best, entry.level);
        }
        return best;
    }

    boolean running() {
        return codec != null;
    }

    void setBitrate(int bitsPerSecond) {
        setParameter(MediaCodec.PARAMETER_KEY_VIDEO_BITRATE, bitsPerSecond);
    }

    void requestKeyframe() {
        if (codec == null || keyframeTries > 0) return;
        keyframeTries = 1;
        setParameter(MediaCodec.PARAMETER_KEY_REQUEST_SYNC_FRAME, 0);
        handler.postDelayed(redraw, KEYFRAME_WAIT_MS);
    }

    // While nothing moves on the screen the encoder gets no pictures, so it cannot make a full one either.
    // Connecting the screen again draws it once.
    private void redraw() {
        if (codec == null || keyframeTries == 0) return;
        if (keyframeTries++ > KEYFRAME_TRIES) {
            keyframeTries = 0;
            return;
        }
        display.setSurface(null);
        display.setSurface(surface);
        handler.postDelayed(redraw, KEYFRAME_WAIT_MS);
    }

    private void setParameter(String key, int value) {
        if (codec == null) return;
        Bundle change = new Bundle();
        change.putInt(key, value);
        try {
            codec.setParameters(change);
        } catch (IllegalStateException ignored) {}
    }

    void stop() {
        handler.removeCallbacks(redraw);
        keyframeTries = 0;
        display.setSurface(null);
        MediaCodec old = codec;
        codec = null;
        if (old != null) {
            try {
                old.stop();
            } catch (IllegalStateException ignored) {}
            old.release();
        }
        if (surface != null) surface.release();
        surface = null;
    }

    void release() {
        stop();
        display.release();
    }

    private final class Output extends MediaCodec.Callback {
        @Override
        public void onInputBufferAvailable(MediaCodec from, int index) {}

        @Override
        public void onOutputBufferAvailable(MediaCodec from, int index, MediaCodec.BufferInfo info) {
            if (from != codec) return;
            try {
                ByteBuffer data = from.getOutputBuffer(index);
                if (data != null && info.size > 0) deliver(data, info);
                from.releaseOutputBuffer(index, false);
            } catch (IllegalStateException e) {
                Log.w(TAG, "encoder output", e);
            }
        }

        private void deliver(ByteBuffer data, MediaCodec.BufferInfo info) {
            // As a Buffer, because Android 8 and 9 do not know the newer variants of these methods.
            Buffer range = data;
            range.limit(info.offset + info.size);
            range.position(info.offset);
            if ((info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) != 0) {
                parameterSets = new byte[info.size];
                data.get(parameterSets);
                return;
            }
            boolean keyframe = (info.flags & MediaCodec.BUFFER_FLAG_KEY_FRAME) != 0;
            if (!keyframe) {
                sink.onFrame(data, info.offset, info.size, info.presentationTimeUs, false);
                return;
            }
            keyframeTries = 0;
            handler.removeCallbacks(redraw);
            // A viewer that joins now needs the parameter sets, and the encoder sends them only once.
            int size = parameterSets.length + info.size;
            ByteBuffer whole = ByteBuffer.allocateDirect(size);
            whole.put(parameterSets).put(data);
            sink.onFrame(whole, 0, size, info.presentationTimeUs, true);
        }

        @Override
        public void onError(MediaCodec from, MediaCodec.CodecException e) {
            if (from != codec) return;
            Log.w(TAG, "encoder", e);
            sink.onEncoderFailed();
        }

        @Override
        public void onOutputFormatChanged(MediaCodec from, MediaFormat format) {}
    }
}
