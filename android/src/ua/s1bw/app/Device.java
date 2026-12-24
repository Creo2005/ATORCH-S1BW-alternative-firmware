package ua.s1bw.app;

import android.Manifest;
import android.annotation.SuppressLint;
import android.bluetooth.*;
import android.bluetooth.le.*;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.os.*;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;
import java.io.File;
import java.io.IOException;
import java.security.KeyStore;
import java.util.*;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

/** The link with the device. It is one for the whole program and lives longer than the window, so that a recording goes on with the screen off. Main thread only. */
@SuppressWarnings("deprecation")
@SuppressLint("MissingPermission")
final class Device implements Core.Out {
    interface Listener {
        void state();
        void values(Set<Integer> fresh);
        void result(int[] codes);
        void recording();
    }
    static final UUID SERVICE = id("ffe0"), NOTIFY = id("ffe1"), WRITE = id("ffe2"), CCC = id("2902");
    static UUID id(String s) { return UUID.fromString("0000" + s + "-0000-1000-8000-00805f9b34fb"); }

    private static Device one;
    static Device get(Context c) { if (one == null) one = new Device(c.getApplicationContext()); return one; }

    final Context app;
    final Handler ui = new Handler(Looper.getMainLooper());
    Listener listener;
    /** idle, pair (a code is needed), perm, off, search, link, on, wait, old */
    String state = "idle", note = "";
    TreeMap<Integer, Object> values = new TreeMap<>();
    final ArrayDeque<double[]> history = new ArrayDeque<>();                // time, V, A, W
    Rec rec;

    private final ArrayDeque<byte[]> queue = new ArrayDeque<>();
    private BluetoothLeScanner scanner;
    private ScanResult best, other;
    private BluetoothGatt gatt;
    private Core core;
    private int mtu, session, code = -1, misses;
    private boolean visible, busy, ready, clockSet, away;
    private PowerManager.WakeLock awake;

    private Device(Context c) {
        app = c;
        speak();
        ui.postDelayed(new Runnable() { public void run() { if (core != null) core.tick(SystemClock.elapsedRealtime()); ui.postDelayed(this, 1000); } }, 1000);
    }

    // ---- when to be connected: while the window is seen or a recording goes on
    private final Runnable leave = new Runnable() { public void run() { if (!visible && rec == null) stop("idle", ""); } };
    void seen(boolean yes) {
        visible = yes;
        ui.removeCallbacks(leave);
        if (!yes) ui.postDelayed(leave, 20000); else if (gatt == null && scanner == null && !state.equals("old") && !state.equals("pair")) begin();
    }
    private boolean wanted() { return visible || rec != null; }

    boolean allowed() {
        for (String p : permissions()) if (app.checkSelfPermission(p) != PackageManager.PERMISSION_GRANTED) return false;
        return true;
    }
    static String[] permissions() {
        return Build.VERSION.SDK_INT >= 31 ? new String[]{Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT} : new String[]{Manifest.permission.ACCESS_FINE_LOCATION};
    }

    /** with the code from the screen of the device */
    void pair(int c) { code = c; begin(); }

    void begin() {
        stop(null, null);
        if (code < 0 && key() == null) { set("pair", ""); return; }
        if (!allowed()) { set("perm", ""); return; }
        BluetoothAdapter a = ((BluetoothManager) app.getSystemService(Context.BLUETOOTH_SERVICE)).getAdapter();
        if (a == null || !a.isEnabled()) { set("off", ""); again(2000); return; }
        scanner = a.getBluetoothLeScanner();
        if (scanner == null) { set("off", ""); again(2000); return; }
        if (!state.equals("wait")) set("search", "");
        // with the screen off Android gives results only to a scan with a filter
        String mac = code < 0 ? store().getString("mac", null) : null;
        List<ScanFilter> f = mac == null || visible ? null : Collections.singletonList(new ScanFilter.Builder().setDeviceAddress(mac).build());
        try { scanner.startScan(f, new ScanSettings.Builder().setScanMode(visible ? ScanSettings.SCAN_MODE_LOW_LATENCY : ScanSettings.SCAN_MODE_BALANCED).build(), found); }
        catch (RuntimeException e) { scanner = null; lost(Lang.t("Пошук не запустився", "The search did not start")); return; }
        best = other = null;
        final int me = session;
        ui.postDelayed(new Runnable() { public void run() {
            if (me != session || scanner == null) return;
            if (other != null) connect(other);                              // the paired one is not here, but another S1BW is: maybe its address has changed
            else lost(code >= 0 ? Lang.t("Прилад не знайдено. Увімкни на ньому Bluetooth і від'єднай інший телефон", "Device not found. Turn its Bluetooth on and disconnect the other phone") : Lang.t("Прилад не поруч або з ним працює інша програма", "The device is away or used by another app"));
        } }, code >= 0 ? 15000 : 12000);
    }

    private final ScanCallback found = new ScanCallback() {
        @Override public void onScanResult(int type, final ScanResult r) { ui.post(new Runnable() { public void run() { seen(r); } }); }
        @Override public void onScanFailed(final int e) { ui.post(new Runnable() { public void run() { if (scanner != null) lost(Lang.t("Пошук не запустився, код ", "The search did not start, code ") + e); } }); }
    };

    private void seen(ScanResult r) {
        if (scanner == null) return;
        String mac = store().getString("mac", null), n = r.getScanRecord() == null ? null : r.getScanRecord().getDeviceName();
        if (code < 0 && r.getDevice().getAddress().equals(mac)) { connect(r); return; }
        if (n == null) n = r.getDevice().getName();
        if (n == null || !n.startsWith("S1BW")) return;
        if (code < 0) { other = r; if (mac == null) connect(r); return; }
        // while a phone is being added, the nearest of several devices is taken
        boolean first = best == null;
        if (first || r.getRssi() > best.getRssi()) best = r;
        final int me = session;
        if (first) ui.postDelayed(new Runnable() { public void run() { if (me == session && scanner != null) connect(best); } }, 1500);
    }

    private void connect(ScanResult r) {
        stopScan();
        if (!state.equals("wait")) set("link", "");
        gatt = r.getDevice().connectGatt(app, false, new Link(session), BluetoothDevice.TRANSPORT_LE);
        final int me = session;
        if (gatt == null) { lost(Lang.t("Не вдалося під'єднатися", "Could not connect")); return; }
        ui.postDelayed(new Runnable() { public void run() { if (me == session && !ready) lost(Lang.t("Не вдалося під'єднатися", "Could not connect")); } }, 15000);
    }

    private void stopScan() { if (scanner != null) { try { scanner.stopScan(found); } catch (RuntimeException ignored) { } scanner = null; } }

    private void stop(String st, String why) {
        session++;
        stopScan();
        core = null;
        ready = busy = clockSet = false;
        queue.clear();
        if (gatt != null) { gatt.disconnect(); gatt.close(); gatt = null; }
        if (st != null) set(st, why);
    }

    private void set(String st, String why) { state = st; note = why; if (listener != null) listener.state(); }

    private void again(long ms) {
        final int me = session;
        ui.postDelayed(new Runnable() { public void run() { if (me == session && wanted()) begin(); } }, ms);
    }

    // The link is broken: with a code the person is asked again, otherwise it is tried again, more and more rarely. Android allows five searches in 30 s.
    private void lost(String why) {
        if (code >= 0) { code = -1; stop("pair", why); return; }
        stop("wait", why);
        again(visible ? misses < 3 ? 1500 : 7000 : misses < 5 ? 5000 : 30000);
        misses++;
    }

    // ---- everything is moved to the main thread, and what belongs to an older link is thrown away
    private final class Link extends BluetoothGattCallback {
        private final int me;
        Link(int session) { me = session; }
        private void later(final Runnable r) { ui.post(new Runnable() { public void run() { if (me == session && gatt != null) r.run(); } }); }

        @Override public void onConnectionStateChange(final BluetoothGatt g, final int st, final int now) {
            later(new Runnable() { public void run() {
                if (now == BluetoothProfile.STATE_CONNECTED) { mtu = 23; if (!g.requestMtu(247)) g.discoverServices(); }
                else if (now == BluetoothProfile.STATE_DISCONNECTED) lost(Lang.t("Зв'язок утрачено", "Connection lost"));
            } });
        }
        @Override public void onMtuChanged(final BluetoothGatt g, final int m, final int st) {
            later(new Runnable() { public void run() { if (ready) return; if (st == 0) mtu = Math.min(m, 247); g.discoverServices(); } });
        }
        @Override public void onServicesDiscovered(final BluetoothGatt g, int st) {
            later(new Runnable() { public void run() {
                BluetoothGattService s = g.getService(SERVICE);
                BluetoothGattCharacteristic c = s == null ? null : s.getCharacteristic(NOTIFY);
                BluetoothGattDescriptor d = c == null ? null : c.getDescriptor(CCC);
                if (d == null || s.getCharacteristic(WRITE) == null) { lost(Lang.t("Прилад не відповідає як S1BW", "The device does not answer as an S1BW")); return; }
                g.setCharacteristicNotification(c, true);
                d.setValue(BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                if (!g.writeDescriptor(d)) lost(Lang.t("Зв'язок утрачено", "Connection lost"));
            } });
        }
        @Override public void onDescriptorWrite(BluetoothGatt g, BluetoothGattDescriptor d, final int st) {
            later(new Runnable() { public void run() {
                if (ready) return;
                if (st != 0) { lost(Lang.t("Зв'язок утрачено", "Connection lost")); return; }
                ready = true;
                core = new Core(Device.this, mtu, key(), code, SystemClock.elapsedRealtime());
                core.start();
            } });
        }
        @Override public void onCharacteristicWrite(BluetoothGatt g, BluetoothGattCharacteristic c, final int st) {
            later(new Runnable() { public void run() { busy = false; if (st != 0) lost(Lang.t("Зв'язок утрачено", "Connection lost")); else pump(); } });
        }
        @Override public void onCharacteristicChanged(BluetoothGatt g, BluetoothGattCharacteristic c) {
            final byte[] v = c.getValue().clone();
            later(new Runnable() { public void run() { if (core != null) core.notified(v, SystemClock.elapsedRealtime()); } });
        }
    }

    private void pump() {
        if (busy || queue.isEmpty() || gatt == null) return;
        BluetoothGattCharacteristic c = gatt.getService(SERVICE).getCharacteristic(WRITE);
        c.setWriteType(BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);
        c.setValue(queue.poll());
        busy = true;
        if (!gatt.writeCharacteristic(c)) ui.post(new Runnable() { final int me = session; public void run() { if (me == session) lost(Lang.t("Зв'язок утрачено", "Connection lost")); } });
    }

    // ---- what the exchange says
    @Override public void part(byte[] p) { queue.add(p); pump(); }
    @Override public void paired(byte[] k) {
        code = -1;
        store().edit().putString("key", hide(k)).putString("mac", gatt.getDevice().getAddress()).commit();
    }
    @Override public void entered() {
        misses = 0;
        values = new TreeMap<>();
        String mac = gatt.getDevice().getAddress();
        if (!mac.equals(store().getString("mac", null))) store().edit().putString("mac", mac).apply();
    }
    @Override public void end(int reason, String why) {
        if (reason == Core.OLD_FIRMWARE) { code = -1; stop("old", why); }
        else if (reason == Core.NO_KEY || code >= 0) { code = -1; stop("pair", why); }
        else lost(why);
    }
    @Override public void result(int[] codes) { if (listener != null) listener.result(codes); }
    @Override public void values(TreeMap<Integer, Object> all, Set<Integer> fresh) {
        values = all;
        if (!state.equals("on")) set("on", "");
        if (!clockSet && all.containsKey(158)) { clockSet = true; if (num(158, 1) == 0) time(); }
        if (fresh.contains(20) && fresh.contains(19)) {
            boolean ok = num(148, 1) != 0;
            double none = Double.NaN, v = ok ? num(20, 100) : none, a = ok ? num(18, 1000) : none, w = ok ? num(19, 100) : none;
            long t = System.currentTimeMillis();
            history.add(new double[]{t, v, a, w});
            while (history.size() > 1800) history.poll();
            if (rec != null && !away) try { rec.add(t, v, a, w, ok ? num(133, 100) : none, ok ? num(134, 100) : none, num(123, 1000), num(102, 1000)); } catch (IOException e) { away = true; }
        }
        if (listener != null) listener.values(fresh);
    }
    double num(int id, double div) { Object o = values.get(id); return o instanceof Long ? (Long) o / div : Double.NaN; }

    // ---- commands
    boolean write(byte[] points) { return core != null && core.write(points); }
    boolean time() {
        Calendar c = Calendar.getInstance();
        return write(Core.raw(157, new byte[]{(byte) (c.get(Calendar.YEAR) - 2000), (byte) (c.get(Calendar.MONTH) + 1), (byte) c.get(Calendar.DAY_OF_MONTH), (byte) c.get(Calendar.HOUR_OF_DAY), (byte) c.get(Calendar.MINUTE), (byte) c.get(Calendar.SECOND), (byte) ((c.get(Calendar.DAY_OF_WEEK) + 5) % 7 + 1)}));
    }

    // ---- the language: 0 as on the phone (English unless it is Ukrainian), 1 Ukrainian, 2 English
    int language() { return store().getInt("lang", 0); }
    void language(int l) {
        store().edit().putInt("lang", l).apply();
        speak();
        note = "";                                                          // it was in the other language
    }
    void speak() {
        int l = language();
        Lang.en = l == 2 || l == 0 && !android.content.res.Resources.getSystem().getConfiguration().getLocales().get(0).getLanguage().equals("uk");
    }

    // ---- recording
    File folder() { return new File(app.getFilesDir(), "rec"); }
    /** null, or what is wrong */
    String record(String name) {
        if (rec != null) return null;
        try { rec = Rec.create(folder(), name, System.currentTimeMillis()); } catch (IOException e) { return Lang.t("Не вдалося почати запис", "Could not start the recording"); }
        away = false;
        if (allowed()) try { app.startForegroundService(new Intent(app, Keeper.class)); } catch (RuntimeException ignored) { }   // Android wants the permission for Bluetooth first; without the service the recording goes on only while the window is open
        awake = ((PowerManager) app.getSystemService(Context.POWER_SERVICE)).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "s1bw:rec");
        awake.acquire();
        if (listener != null) listener.recording();
        return null;
    }
    void recordEnd() {
        if (rec == null) return;
        try { rec.close(); } catch (IOException ignored) { }
        rec = null;
        app.stopService(new Intent(app, Keeper.class));
        if (awake != null) { awake.release(); awake = null; }
        if (listener != null) listener.recording();
        if (!visible) ui.postDelayed(leave, 1000);
    }

    // ---- the key of the pairing, closed with a key that never leaves the protected storage of the phone
    private SharedPreferences store() { return app.getSharedPreferences("s1bw", Context.MODE_PRIVATE); }
    private static SecretKey safe() throws Exception {
        KeyStore k = KeyStore.getInstance("AndroidKeyStore");
        k.load(null);
        if (k.containsAlias("s1bw")) return (SecretKey) k.getKey("s1bw", null);
        KeyGenerator g = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore");
        g.init(new KeyGenParameterSpec.Builder("s1bw", KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT).setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).setKeySize(256).build());
        return g.generateKey();
    }
    private static String hide(byte[] k) {
        try {
            Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
            c.init(Cipher.ENCRYPT_MODE, safe());
            return "1" + Base64.encodeToString(Core.cat(c.getIV(), c.doFinal(k)), Base64.NO_WRAP);
        } catch (Exception e) { return "0" + Base64.encodeToString(k, Base64.NO_WRAP); }      // some phones have a broken storage; the file is still closed to other programs
    }
    byte[] key() {
        String s = store().getString("key", null);
        if (s == null) return null;
        try {
            byte[] b = Base64.decode(s.substring(1), 0);
            if (s.charAt(0) == '0') return b;
            Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
            c.init(Cipher.DECRYPT_MODE, safe(), new GCMParameterSpec(128, b, 0, 12));
            return c.doFinal(b, 12, b.length - 12);
        } catch (Exception e) { return null; }
    }
}
