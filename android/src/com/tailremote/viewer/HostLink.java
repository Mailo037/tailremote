package com.tailremote.viewer;

import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import android.util.AtomicFile;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.math.BigInteger;
import java.net.HttpURLConnection;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.KeyFactory;
import java.security.KeyPair;
import java.security.KeyPairGenerator;
import java.security.MessageDigest;
import java.security.PrivateKey;
import java.security.PublicKey;
import java.security.interfaces.ECPublicKey;
import java.security.spec.ECFieldFp;
import java.security.spec.ECGenParameterSpec;
import java.security.spec.ECParameterSpec;
import java.security.spec.ECPoint;
import java.security.spec.ECPublicKeySpec;
import java.security.spec.PKCS8EncodedKeySpec;
import java.security.spec.X509EncodedKeySpec;
import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;
import java.util.function.Consumer;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import javax.crypto.Cipher;
import javax.crypto.KeyAgreement;
import javax.crypto.Mac;
import javax.crypto.spec.GCMParameterSpec;
import javax.crypto.spec.SecretKeySpec;

/**
 * Encrypted requests to a Windows PC in the local network, without Tailscale.
 *
 * windows/host/HostLink.h describes the protocol. The QR code of the PC has its address, the passcode
 * and the fingerprint of its key, so no other device in the network can pretend to be the PC.
 */
final class HostLink {
    private static final Pattern PATH = Pattern.compile("/T/([0-9A-Z]{4,32})\\.([0-9A-HJKMNP-TV-Z]{32})");
    private static final String ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    private static final String CURVE = "secp256r1";
    private static final int POINT = 64;
    private static final int SESSION_ID = 16;
    private static final int TAG = 16;

    private static final Map<String, Session> SESSIONS = new HashMap<>();
    private static KeyPair phoneKey;

    private static final class Session {
        byte[] id;
        SecretKeySpec fromPhone;
        SecretKeySpec fromHost;
        private long number;

        synchronized long next() {
            return ++number;
        }
    }

    final String origin;
    private final String token;
    private final String fingerprint;

    private HostLink(String origin, String token, String fingerprint) {
        this.origin = origin;
        this.token = token;
        this.fingerprint = fingerprint;
    }

    /** Null when the address did not come from the QR code of a PC with this feature. */
    static HostLink of(String url) {
        Uri uri = Uri.parse(url.trim());
        Matcher match = PATH.matcher(uri.getPath() != null ? uri.getPath() : "");
        if (!"http".equalsIgnoreCase(uri.getScheme()) || !match.matches()) return null;
        return new HostLink(HostApi.originOf(uri), match.group(1), match.group(2));
    }

    @Override
    public boolean equals(Object other) {
        return other instanceof HostLink && origin.equals(((HostLink) other).origin)
                && token.equals(((HostLink) other).token) && fingerprint.equals(((HostLink) other).fingerprint);
    }

    @Override
    public int hashCode() {
        return fingerprint.hashCode();
    }

    /**
     * Sends one request. The answer has the status and the body of the PC, or status 0 when something
     * other than this PC answered. `opened` receives every connection, so the caller can close it.
     */
    HostApi.Answer request(Context context, String action, JSONObject more, int readTimeoutMs,
                           Consumer<HttpURLConnection> opened) throws Exception {
        JSONObject message = new JSONObject(more.toString())
                .put("token", token)
                .put("name", phoneName(context))
                .put("action", action);
        byte[] text = message.toString().getBytes(StandardCharsets.UTF_8);
        for (int attempt = 0; attempt < 2; attempt++) {
            Session session = session(context, opened);
            byte[] head = ByteBuffer.allocate(SESSION_ID + 8).put(session.id).putLong(session.next()).array();
            ByteArrayOutputStream body = new ByteArrayOutputStream();
            body.write(head);
            body.write(crypt(Cipher.ENCRYPT_MODE, session.fromPhone, head, text));
            HostApi.Raw raw = HostApi.postBytes(origin, "/api/link", body.toByteArray(), readTimeoutMs, opened);
            if (raw.status == 200) {
                byte[] plain = crypt(Cipher.DECRYPT_MODE, session.fromHost, head, raw.body);
                JSONObject answer = new JSONObject(new String(plain, StandardCharsets.UTF_8));
                return new HostApi.Answer(answer.getInt("status"), answer.getJSONObject("body").toString());
            }
            // The PC restarted and does not know the session. It did nothing with the request yet.
            forget(session);
            if (raw.status != 401) break;
        }
        return new HostApi.Answer(0, "");
    }

    private Session session(Context context, Consumer<HttpURLConnection> opened) throws Exception {
        String key = origin + fingerprint;
        synchronized (SESSIONS) {
            Session known = SESSIONS.get(key);
            if (known != null) return known;
        }
        Session made = hello(phoneKey(context), opened);
        synchronized (SESSIONS) {
            SESSIONS.put(key, made);
        }
        return made;
    }

    private static void forget(Session session) {
        synchronized (SESSIONS) {
            SESSIONS.values().remove(session);
        }
    }

    private Session hello(KeyPair phone, Consumer<HttpURLConnection> opened) throws Exception {
        KeyPair own = newKey();
        byte[] phonePoint = point(phone.getPublic());
        byte[] ownPoint = point(own.getPublic());
        HostApi.Raw raw = HostApi.postBytes(origin, "/api/link/hello", join(phonePoint, ownPoint), 6000, opened);
        if (raw.status != 200 || raw.body.length != 2 * POINT + SESSION_ID) throw new IOException("No TailRemote PC");
        byte[] pcPoint = Arrays.copyOfRange(raw.body, 0, POINT);
        byte[] pcSessionPoint = Arrays.copyOfRange(raw.body, POINT, 2 * POINT);
        if (!fingerprintOf(pcPoint).equals(fingerprint)) throw new IOException("Another PC answered");

        Session session = new Session();
        session.id = Arrays.copyOfRange(raw.body, 2 * POINT, raw.body.length);
        ECParameterSpec curve = ((ECPublicKey) own.getPublic()).getParams();
        PublicKey pc = publicKey(pcPoint, curve);
        PublicKey pcSession = publicKey(pcSessionPoint, curve);
        byte[] salt = sha256(join("tailremote-link-1".getBytes(StandardCharsets.US_ASCII), pcPoint, phonePoint,
                ownPoint, pcSessionPoint, session.id));
        byte[] root = hmac(salt, join(agree(own.getPrivate(), pcSession), agree(own.getPrivate(), pc),
                agree(phone.getPrivate(), pcSession)));
        session.fromPhone = new SecretKeySpec(hmac(root, "phone\u0001".getBytes(StandardCharsets.US_ASCII)), "AES");
        session.fromHost = new SecretKeySpec(hmac(root, "host\u0001".getBytes(StandardCharsets.US_ASCII)), "AES");
        return session;
    }

    private static byte[] crypt(int mode, SecretKeySpec key, byte[] head, byte[] data) throws GeneralSecurityException {
        byte[] nonce = new byte[12];
        System.arraycopy(head, SESSION_ID, nonce, 4, 8);
        Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(mode, key, new GCMParameterSpec(TAG * 8, nonce));
        cipher.updateAAD(head);
        return cipher.doFinal(data);
    }

    /** The PC knows this phone by its key. It stays on the phone, also when Android makes a backup. */
    private static synchronized KeyPair phoneKey(Context context) throws Exception {
        if (phoneKey != null) return phoneKey;
        AtomicFile file = new AtomicFile(new File(context.getNoBackupFilesDir(), "link.key"));
        try {
            ByteBuffer saved = ByteBuffer.wrap(file.readFully());
            byte[] secret = new byte[saved.getInt()];
            saved.get(secret);
            byte[] open = new byte[saved.remaining()];
            saved.get(open);
            KeyFactory factory = KeyFactory.getInstance("EC");
            phoneKey = new KeyPair(factory.generatePublic(new X509EncodedKeySpec(open)),
                    factory.generatePrivate(new PKCS8EncodedKeySpec(secret)));
        } catch (Exception missing) {
            KeyPair made = newKey();
            byte[] secret = made.getPrivate().getEncoded();
            FileOutputStream out = file.startWrite();
            try {
                out.write(ByteBuffer.allocate(4).putInt(secret.length).array());
                out.write(secret);
                out.write(made.getPublic().getEncoded());
                file.finishWrite(out);
            } catch (IOException e) {
                file.failWrite(out);
                throw e;
            }
            phoneKey = made;
        }
        return phoneKey;
    }

    private static String phoneName(Context context) {
        String name = Settings.Global.getString(context.getContentResolver(), Settings.Global.DEVICE_NAME);
        return name != null && !name.trim().isEmpty() ? name.trim() : Build.MODEL;
    }

    private static KeyPair newKey() throws GeneralSecurityException {
        KeyPairGenerator generator = KeyPairGenerator.getInstance("EC");
        generator.initialize(new ECGenParameterSpec(CURVE));
        return generator.generateKeyPair();
    }

    private static byte[] agree(PrivateKey own, PublicKey other) throws GeneralSecurityException {
        KeyAgreement agreement = KeyAgreement.getInstance("ECDH");
        agreement.init(own);
        agreement.doPhase(other, true);
        return sha256(agreement.generateSecret());
    }

    /** X and Y with 32 bytes each. */
    private static byte[] point(PublicKey key) {
        ECPoint w = ((ECPublicKey) key).getW();
        return join(fixed(w.getAffineX()), fixed(w.getAffineY()));
    }

    private static byte[] fixed(BigInteger number) {
        byte[] raw = number.toByteArray(); // may have a sign byte in front, or be shorter
        byte[] out = new byte[32];
        int size = Math.min(raw.length, 32);
        System.arraycopy(raw, raw.length - size, out, 32 - size, size);
        return out;
    }

    private static PublicKey publicKey(byte[] point, ECParameterSpec curve) throws GeneralSecurityException {
        BigInteger x = new BigInteger(1, Arrays.copyOfRange(point, 0, 32));
        BigInteger y = new BigInteger(1, Arrays.copyOfRange(point, 32, 64));
        // A point next to the curve could reveal the phone's key.
        BigInteger p = ((ECFieldFp) curve.getCurve().getField()).getP();
        BigInteger right = x.multiply(x).add(curve.getCurve().getA()).multiply(x).add(curve.getCurve().getB()).mod(p);
        if (x.compareTo(p) >= 0 || y.compareTo(p) >= 0 || !y.multiply(y).mod(p).equals(right)) {
            throw new GeneralSecurityException("Invalid key");
        }
        return KeyFactory.getInstance("EC").generatePublic(new ECPublicKeySpec(new ECPoint(x, y), curve));
    }

    private static String fingerprintOf(byte[] point) throws GeneralSecurityException {
        BigInteger bits = new BigInteger(1, Arrays.copyOf(sha256(point), 20));
        StringBuilder out = new StringBuilder();
        for (int shift = 155; shift >= 0; shift -= 5) {
            out.append(ALPHABET.charAt(bits.shiftRight(shift).intValue() & 31));
        }
        return out.toString();
    }

    private static byte[] sha256(byte[] data) throws GeneralSecurityException {
        return MessageDigest.getInstance("SHA-256").digest(data);
    }

    private static byte[] hmac(byte[] key, byte[] data) throws GeneralSecurityException {
        Mac mac = Mac.getInstance("HmacSHA256");
        mac.init(new SecretKeySpec(key, "HmacSHA256"));
        return mac.doFinal(data);
    }

    private static byte[] join(byte[]... parts) {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        for (byte[] part : parts) out.write(part, 0, part.length);
        return out.toByteArray();
    }
}
