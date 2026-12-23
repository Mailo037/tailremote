package com.tailremote.viewer;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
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
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class MainActivity extends Activity {
    private static final String PREFS_NAME = "tailremote_viewer";
    private static final String KEY_HOSTS = "hosts";
    private static final String KEY_SETTINGS = "settings";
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
                        StringBuilder body = new StringBuilder();
                        try (BufferedReader br = new BufferedReader(
                                new InputStreamReader(conn.getInputStream(), StandardCharsets.UTF_8))) {
                            String line;
                            while ((line = br.readLine()) != null && body.length() < 16384) {
                                body.append(line);
                            }
                        }
                        JSONObject doc = new JSONObject(body.toString());
                        out.put("online", true);
                        out.put("name", doc.optString("name", ""));
                        out.put("platform", doc.optString("platform", ""));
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
    }
}
