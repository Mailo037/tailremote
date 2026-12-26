package com.tailremote.viewer;

import android.net.Uri;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.function.Consumer;

/** Requests to TailRemote on a PC. */
final class HostApi {
    static final class Answer {
        final int status;
        final String body;

        Answer(int status, String body) {
            this.status = status;
            this.body = body;
        }
    }

    static final class Raw {
        final int status;
        final byte[] body;

        Raw(int status, byte[] body) {
            this.status = status;
            this.body = body;
        }
    }

    private static final int MAX_BYTES = 2 * 1024 * 1024;

    private HostApi() {}

    static String originOf(Uri uri) {
        String scheme = uri.getScheme() != null ? uri.getScheme().toLowerCase(Locale.US) : "";
        String host = uri.getHost() != null ? uri.getHost().toLowerCase(Locale.US) : "";
        int port = uri.getPort();
        return port > 0 ? scheme + "://" + host + ":" + port : scheme + "://" + host;
    }

    static HttpURLConnection open(String origin, String path, int readTimeoutMs) throws IOException {
        HttpURLConnection conn = (HttpURLConnection) new URL(origin + path).openConnection();
        conn.setConnectTimeout(4000);
        conn.setReadTimeout(readTimeoutMs);
        conn.setInstanceFollowRedirects(false);
        conn.setUseCaches(false);
        return conn;
    }

    static Answer read(HttpURLConnection conn) throws IOException {
        Raw raw = readBytes(conn);
        return new Answer(raw.status, new String(raw.body, StandardCharsets.UTF_8));
    }

    private static Raw readBytes(HttpURLConnection conn) throws IOException {
        int status = conn.getResponseCode();
        InputStream stream = status >= 400 ? conn.getErrorStream() : conn.getInputStream();
        if (stream == null) return new Raw(status, new byte[0]);
        ByteArrayOutputStream body = new ByteArrayOutputStream();
        try (InputStream in = stream) {
            byte[] buf = new byte[16384];
            int n;
            while ((n = in.read(buf)) > 0) {
                body.write(buf, 0, n);
                if (body.size() > MAX_BYTES) throw new IOException("Answer too large");
            }
        }
        return new Raw(status, body.toByteArray());
    }

    static Answer get(String origin, String path, String viewerKey, int readTimeoutMs) throws IOException {
        HttpURLConnection conn = open(origin, path, readTimeoutMs);
        try {
            conn.setRequestProperty("X-TailRemote-Viewer", viewerKey);
            return read(conn);
        } finally {
            conn.disconnect();
        }
    }

    static Answer post(String origin, String path, String json, String viewerKey, int readTimeoutMs)
            throws IOException {
        HttpURLConnection conn = open(origin, path, readTimeoutMs);
        try {
            conn.setRequestProperty("Content-Type", "application/json");
            if (viewerKey != null) conn.setRequestProperty("X-TailRemote-Viewer", viewerKey);
            send(conn, origin, json.getBytes(StandardCharsets.UTF_8));
            return read(conn);
        } finally {
            conn.disconnect();
        }
    }

    /** `opened` receives the connection, so the caller can close it early. */
    static Raw postBytes(String origin, String path, byte[] body, int readTimeoutMs,
                         Consumer<HttpURLConnection> opened) throws IOException {
        HttpURLConnection conn = open(origin, path, readTimeoutMs);
        opened.accept(conn);
        try {
            conn.setRequestProperty("Content-Type", "application/octet-stream");
            send(conn, origin, body);
            return readBytes(conn);
        } finally {
            conn.disconnect();
        }
    }

    private static void send(HttpURLConnection conn, String origin, byte[] body) throws IOException {
        conn.setRequestMethod("POST");
        // The host refuses every change without its own origin.
        conn.setRequestProperty("Origin", origin);
        conn.setDoOutput(true);
        // A fixed length also keeps Android from silently sending the request twice.
        conn.setFixedLengthStreamingMode(body.length);
        try (OutputStream os = conn.getOutputStream()) {
            os.write(body);
        }
    }
}
