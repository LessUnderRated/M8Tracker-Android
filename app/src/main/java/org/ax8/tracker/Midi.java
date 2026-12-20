package org.ax8.tracker;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.AlertDialog;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.content.pm.PackageManager;
import android.media.midi.MidiDevice;
import android.media.midi.MidiDeviceInfo;
import android.media.midi.MidiManager;
import android.os.Handler;
import android.os.Looper;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/** Opens every USB, Bluetooth and virtual MIDI device as it appears and hands it to the native MIDI thread. */
final class Midi {
    static final int REQ_BT = 9;
    private final MainActivity act;
    private final MidiManager mm;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final Map<Integer, MidiDevice> open = new HashMap<>();

    private final MidiManager.DeviceCallback cb = new MidiManager.DeviceCallback() {
        @Override public void onDeviceAdded(MidiDeviceInfo i) { connect(i); }
        @Override public void onDeviceRemoved(MidiDeviceInfo i) {
            MidiDevice d = open.remove(i.getId());
            if (d == null) return;
            Native.midiRemove(i.getId());
            closeQuietly(d);
            act.post(() -> Native.say("MIDI DISCONNECTED"));
        }
    };

    Midi(MainActivity a) {
        act = a;
        mm = a.getPackageManager().hasSystemFeature(PackageManager.FEATURE_MIDI) ? a.getSystemService(MidiManager.class) : null;
        if (mm == null) return;
        mm.registerDeviceCallback(cb, main);
        for (MidiDeviceInfo i : mm.getDevices()) connect(i);
    }

    private static String name(MidiDeviceInfo i) {
        String n = i.getProperties().getString(MidiDeviceInfo.PROPERTY_NAME);
        return n == null ? "MIDI device" : n;
    }

    private void connect(MidiDeviceInfo i) { if (!open.containsKey(i.getId())) mm.openDevice(i, d -> opened(d), main); }

    private void opened(MidiDevice d) {
        if (d == null) { act.post(() -> Native.say("MIDI DEVICE DID NOT OPEN")); return; }
        int id = d.getInfo().getId();
        if (open.put(id, d) != null) return;
        String n = name(d.getInfo());
        Native.midiAdd(id, d, n.contains("LPProMK3") || n.contains("Launchpad Pro MK3"));
        act.post(() -> Native.say("MIDI: " + n.toUpperCase()));
    }

    void dialog() {
        List<String> l = new ArrayList<>();
        for (MidiDevice d : open.values()) l.add("Connected: " + name(d.getInfo()));
        if (l.isEmpty()) l.add("No MIDI devices connected. USB devices connect by themselves.");
        l.add("Connect a paired Bluetooth MIDI device…");
        new AlertDialog.Builder(act).setTitle("MIDI devices").setItems(l.toArray(new String[0]), (d, i) -> { if (i == l.size() - 1) bluetooth(); }).setNegativeButton("Close", null).show();
    }

    private void bluetooth() {
        if (mm == null) return;
        if (act.checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED) { act.requestPermissions(new String[]{Manifest.permission.BLUETOOTH_CONNECT}, REQ_BT); return; }
        pick();
    }

    void onPermission(int[] r) { if (r.length > 0 && r[0] == PackageManager.PERMISSION_GRANTED) pick(); }

    @SuppressLint("MissingPermission")  // only reached after BLUETOOTH_CONNECT was granted
    private void pick() {
        BluetoothManager bm = act.getSystemService(BluetoothManager.class);
        if (bm == null || bm.getAdapter() == null) return;
        List<BluetoothDevice> devs = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (BluetoothDevice d : bm.getAdapter().getBondedDevices())
            if (d.getType() != BluetoothDevice.DEVICE_TYPE_CLASSIC) { devs.add(d); names.add(d.getName() == null ? d.getAddress() : d.getName()); }
        if (devs.isEmpty()) { new AlertDialog.Builder(act).setMessage("Pair the MIDI device in Android's Bluetooth settings first, then come back here.").setPositiveButton("OK", null).show(); return; }
        new AlertDialog.Builder(act).setTitle("Bluetooth MIDI").setItems(names.toArray(new String[0]), (x, i) -> mm.openBluetoothDevice(devs.get(i), this::opened, main)).setNegativeButton("Cancel", null).show();
    }

    private static void closeQuietly(MidiDevice d) { try { d.close(); } catch (java.io.IOException ignored) { } }

    void close() {
        if (mm == null) return;
        mm.unregisterDeviceCallback(cb);
        for (Map.Entry<Integer, MidiDevice> e : open.entrySet()) { Native.midiRemove(e.getKey()); closeQuietly(e.getValue()); }
        open.clear();
    }
}
