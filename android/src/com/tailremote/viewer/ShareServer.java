package com.tailremote.viewer;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.RejectedExecutionException;
import java.util.concurrent.SynchronousQueue;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

/** A small web server for the viewer page and its few requests. One request for each connection. */
final class ShareServer {
    interface Handler {
        Response handle(Request request) throws Exception;
    }

    static final class Request {
        String method;
        String path;
        String query = "";
        final Map<String, String> headers = new HashMap<>();
        String body = "";
        byte[] bytes = new byte[0];
        InetAddress remote;
        InetAddress local;
        int port;

        String header(String name) {
            return headers.getOrDefault(name.toLowerCase(Locale.ROOT), "");
        }

        String cookie(String name) {
            for (String part : header("Cookie").split(";")) {
                String[] pair = part.trim().split("=", 2);
                if (pair.length == 2 && pair[0].equals(name)) return pair[1];
            }
            return "";
        }
    }

    static final class Response {
        final int status;
        final String type;
        final byte[] body;
        final Map<String, String> headers = new LinkedHashMap<>();

        Response(int status, String type, byte[] body) {
            this.status = status;
            this.type = type;
            this.body = body;
            headers.put("Cache-Control", "no-store");
            headers.put("X-Content-Type-Options", "nosniff");
            headers.put("X-Frame-Options", "DENY");
            headers.put("Content-Security-Policy", "frame-ancestors 'none'");
            headers.put("Referrer-Policy", "no-referrer");
        }

        static Response json(int status, String json) {
            return new Response(status, "application/json", json.getBytes(StandardCharsets.UTF_8));
        }

        Response with(String name, String value) {
            headers.put(name, value);
            return this;
        }
    }

    private static final class BadRequest extends IOException {
        final int status;

        BadRequest(int status) {
            this.status = status;
        }
    }

    private static final int MAX_CONNECTIONS = 32;
    private static final int MAX_HEAD = 16 * 1024;
    private static final int MAX_BODY = 16 * 1024 * 1024;
    private static final int READ_TIMEOUT_MS = 10_000;

    private final Handler handler;
    private final ThreadPoolExecutor workers = new ThreadPoolExecutor(
            0, MAX_CONNECTIONS, 15, TimeUnit.SECONDS, new SynchronousQueue<>());
    private ServerSocket socket;

    ShareServer(Handler handler) {
        this.handler = handler;
    }

    /** Takes the first free port from the given one on and returns it. */
    int start(int firstPort, int tries) throws IOException {
        IOException last = null;
        for (int port = firstPort; port < firstPort + tries; port++) {
            ServerSocket next = new ServerSocket();
            try {
                next.setReuseAddress(true);
                next.bind(new InetSocketAddress("0.0.0.0", port));
                socket = next;
                Thread accept = new Thread(() -> acceptAll(next), "share-server");
                accept.setDaemon(true);
                accept.start();
                return next.getLocalPort();
            } catch (IOException e) {
                next.close();
                last = e;
            }
        }
        throw last != null ? last : new IOException("no port");
    }

    void stop() {
        try {
            if (socket != null) socket.close();
        } catch (IOException ignored) {}
        workers.shutdownNow();
    }

    private void acceptAll(ServerSocket server) {
        while (!server.isClosed()) {
            Socket client;
            try {
                client = server.accept();
            } catch (IOException e) {
                if (server.isClosed()) return;
                continue;
            }
            try {
                workers.execute(() -> serve(client));
            } catch (RejectedExecutionException busy) {
                close(client);
            }
        }
    }

    private void serve(Socket client) {
        try {
            client.setSoTimeout(READ_TIMEOUT_MS);
            client.setTcpNoDelay(true);
            Response response;
            boolean head = false;
            try {
                Request request = read(new BufferedInputStream(client.getInputStream()));
                request.remote = client.getInetAddress();
                request.local = client.getLocalAddress();
                request.port = client.getLocalPort();
                head = "HEAD".equals(request.method);
                response = handler.handle(request);
            } catch (BadRequest e) {
                response = Response.json(e.status, "{\"error\":\"Bad request\"}");
            }
            write(client.getOutputStream(), response, head);
            client.shutdownOutput();
        } catch (Exception ignored) {
            // The other side went away or sent garbage.
        } finally {
            close(client);
        }
    }

    static Request read(InputStream in) throws IOException {
        StringBuilder head = new StringBuilder();
        while (head.length() < 4 || !head.substring(head.length() - 4).equals("\r\n\r\n")) {
            int next = in.read();
            if (next < 0) throw new BadRequest(400);
            if (head.length() >= MAX_HEAD) throw new BadRequest(431);
            head.append((char) next);
        }
        String[] lines = head.toString().split("\r\n");
        String[] first = lines[0].split(" ");
        if (first.length != 3 || !first[2].startsWith("HTTP/1.") || !first[1].startsWith("/")) {
            throw new BadRequest(400);
        }
        Request request = new Request();
        request.method = first[0];
        int query = first[1].indexOf('?');
        request.path = query < 0 ? first[1] : first[1].substring(0, query);
        request.query = query < 0 ? "" : first[1].substring(query + 1);
        for (int i = 1; i < lines.length; i++) {
            int colon = lines[i].indexOf(':');
            if (colon <= 0) throw new BadRequest(400);
            String name = lines[i].substring(0, colon).trim().toLowerCase(Locale.ROOT);
            // Two different hosts or lengths are how requests get past checks.
            if (request.headers.put(name, lines[i].substring(colon + 1).trim()) != null
                    && (name.equals("host") || name.equals("content-length"))) throw new BadRequest(400);
        }
        if (!request.header("Transfer-Encoding").isEmpty()) throw new BadRequest(411);
        String length = request.header("Content-Length");
        if (!length.isEmpty()) {
            if (!length.matches("[0-9]{1,9}")) throw new BadRequest(400);
            int size = Integer.parseInt(length);
            if (size > MAX_BODY) throw new BadRequest(413);
            byte[] body = new byte[size];
            int done = 0;
            while (done < size) {
                int count = in.read(body, done, size - done);
                if (count < 0) throw new BadRequest(400);
                done += count;
            }
            request.bytes = body;
            request.body = new String(body, StandardCharsets.UTF_8);
        }
        return request;
    }

    static void write(OutputStream raw, Response response, boolean head) throws IOException {
        StringBuilder text = new StringBuilder("HTTP/1.1 ").append(response.status).append(" \r\n")
                .append("Content-Type: ").append(response.type).append("\r\n")
                .append("Content-Length: ").append(response.body.length).append("\r\n")
                .append("Connection: close\r\n");
        for (Map.Entry<String, String> header : response.headers.entrySet()) {
            text.append(header.getKey()).append(": ").append(header.getValue()).append("\r\n");
        }
        OutputStream out = new BufferedOutputStream(raw);
        out.write(text.append("\r\n").toString().getBytes(StandardCharsets.ISO_8859_1));
        if (!head) out.write(response.body);
        out.flush();
    }

    private static void close(Socket client) {
        try {
            client.close();
        } catch (IOException ignored) {}
    }
}
