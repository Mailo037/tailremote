package com.tailremote.viewer;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.InterfaceAddress;
import java.net.NetworkInterface;
import java.util.Collections;

/** Wake-on-LAN packets for a PC that sleeps in the network this phone is in. */
final class WakePacket {
    private static final int PORT = 9;
    private static final int TIMES = 3; // Wi-Fi does not repeat a lost broadcast.

    private WakePacket() {}

    static boolean canSend(JSONArray cards) throws IOException, InterruptedException {
        return route(null, cards);
    }

    static boolean send(Context context, JSONArray cards) throws IOException, InterruptedException {
        return route(context, cards);
    }

    /** A null context only checks the route. No socket is opened. */
    private static boolean route(Context context, JSONArray cards) throws IOException, InterruptedException {
        boolean sent = false;
        IOException problem = null;
        for (NetworkInterface face : Collections.list(NetworkInterface.getNetworkInterfaces())) {
            if (!face.isUp() || face.isLoopback() || face.isPointToPoint()) continue;
            for (InterfaceAddress own : face.getInterfaceAddresses()) {
                if (!(own.getAddress() instanceof Inet4Address) || own.getBroadcast() == null) continue;
                for (int i = 0; i < cards.length(); i++) {
                    JSONObject card = cards.optJSONObject(i);
                    if (card == null || !inSubnet(own.getAddress(), card.optString("subnet"))) continue;
                    byte[] packet = packet(card.optString("mac"));
                    if (packet == null) continue;
                    if (context == null) return true;
                    try {
                        send(context, own, packet);
                        sent = true;
                    } catch (IOException e) {
                        problem = e;
                    }
                }
            }
        }
        if (!sent && problem != null) throw problem;
        return sent;
    }

    private static void send(Context context, InterfaceAddress own, byte[] packet)
            throws IOException, InterruptedException {
        InetAddress everyone = InetAddress.getByAddress(new byte[] {-1, -1, -1, -1});
        try (DatagramSocket socket = new DatagramSocket(new InetSocketAddress(own.getAddress(), 0))) {
            socket.setBroadcast(true);
            Network network = networkOf(context, own.getAddress());
            if (network != null) {
                try {
                    network.bindSocket(socket); // past the VPN of Tailscale
                } catch (IOException ignored) {}
            }
            for (int i = 0; i < TIMES; i++) {
                if (i > 0) Thread.sleep(60);
                socket.send(new DatagramPacket(packet, packet.length, own.getBroadcast(), PORT));
                socket.send(new DatagramPacket(packet, packet.length, everyone, PORT));
            }
        }
    }

    @SuppressWarnings("deprecation") // getAllNetworks() has no replacement that answers at once.
    private static Network networkOf(Context context, InetAddress own) {
        ConnectivityManager manager = context.getSystemService(ConnectivityManager.class);
        if (manager == null) return null;
        for (Network network : manager.getAllNetworks()) {
            NetworkCapabilities can = manager.getNetworkCapabilities(network);
            LinkProperties link = manager.getLinkProperties(network);
            if (can == null || link == null || can.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) continue;
            for (LinkAddress address : link.getLinkAddresses()) {
                if (own.equals(address.getAddress())) return network;
            }
        }
        return null;
    }

    static byte[] packet(String mac) {
        String[] parts = mac.split(":");
        if (parts.length != 6) return null;
        byte[] out = new byte[6 + 16 * 6];
        try {
            for (int i = 0; i < out.length; i++) {
                out[i] = i < 6 ? (byte) 0xFF : (byte) Integer.parseInt(parts[i % 6], 16);
            }
        } catch (NumberFormatException e) {
            return null;
        }
        return out;
    }

    static boolean inSubnet(InetAddress address, String subnet) {
        String[] parts = subnet.split("[./]");
        if (parts.length != 5) return false;
        try {
            int bits = Integer.parseInt(parts[4]);
            if (bits < 1 || bits > 30) return false;
            int network = 0;
            for (int i = 0; i < 4; i++) network = network << 8 | Integer.parseInt(parts[i]) & 0xFF;
            int own = 0;
            for (byte part : address.getAddress()) own = own << 8 | part & 0xFF;
            return (network ^ own) >>> (32 - bits) == 0;
        } catch (NumberFormatException e) {
            return false;
        }
    }
}
