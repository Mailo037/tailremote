package com.tailremote.viewer;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;

import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/** The addresses of this phone at which others may watch it: Wi-Fi, cable, hotspot and VPN, never mobile data. */
final class ShareNetwork {
    static final class Address {
        final String ip;
        /** "tailscale", "vpn" or "lan" */
        final String kind;

        Address(String ip, String kind) {
            this.ip = ip;
            this.kind = kind;
        }
    }

    private static final String[] MOBILE_NAMES = {"rmnet", "rev_rmnet", "ccmni", "pdp", "wwan", "v4-"};

    private ShareNetwork() {}

    /** The local network first, because it is the shortest way. */
    static List<Address> addresses(Context context) {
        Set<String> mobile = mobileInterfaces(context);
        List<Address> local = new ArrayList<>();
        List<Address> vpn = new ArrayList<>();
        try {
            for (NetworkInterface card : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!card.isUp() || card.isLoopback() || isMobile(card.getName(), mobile)) continue;
                for (InetAddress address : Collections.list(card.getInetAddresses())) {
                    if (!(address instanceof Inet4Address)) continue;
                    String ip = address.getHostAddress();
                    if (isTailscale(ip)) vpn.add(new Address(ip, "tailscale"));
                    else if (!address.isSiteLocalAddress()) continue;
                    else if (card.isPointToPoint()) vpn.add(new Address(ip, "vpn"));
                    else local.add(new Address(ip, "lan"));
                }
            }
        } catch (Exception ignored) {}
        local.addAll(vpn);
        return local;
    }

    static boolean isTailscale(String ip) {
        String[] parts = ip.split("\\.");
        if (parts.length != 4 || !parts[0].equals("100")) return false;
        int second = Integer.parseInt(parts[1]);
        return second >= 64 && second <= 127;
    }

    private static boolean isMobile(String name, Set<String> mobile) {
        if (mobile.contains(name)) return true;
        for (String start : MOBILE_NAMES) {
            if (name.startsWith(start)) return true;
        }
        return false;
    }

    @SuppressWarnings("deprecation")
    private static Set<String> mobileInterfaces(Context context) {
        Set<String> names = new HashSet<>();
        ConnectivityManager networks = context.getSystemService(ConnectivityManager.class);
        for (Network network : networks.getAllNetworks()) {
            NetworkCapabilities can = networks.getNetworkCapabilities(network);
            LinkProperties link = networks.getLinkProperties(network);
            // A VPN over mobile data counts as a VPN.
            if (can == null || link == null || link.getInterfaceName() == null
                    || !can.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR)
                    || can.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) continue;
            names.add(link.getInterfaceName());
        }
        return names;
    }
}
