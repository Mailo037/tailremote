package com.tailremote.viewer;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.net.http.SslError;
import android.os.Build;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.webkit.CookieManager;
import android.webkit.JavascriptInterface;
import android.webkit.PermissionRequest;
import android.webkit.SslErrorHandler;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Toast;

import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.Inet4Address;
import java.net.Inet6Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.Enumeration;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class MainActivity extends Activity {
    private static final String PREFS_NAME = "tailremote_viewer";
    private static final String KEY_HOSTS = "hosts";
    private static final String KEY_SETTINGS = "settings";
    private static final String KEY_VIEWER_KEY = "viewer_key";
    private static final String TAILSCALE_PKG = "com.tailscale.ipn";
    private static final String LAUNCHER_HOST = "appassets.tailremote.local";
    private static final String LAUNCHER_URL = "https://" + LAUNCHER_HOST + "/launcher.html";
    private static final int REQ_FILE_CHOOSER = 1001;

    private WebView webView;
    private SharedPreferences prefs;
    private ExecutorService pingPool;
    private ValueCallback<Uri[]> fileUploadCallback;

    private volatile boolean onLauncher = true;
    private String activeHostOrigin = "";
    private String pendingExternalUrl = null;
    private long lastBackPressAt = 0L;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        pingPool = Executors.newCachedThreadPool();

        getWindow().setStatusBarColor(Color.parseColor("#0E0E0F"));
        getWindow().setNavigationBarColor(Color.parseColor("#0E0E0F"));

        webView = new WebView(this);
        webView.setBackgroundColor(Color.parseColor("#0E0E0F"));
        setContentView(webView);

        configureWebView();
        pendingExternalUrl = extractIncomingUrl(getIntent());
        loadLauncher(false, null);
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        String url = extractIncomingUrl(intent);
        if (url != null) {
            pendingExternalUrl = url;
            if (onLauncher) {
                deliverExternalUrl();
            } else {
                loadLauncher(true, null);
            }
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (onLauncher && webView != null) {
            String tsJson = probeTailscaleStatusJson();
            webView.evaluateJavascript(
                    "window.__onTailscaleStatus && window.__onTailscaleStatus(" + JSONObject.quote(tsJson) + ");",
                    null);
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        CookieManager.getInstance().flush();
    }

    @Override
    protected void onDestroy() {
        if (pingPool != null) pingPool.shutdownNow();
        if (webView != null) {
            webView.destroy();
            webView = null;
        }
        super.onDestroy();
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        if (onLauncher) {
            super.onBackPressed();
            return;
        }
        long now = SystemClock.elapsedRealtime();
        if (now - lastBackPressAt < 2200L) {
            lastBackPressAt = 0L;
            loadLauncher(true, null);
            return;
        }
        lastBackPressAt = now;
        boolean de = Locale.getDefault().getLanguage().startsWith("de");
        String msg = de ? "Erneut Zurück für Host-Liste" : "Press Back again for hosts";
        Toast.makeText(this, msg, Toast.LENGTH_SHORT).show();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQ_FILE_CHOOSER || fileUploadCallback == null) return;
        Uri[] results = null;
        if (resultCode == RESULT_OK && data != null) {
            ClipData clip = data.getClipData();
            if (clip != null && clip.getItemCount() > 0) {
                List<Uri> list = new ArrayList<>();
                for (int i = 0; i < clip.getItemCount(); i++) {
                    Uri u = clip.getItemAt(i).getUri();
                    if (u != null) list.add(u);
                }
                results = list.toArray(new Uri[0]);
            } else if (data.getData() != null) {
                results = new Uri[] { data.getData() };
            }
        }
        fileUploadCallback.onReceiveValue(results);
        fileUploadCallback = null;
    }

    private void configureWebView() {
        WebSettings ws = webView.getSettings();
        ws.setJavaScriptEnabled(true);
        ws.setDomStorageEnabled(true);
        ws.setDatabaseEnabled(true);
        ws.setMediaPlaybackRequiresUserGesture(false);
        ws.setAllowFileAccess(false);
        ws.setAllowContentAccess(true);
        ws.setSupportZoom(false);
        ws.setBuiltInZoomControls(false);
        ws.setDisplayZoomControls(false);
        ws.setUseWideViewPort(true);
        ws.setLoadWithOverviewMode(true);
        ws.setMixedContentMode(WebSettings.MIXED_CONTENT_COMPATIBILITY_MODE);

        CookieManager cookies = CookieManager.getInstance();
        cookies.setAcceptCookie(true);
        cookies.setAcceptThirdPartyCookies(webView, true);

        webView.addJavascriptInterface(new NativeBridge(), "TailRemoteNative");

        webView.setWebChromeClient(new WebChromeClient() {
            @Override
            public void onPermissionRequest(PermissionRequest request) {
                runOnUiThread(() -> {
                    List<String> allowed = new ArrayList<>();
                    for (String res : request.getResources()) {
                        if (PermissionRequest.RESOURCE_PROTECTED_MEDIA_ID.equals(res)
                                || PermissionRequest.RESOURCE_AUDIO_CAPTURE.equals(res)) {
                            allowed.add(res);
                        }
                    }
                    if (!allowed.isEmpty()) {
                        request.grant(allowed.toArray(new String[0]));
                    } else {
                        request.deny();
                    }
                });
            }

            @Override
            public boolean onShowFileChooser(
                    WebView view,
                    ValueCallback<Uri[]> callback,
                    FileChooserParams params) {
                if (fileUploadCallback != null) {
                    fileUploadCallback.onReceiveValue(null);
                }
                fileUploadCallback = callback;
                Intent intent = new Intent(Intent.ACTION_GET_CONTENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                String mime = "*/*";
                if (params != null && params.getAcceptTypes() != null && params.getAcceptTypes().length > 0) {
                    String first = params.getAcceptTypes()[0];
                    if (first != null && !first.trim().isEmpty()) {
                        mime = first.trim();
                    }
                }
                intent.setType(mime);
                boolean allowMultiple = params == null || params.getMode() == FileChooserParams.MODE_OPEN_MULTIPLE;
                intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, allowMultiple);
                try {
                    startActivityForResult(intent, REQ_FILE_CHOOSER);
                    return true;
                } catch (Exception e) {
                    fileUploadCallback = null;
                    return false;
                }
            }
        });

        webView.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
                Uri uri = request.getUrl();
                if (uri != null && LAUNCHER_HOST.equalsIgnoreCase(uri.getHost())) {
                    return serveAsset(uri.getPath());
                }
                return super.shouldInterceptRequest(view, request);
            }

            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                Uri uri = request.getUrl();
                if (uri == null) return false;
                String scheme = uri.getScheme();
                if (!"http".equalsIgnoreCase(scheme) && !"https".equalsIgnoreCase(scheme)) {
                    openExternal(uri);
                    return true;
                }
                if (LAUNCHER_HOST.equalsIgnoreCase(uri.getHost())) {
                    return false;
                }
                String origin = originOf(uri);
                if (!activeHostOrigin.isEmpty() && origin.equalsIgnoreCase(activeHostOrigin)) {
                    return false;
                }
                openExternal(uri);
                return true;
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                super.onPageFinished(view, url);
                if (url != null && url.startsWith("https://" + LAUNCHER_HOST + "/")) {
                    onLauncher = true;
                    deliverExternalUrl();
                }
            }

            @Override
            public void onReceivedError(WebView view, WebResourceRequest request, WebResourceError error) {
                super.onReceivedError(view, request, error);
                if (request != null && request.isForMainFrame() && !onLauncher) {
                    String failedUrl = request.getUrl() != null ? request.getUrl().toString() : activeHostOrigin;
                    runOnUiThread(() -> loadLauncher(true, failedUrl));
                }
            }

            @Override
            public void onReceivedSslError(WebView view, SslErrorHandler handler, SslError error) {
                if (isFinishing() || isDestroyed()) {
                    handler.cancel();
                    return;
                }
                String host = activeHostOrigin;
                try {
                    Uri u = Uri.parse(error.getUrl());
                    if (u.getHost() != null) host = u.getHost();
                } catch (Exception ignored) {}
                boolean de = Locale.getDefault().getLanguage().startsWith("de");
                new AlertDialog.Builder(MainActivity.this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                        .setTitle(de ? "Zertifikat nicht vertrauenswürdig" : "Untrusted certificate")
                        .setMessage(de
                                ? "Das Zertifikat von " + host + " konnte nicht geprüft werden. Trotzdem verbinden?"
                                : "Could not verify the certificate for " + host + ". Connect anyway?")
                        .setPositiveButton(de ? "Verbinden" : "Connect", (d, w) -> handler.proceed())
                        .setNegativeButton(de ? "Abbrechen" : "Cancel", (d, w) -> {
                            handler.cancel();
                            loadLauncher(true, activeHostOrigin);
                        })
                        .setOnCancelListener(d -> {
                            handler.cancel();
                            loadLauncher(true, activeHostOrigin);
                        })
                        .show();
            }
        });
    }

    private WebResourceResponse serveAsset(String rawPath) {
        String name = rawPath == null ? "launcher.html" : rawPath.replaceFirst("^/+", "");
        if (name.isEmpty()) name = "launcher.html";
        if (name.contains("..") || name.contains("/")) {
            return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", null, null);
        }
        String mime;
        if (name.endsWith(".html")) mime = "text/html";
        else if (name.endsWith(".css")) mime = "text/css";
        else if (name.endsWith(".js")) mime = "text/javascript";
        else if (name.endsWith(".svg")) mime = "image/svg+xml";
        else return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", null, null);
        try {
            InputStream stream = getAssets().open(name);
            return new WebResourceResponse(mime, "utf-8", stream);
        } catch (Exception e) {
            return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", null, null);
        }
    }

    private void loadLauncher(boolean manual, String failedUrl) {
        onLauncher = true;
        activeHostOrigin = "";
        setRemoteMode(false);
        StringBuilder target = new StringBuilder(LAUNCHER_URL);
        List<String> params = new ArrayList<>();
        if (manual) params.add("manual=1");
        if (failedUrl != null && !failedUrl.isEmpty()) {
            try {
                params.add("failed=" + URLEncoder.encode(failedUrl, "UTF-8"));
            } catch (Exception ignored) {}
        }
        if (!params.isEmpty()) {
            target.append('?');
            for (int i = 0; i < params.size(); i++) {
                if (i > 0) target.append('&');
                target.append(params.get(i));
            }
        }
        webView.stopLoading();
        webView.loadUrl(target.toString());
    }

    private void connectHostInternal(String rawUrl) {
        if (rawUrl == null) return;
        Uri uri = Uri.parse(rawUrl.trim());
        String scheme = uri.getScheme();
        if (!"http".equalsIgnoreCase(scheme) && !"https".equalsIgnoreCase(scheme)) return;
        if (uri.getHost() == null || uri.getHost().isEmpty()) return;
        onLauncher = false;
        activeHostOrigin = originOf(uri);
        setRemoteMode(true);
        webView.loadUrl(rawUrl.trim());
    }

    private void setRemoteMode(boolean remote) {
        if (remote) {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        } else {
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                if (remote) {
                    controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                    controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                } else {
                    controller.show(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                }
            }
        } else {
            @SuppressWarnings("deprecation")
            int flags = remote
                    ? (View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION)
                    : View.SYSTEM_UI_FLAG_VISIBLE;
            getWindow().getDecorView().setSystemUiVisibility(flags);
        }
    }

    private void deliverExternalUrl() {
        if (pendingExternalUrl == null || webView == null || !onLauncher) return;
        String url = pendingExternalUrl;
        pendingExternalUrl = null;
        String quoted = JSONObject.quote(url);
        webView.evaluateJavascript("window.__onExternalUrl && window.__onExternalUrl(" + quoted + ");", null);
    }

    private String extractIncomingUrl(Intent intent) {
        if (intent == null) return null;
        String action = intent.getAction();
        if (Intent.ACTION_VIEW.equals(action) && intent.getData() != null) {
            Uri data = intent.getData();
            if ("tailremote".equalsIgnoreCase(data.getScheme())) {
                String q = data.getQueryParameter("url");
                if (q != null && !q.trim().isEmpty()) return q.trim();
            }
        } else if (Intent.ACTION_SEND.equals(action)) {
            String text = intent.getStringExtra(Intent.EXTRA_TEXT);
            if (text != null) {
                for (String token : text.trim().split("\\s+")) {
                    if (token.startsWith("http://") || token.startsWith("https://")) {
                        return token;
                    }
                }
            }
        }
        return null;
    }

    private static String originOf(Uri uri) {
        String scheme = uri.getScheme() != null ? uri.getScheme().toLowerCase(Locale.US) : "";
        String host = uri.getHost() != null ? uri.getHost().toLowerCase(Locale.US) : "";
        int port = uri.getPort();
        return port > 0 ? scheme + "://" + host + ":" + port : scheme + "://" + host;
    }

    private String getOrCreateViewerKey() {
        String existing = prefs.getString(KEY_VIEWER_KEY, "");
        if (existing != null && existing.length() == 32 && existing.matches("[0-9a-f]{32}")) {
            return existing;
        }
        byte[] raw = new byte[16];
        new SecureRandom().nextBytes(raw);
        StringBuilder sb = new StringBuilder(32);
        for (byte b : raw) {
            sb.append(String.format(Locale.US, "%02x", b & 0xff));
        }
        String key = sb.toString();
        prefs.edit().putString(KEY_VIEWER_KEY, key).apply();
        return key;
    }

    private boolean isTailscaleInstalled() {
        try {
            PackageManager pm = getPackageManager();
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                pm.getPackageInfo(TAILSCALE_PKG, PackageManager.PackageInfoFlags.of(0));
            } else {
                @SuppressWarnings("deprecation")
                Object ignored = pm.getPackageInfo(TAILSCALE_PKG, 0);
            }
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    private String findTailscaleIp() {
        try {
            Enumeration<NetworkInterface> ifaces = NetworkInterface.getNetworkInterfaces();
            if (ifaces == null) return "";
            String v6Fallback = "";
            while (ifaces.hasMoreElements()) {
                NetworkInterface nif = ifaces.nextElement();
                if (!nif.isUp() || nif.isLoopback()) continue;
                Enumeration<InetAddress> addrs = nif.getInetAddresses();
                while (addrs.hasMoreElements()) {
                    InetAddress addr = addrs.nextElement();
                    if (addr instanceof Inet4Address) {
                        byte[] b = addr.getAddress();
                        int b0 = b[0] & 0xff;
                        int b1 = b[1] & 0xff;
                        // Tailscale CGNAT range: 100.64.0.0/10
                        if (b0 == 100 && (b1 & 0xC0) == 64) {
                            return addr.getHostAddress();
                        }
                    } else if (addr instanceof Inet6Address && v6Fallback.isEmpty()) {
                        byte[] b = addr.getAddress();
                        // Tailscale ULA range: fd7a:115c:a1e0::/48
                        if ((b[0] & 0xff) == 0xfd && (b[1] & 0xff) == 0x7a
                                && (b[2] & 0xff) == 0x11 && (b[3] & 0xff) == 0x5c
                                && (b[4] & 0xff) == 0xa1 && (b[5] & 0xff) == 0xe0) {
                            String host = addr.getHostAddress();
                            int pct = host.indexOf('%');
                            v6Fallback = pct > 0 ? host.substring(0, pct) : host;
                        }
                    }
                }
            }
            return v6Fallback;
        } catch (Exception e) {
            return "";
        }
    }

    private boolean isAnyVpnActive() {
        try {
            ConnectivityManager cm = (ConnectivityManager) getSystemService(Context.CONNECTIVITY_SERVICE);
            if (cm == null) return false;
            Network active = cm.getActiveNetwork();
            if (active != null) {
                NetworkCapabilities caps = cm.getNetworkCapabilities(active);
                if (caps != null && caps.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) {
                    return true;
                }
            }
            for (Network n : cm.getAllNetworks()) {
                NetworkCapabilities caps = cm.getNetworkCapabilities(n);
                if (caps != null && caps.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) {
                    return true;
                }
            }
        } catch (Exception ignored) {}
        return false;
    }

    private String probeTailscaleStatusJson() {
        JSONObject out = new JSONObject();
        try {
            boolean installed = isTailscaleInstalled();
            String tsIp = findTailscaleIp();
            boolean vpnActive = isAnyVpnActive();
            String state;
            if (!tsIp.isEmpty() || (installed && vpnActive)) {
                state = "on";
            } else if (installed) {
                state = "off";
            } else {
                state = "missing";
            }
            out.put("state", state);
            out.put("installed", installed);
            out.put("ip", tsIp);
        } catch (Exception ignored) {}
        return out.toString();
    }

    private static String readResponseStream(HttpURLConnection conn) {
        try {
            InputStream stream = conn.getResponseCode() >= 400 ? conn.getErrorStream() : conn.getInputStream();
            if (stream == null) return "";
            StringBuilder body = new StringBuilder();
            try (BufferedReader br = new BufferedReader(new InputStreamReader(stream, StandardCharsets.UTF_8))) {
                String line;
                while ((line = br.readLine()) != null && body.length() < 32768) {
                    body.append(line);
                }
            }
            return body.toString();
        } catch (Exception e) {
            return "";
        }
    }

    private String ensureViewerControlAccess(String origin, String viewerKey) {
        try {
            HttpURLConnection conn = (HttpURLConnection) new URL(origin + "/api/access/request").openConnection();
            conn.setConnectTimeout(3000);
            conn.setReadTimeout(3000);
            conn.setInstanceFollowRedirects(false);
            conn.setRequestMethod("POST");
            conn.setRequestProperty("X-TailRemote-Viewer", viewerKey);
            conn.setRequestProperty("Content-Type", "application/json");
            conn.setDoOutput(true);
            try (OutputStream os = conn.getOutputStream()) {
                os.write("{}".getBytes(StandardCharsets.UTF_8));
            }
            int code = conn.getResponseCode();
            String body = readResponseStream(conn);
            conn.disconnect();
            if (code == 404) return "ok"; // Older host without Viewer Access
            if (code == 200 && !body.isEmpty()) {
                JSONObject doc = new JSONObject(body);
                String role = doc.optString("role", "");
                if ("control".equals(role)) return "ok";
                if ("ask".equals(role)) return "approval_required";
                return "access_denied";
            }
            if (code == 401) return "auth_required";
        } catch (Exception ignored) {}
        return "ok";
    }

    private void openExternal(Uri uri) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, uri));
        } catch (Exception ignored) {}
    }

    private final class NativeBridge {
        @JavascriptInterface
        public String getHosts() {
            if (!onLauncher) return "[]";
            return prefs.getString(KEY_HOSTS, "[]");
        }

        @JavascriptInterface
        public void saveHosts(String json) {
            if (!onLauncher || json == null) return;
            prefs.edit().putString(KEY_HOSTS, json).apply();
        }

        @JavascriptInterface
        public String getSettings() {
            if (!onLauncher) return "{}";
            return prefs.getString(KEY_SETTINGS, "{}");
        }

        @JavascriptInterface
        public void saveSettings(String json) {
            if (!onLauncher || json == null) return;
            prefs.edit().putString(KEY_SETTINGS, json).apply();
        }

        @JavascriptInterface
        public void connectHost(String url) {
            if (!onLauncher || url == null) return;
            runOnUiThread(() -> connectHostInternal(url));
        }

        @JavascriptInterface
        public String getTailscaleStatus() {
            if (!onLauncher) return "{\"state\":\"unknown\"}";
            return probeTailscaleStatusJson();
        }

        @JavascriptInterface
        public void openTailscale() {
            if (!onLauncher) return;
            runOnUiThread(() -> {
                try {
                    Intent launch = getPackageManager().getLaunchIntentForPackage(TAILSCALE_PKG);
                    if (launch != null) {
                        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                        startActivity(launch);
                        return;
                    }
                } catch (Exception ignored) {}
                try {
                    startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=" + TAILSCALE_PKG)));
                } catch (Exception e) {
                    openExternal(Uri.parse("https://play.google.com/store/apps/details?id=" + TAILSCALE_PKG));
                }
            });
        }

        @JavascriptInterface
        public void pingHost(String id, String rawUrl) {
            if (!onLauncher || id == null || rawUrl == null) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    Uri parsed = Uri.parse(rawUrl.trim());
                    String statusUrl = originOf(parsed) + "/api/status";
                    HttpURLConnection conn = (HttpURLConnection) new URL(statusUrl).openConnection();
                    conn.setConnectTimeout(2500);
                    conn.setReadTimeout(2500);
                    conn.setInstanceFollowRedirects(false);
                    conn.setRequestMethod("GET");
                    int code = conn.getResponseCode();
                    if (code == 200) {
                        String body = readResponseStream(conn);
                        JSONObject doc = new JSONObject(body);
                        out.put("online", true);
                        out.put("name", doc.optString("name", ""));
                        out.put("platform", doc.optString("platform", ""));
                        JSONObject upd = doc.optJSONObject("update");
                        if (upd != null) {
                            out.put("version", upd.optString("current", ""));
                            out.put("updateState", upd.optString("state", "idle"));
                            out.put("updateAvailable", upd.optString("available", ""));
                            out.put("updateProgress", upd.optDouble("progress", 0.0));
                            out.put("updateNotes", upd.optString("notes", ""));
                            out.put("updateError", upd.optString("error", ""));
                        }
                    } else if (code == 401) {
                        out.put("online", true);
                        out.put("authRequired", true);
                    } else {
                        out.put("online", false);
                    }
                    conn.disconnect();
                } catch (Exception e) {
                    try {
                        out.put("online", false);
                    } catch (Exception ignored) {}
                }
                String payload = out.toString();
                runOnUiThread(() -> {
                    if (!onLauncher || webView == null) return;
                    String js = "window.__onHostPingResult && window.__onHostPingResult("
                            + JSONObject.quote(id) + "," + JSONObject.quote(payload) + ");";
                    webView.evaluateJavascript(js, null);
                });
            });
        }

        @JavascriptInterface
        public void hostUpdateAction(String id, String rawUrl, String action) {
            if (!onLauncher || id == null || rawUrl == null || action == null) return;
            if (!"check".equals(action) && !"install".equals(action)) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("action", action);
                    Uri parsed = Uri.parse(rawUrl.trim());
                    String origin = originOf(parsed);
                    String viewerKey = getOrCreateViewerKey();
                    String access = ensureViewerControlAccess(origin, viewerKey);
                    if (!"ok".equals(access)) {
                        out.put("ok", false);
                        out.put("code", access);
                    } else {
                        String path = "install".equals(action) ? "/api/update/install" : "/api/update/check";
                        HttpURLConnection conn = (HttpURLConnection) new URL(origin + path).openConnection();
                        conn.setConnectTimeout(4000);
                        conn.setReadTimeout(20000);
                        conn.setInstanceFollowRedirects(false);
                        conn.setRequestMethod("POST");
                        conn.setRequestProperty("Content-Type", "application/json");
                        conn.setRequestProperty("X-TailRemote-Viewer", viewerKey);
                        conn.setDoOutput(true);
                        try (OutputStream os = conn.getOutputStream()) {
                            os.write("{\"manual\":true}".getBytes(StandardCharsets.UTF_8));
                        }
                        int code = conn.getResponseCode();
                        String body = readResponseStream(conn);
                        conn.disconnect();
                        out.put("status", code);
                        JSONObject doc = body.isEmpty() ? new JSONObject() : new JSONObject(body);
                        out.put("ok", code >= 200 && code < 300);
                        if (doc.has("error")) out.put("error", doc.optString("error", ""));
                        if (doc.has("code")) out.put("code", doc.optString("code", ""));
                        if (doc.has("updateAvailable")) out.put("updateAvailableFlag", doc.optBoolean("updateAvailable", false));
                        JSONObject upd = doc.optJSONObject("update");
                        if (upd != null) {
                            out.put("version", upd.optString("current", ""));
                            out.put("updateState", upd.optString("state", "idle"));
                            out.put("updateAvailable", upd.optString("available", ""));
                            out.put("updateProgress", upd.optDouble("progress", 0.0));
                            out.put("updateNotes", upd.optString("notes", ""));
                            out.put("updateError", upd.optString("error", ""));
                        }
                    }
                } catch (Exception e) {
                    try {
                        out.put("ok", false);
                        out.put("error", e.getMessage() != null ? e.getMessage() : "Request failed");
                    } catch (Exception ignored) {}
                }
                String payload = out.toString();
                runOnUiThread(() -> {
                    if (!onLauncher || webView == null) return;
                    String js = "window.__onHostUpdateResult && window.__onHostUpdateResult("
                            + JSONObject.quote(id) + "," + JSONObject.quote(payload) + ");";
                    webView.evaluateJavascript(js, null);
                });
            });
        }
    }
}
