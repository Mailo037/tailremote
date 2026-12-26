package com.tailremote.viewer;

/** Picks the picture size that the viewer can decode. */
final class StreamSize {
    // H.264 level (last two hex digits of the profile), blocks of 16x16 per picture, blocks per second,
    // longest side. The same numbers as in linux/src/host/tr_capture_fit.h.
    private static final int[][] LEVELS = {
            {0x1e, 1620, 40500, 1808},
            {0x1f, 3600, 108000, 2704},
            {0x20, 5120, 216000, 3232},
            {0x28, 8192, 245760, 4096},
            {0x29, 8192, 245760, 4096},
            {0x2a, 8704, 522240, 4096},
            {0x32, 22080, 589824, 4096},
            {0x33, 36864, 983040, 4096},
            {0x34, 36864, 2073600, 4096},
    };
    private static final int[] UNKNOWN_LEVEL = LEVELS[6];
    // Many phone encoders refuse sides that are not a multiple of 8.
    private static final int STEP = 8;
    private static final int SHORTEST = 64;

    final int width;
    final int height;

    private StreamSize(int width, int height) {
        this.width = width;
        this.height = height;
    }

    /** Keeps the shape of the screen. A maximum of 0 means that the viewer did not name one. */
    static StreamSize fit(int width, int height, int fps, String profile, int maxWidth, int maxHeight) {
        int[] level = levelOf(profile);
        double scale = 1;
        if (maxWidth > 0) scale = Math.min(scale, (double) maxWidth / width);
        if (maxHeight > 0) scale = Math.min(scale, (double) maxHeight / height);
        while (true) {
            StreamSize size = scaled(width, height, scale);
            boolean smallest = size.width <= SHORTEST && size.height <= SHORTEST;
            if (smallest || size.fits(level, fps)) return size;
            scale *= 0.98;
        }
    }

    static StreamSize scaled(int width, int height, double scale) {
        return new StreamSize(side(width * scale), side(height * scale));
    }

    private static int side(double length) {
        return Math.max(SHORTEST, (int) (length / STEP) * STEP);
    }

    private boolean fits(int[] level, int fps) {
        long blocks = (long) ((width + 15) / 16) * ((height + 15) / 16);
        return blocks <= level[1] && blocks * fps <= level[2] && Math.max(width, height) <= level[3];
    }

    private static int[] levelOf(String profile) {
        if (profile == null || !profile.matches("[0-9a-fA-F]{6}")) return UNKNOWN_LEVEL;
        int wanted = Integer.parseInt(profile.substring(4), 16);
        int[] best = LEVELS[0];
        for (int[] level : LEVELS) {
            if (level[0] <= wanted) best = level;
        }
        return best;
    }
}
