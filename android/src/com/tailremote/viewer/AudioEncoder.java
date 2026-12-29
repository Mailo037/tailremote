package com.tailremote.viewer;

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaCodec;
import android.media.MediaFormat;
import android.media.projection.MediaProjection;
import android.os.Build;

import java.nio.ByteBuffer;
import java.util.concurrent.atomic.AtomicBoolean;

/** Captures Android playback and hands 20 ms Opus packets to the active WebRTC session. */
final class AudioEncoder {
    interface Sink {
        void onAudio(byte[] packet, long timeUs);
    }

    private static final String OPUS = "audio/opus";
    private static final int RATE = 48_000;
    private static final int CHANNELS = 2;
    private static final int FRAME_BYTES = RATE / 50 * CHANNELS * 2;

    private final MediaProjection projection;
    private final Sink sink;
    private final AtomicBoolean running = new AtomicBoolean();
    private AudioRecord record;
    private MediaCodec codec;
    private Thread thread;

    AudioEncoder(MediaProjection projection, Sink sink) {
        this.projection = projection;
        this.sink = sink;
    }

    static boolean supported() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q;
    }

    synchronized boolean start() {
        if (!supported() || running.get()) return false;
        try {
            android.media.AudioPlaybackCaptureConfiguration capture =
                    new android.media.AudioPlaybackCaptureConfiguration.Builder(projection)
                            .addMatchingUsage(AudioAttributes.USAGE_MEDIA)
                            .addMatchingUsage(AudioAttributes.USAGE_GAME)
                            .addMatchingUsage(AudioAttributes.USAGE_UNKNOWN)
                            .build();
            AudioFormat pcm = new AudioFormat.Builder()
                    .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(RATE)
                    .setChannelMask(AudioFormat.CHANNEL_IN_STEREO)
                    .build();
            int min = AudioRecord.getMinBufferSize(RATE, AudioFormat.CHANNEL_IN_STEREO,
                    AudioFormat.ENCODING_PCM_16BIT);
            record = new AudioRecord.Builder()
                    .setAudioFormat(pcm)
                    .setAudioPlaybackCaptureConfig(capture)
                    .setBufferSizeInBytes(Math.max(min, FRAME_BYTES * 4))
                    .build();
            MediaFormat opus = MediaFormat.createAudioFormat(OPUS, RATE, CHANNELS);
            opus.setInteger(MediaFormat.KEY_BIT_RATE, 128_000);
            opus.setInteger(MediaFormat.KEY_MAX_INPUT_SIZE, FRAME_BYTES * 2);
            codec = MediaCodec.createEncoderByType(OPUS);
            codec.configure(opus, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
            running.set(true);
            record.startRecording();
            codec.start();
            thread = new Thread(this::run, "tailremote-audio");
            thread.start();
            return true;
        } catch (Exception e) {
            stop();
            return false;
        }
    }

    private void run() {
        byte[] pcm = new byte[FRAME_BYTES];
        long startNs = System.nanoTime();
        while (running.get()) {
            int count = record.read(pcm, 0, pcm.length, AudioRecord.READ_BLOCKING);
            if (count <= 0) continue;
            long timeUs = (System.nanoTime() - startNs) / 1_000L;
            try {
                int input = codec.dequeueInputBuffer(10_000);
                if (input >= 0) {
                    ByteBuffer target = codec.getInputBuffer(input);
                    if (target != null) {
                        target.clear();
                        target.put(pcm, 0, count);
                        codec.queueInputBuffer(input, 0, count, timeUs, 0);
                    }
                }
                drain();
            } catch (IllegalStateException e) {
                break;
            }
        }
        drain();
    }

    private void drain() {
        MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        for (int i = 0; i < 8; i++) {
            int output = codec.dequeueOutputBuffer(info, 0);
            if (output < 0) return;
            try {
                ByteBuffer source = codec.getOutputBuffer(output);
                if (source != null && info.size > 0 && (info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) == 0) {
                    byte[] packet = new byte[info.size];
                    source.position(info.offset);
                    source.get(packet);
                    sink.onAudio(packet, info.presentationTimeUs);
                }
            } finally {
                codec.releaseOutputBuffer(output, false);
            }
        }
    }

    synchronized void stop() {
        running.set(false);
        AudioRecord oldRecord = record;
        record = null;
        if (oldRecord != null) {
            try { oldRecord.stop(); } catch (IllegalStateException ignored) {}
            oldRecord.release();
        }
        Thread oldThread = thread;
        thread = null;
        if (oldThread != null && oldThread != Thread.currentThread()) {
            try { oldThread.join(500); } catch (InterruptedException ignored) { Thread.currentThread().interrupt(); }
        }
        MediaCodec oldCodec = codec;
        codec = null;
        if (oldCodec != null) {
            try { oldCodec.stop(); } catch (IllegalStateException ignored) {}
            oldCodec.release();
        }
    }
}
