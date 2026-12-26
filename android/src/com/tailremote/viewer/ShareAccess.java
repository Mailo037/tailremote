package com.tailremote.viewer;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

/** The code for watching this phone, and the pages that entered it. Same rules as LAN / VPN mode of a PC. */
final class ShareAccess {
    static final int OK = 0;
    static final int WRONG = 1;
    static final int WAIT = 2;

    private static final String ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    private static final int CODE_LENGTH = 6;
    private static final int MAX_FAILS = 5;
    private static final long WINDOW_MS = 60_000;
    private static final int MAX_ENTRIES = 64;

    private static final class Fails {
        long since;
        int count;
    }

    private final Map<String, Fails> fails = new HashMap<>();
    // The random key of a page and the address it came from.
    private final Map<String, String> pages = new HashMap<>();
    private String code;

    ShareAccess(String code) {
        this.code = code;
    }

    static String newCode() {
        SecureRandom random = new SecureRandom();
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < CODE_LENGTH; i++) out.append(ALPHABET.charAt(random.nextInt(ALPHABET.length())));
        return out.toString();
    }

    static boolean isCode(String code) {
        return code != null && code.matches("[" + ALPHABET + "]{" + CODE_LENGTH + "}");
    }

    /** People type O for 0 and I or L for 1. */
    static String clean(String typed) {
        return typed.toUpperCase(Locale.ROOT).replaceAll("[\\s-]", "")
                .replace('O', '0').replace('I', '1').replace('L', '1');
    }

    synchronized String code() {
        return code;
    }

    /** Locks out everyone who used the old code. */
    synchronized void setCode(String next) {
        code = next;
        pages.clear();
        fails.clear();
    }

    synchronized int check(String address, String typed, long now) {
        if (fails.size() >= MAX_ENTRIES) fails.values().removeIf(f -> now - f.since >= WINDOW_MS);
        Fails entry = fails.get(address);
        if (entry != null && now - entry.since >= WINDOW_MS) {
            fails.remove(address);
            entry = null;
        }
        if (entry != null && entry.count >= MAX_FAILS) return WAIT;
        // Too many addresses at once only happens in an attack. Nobody gets in until it calms down.
        if (entry == null && fails.size() >= MAX_ENTRIES) return WAIT;
        if (same(clean(typed), code)) {
            fails.remove(address);
            return OK;
        }
        if (entry == null) {
            entry = new Fails();
            entry.since = now;
            fails.put(address, entry);
        }
        entry.count++;
        return WRONG;
    }

    private static boolean same(String a, String b) {
        return MessageDigest.isEqual(a.getBytes(StandardCharsets.UTF_8), b.getBytes(StandardCharsets.UTF_8));
    }

    synchronized boolean addPage(String address, String key) {
        if (key == null || !key.matches("[0-9a-f]{32}")) return false;
        if (!pages.containsKey(key) && pages.size() >= MAX_ENTRIES) pages.clear();
        return address.equals(pages.computeIfAbsent(key, k -> address));
    }

    synchronized boolean hasPage(String address, String key) {
        return key != null && address.equals(pages.get(key));
    }
}
