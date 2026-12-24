package ua.s1bw.app;

import java.io.ByteArrayOutputStream;
import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayDeque;
import java.util.Arrays;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;
import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;

/** The exchange of PROTOCOL.md on the side of the phone. Knows nothing about Android, so it is tested on a PC against the model of the device. */
public class Core {
    /** why the link has ended */
    public static final int LOST = 0, BAD_CODE = 1, NO_KEY = 2, WINDOW_CLOSED = 3, WINDOW_OPEN = 4, OLD_FIRMWARE = 5;

    public interface Out {
        void part(byte[] p);                                                   // write to FFE2
        void paired(byte[] key);                                               // to be kept
        void entered();                                                        // the login is done
        void values(TreeMap<Integer, Object> all, Set<Integer> fresh);
        void result(int[] codes);                                              // id, code, id, code...
        void end(int reason, String why);                                      // close the link
    }

    private static final int HELLO = 1, KEYS = 2, COMMIT = 3, NONCE = 4, CONFIRM = 5, LOGIN = 6, IN = 7, OVER = 10;
    private final Out out;
    private final int part;
    private final SecureRandom random = new SecureRandom();
    private final TreeMap<Integer, Object> all = new TreeMap<>();
    private final ArrayDeque<byte[]> todo = new ArrayDeque<>();
    private byte[] key, priv, pkp, pkd, np, cd, sp, tx, rx;
    private int state, round, sent, got, request, asked;
    private final int code;
    private long now, heard, spoken, askedAt, started;
    private boolean again;
    private ByteArrayOutputStream in;
    private int next;

    /** key: from the last pairing or null; code: from the screen or -1; now: milliseconds that never go back */
    public Core(Out out, int mtu, byte[] key, int code, long now) {
        this.out = out;
        this.part = mtu - 4;
        this.key = key;
        this.code = code;
        this.now = heard = spoken = started = now;
    }

    public void start() {
        state = HELLO;
        send(b(1, 1));
    }

    /** often, at least once a second */
    public void tick(long time) {
        now = time;
        if (state == OVER) return;
        if (state == IN) {
            if (asked == 0 && todo.isEmpty() && now - spoken >= 8000) say(3, new byte[0]);
            if (asked != 0 && now - askedAt > 6000) end(LOST, Lang.t("Прилад не відповів на команду", "The device did not answer the command"));
            else if (now - heard > 12000) end(LOST, Lang.t("Прилад мовчить", "The device is silent"));
            return;
        }
        if (state == HELLO && !again && now - started > 2000) { again = true; send(b(1, 1)); }   // what is written in the first moments can be lost
        if (now - heard > 9000) end(LOST, Lang.t("Прилад не відповідає", "The device does not answer"));
    }

    /** a notification of FFE1 */
    public void notified(byte[] p, long time) {
        now = heard = time;
        if (state == OVER || p.length < 1) return;
        if (p.length >= 2 && (p[0] & 255) == 0xFF && p[1] == 0x55) { end(OLD_FIRMWARE, Lang.t("На приладі стара прошивка. Потрібна v1.1.0", "The device has an old firmware. v1.1.0 is needed")); return; }
        if ((p[0] & 0x80) != 0) { in = new ByteArrayOutputStream(); next = 0; }
        if (in == null || (p[0] & 63) != next++) { end(LOST, Lang.t("Зв'язок обірвався", "The connection broke")); return; }
        in.write(p, 1, p.length - 1);
        if ((p[0] & 0x40) == 0) return;
        byte[] m = in.toByteArray();
        in = null;
        try { message(m); } catch (RuntimeException e) { end(LOST, Lang.t("Незрозуміла відповідь приладу", "The answer of the device is not clear")); }
        tick(time);
    }

    private void message(byte[] m) {
        int t = m[0] & 255;
        if (t == 0xFF) { refused(m[1]); return; }
        if (t == 0x7E) { end(OLD_FIRMWARE, Lang.t("На приладі стара прошивка. Потрібна v1.1.0", "The device has an old firmware. v1.1.0 is needed")); return; }
        if (t == 0x30 && state == IN) { opened(m); return; }
        byte[] d = Arrays.copyOfRange(m, 1, m.length);
        if (t == 0x81 && state == HELLO && d.length == 2) {
            if (code >= 0) {
                state = KEYS;
                priv = rnd(32);
                byte[] nine = new byte[32];
                nine[0] = 9;
                pkp = x25519(priv, nine);
                send(cat(b(0x10), pkp));
            } else if (key != null) login();
            else end(NO_KEY, Lang.t("Спершу додай телефон", "Add the phone first"));
        } else if (t == 0x90 && state == KEYS && d.length == 32) {
            pkd = d;
            round = 0;
            commit();
        } else if (t == 0x91 && state == COMMIT && d.length == 33 && d[0] == round) {
            cd = Arrays.copyOfRange(d, 1, 33);
            state = NONCE;
            send(cat(b(0x12, round), np));
        } else if (t == 0x92 && state == NONCE && d.length == 17 && d[0] == round) {
            byte[] nd = Arrays.copyOfRange(d, 1, 17);
            if (!same(cd, promise(nd, pkd, pkp))) { end(BAD_CODE, Lang.t("Код не збігся. На екрані вже новий", "The code did not match. There is a new one on the screen")); return; }
            if (++round < 20) { commit(); return; }
            byte[] dh = x25519(priv, pkd);
            if (same(dh, new byte[32])) { end(LOST, Lang.t("Прилад не пройшов перевірку", "The device did not pass the check")); return; }
            byte[] k = hkdf(cat(np, nd), dh, cat(s("S1BW-BT pair v1"), pkp, pkd));
            byte[] kc = Arrays.copyOfRange(k, 32, 64), c = b(code >> 24, code >> 16, code >> 8, code);
            cd = Arrays.copyOf(hmac(kc, cat(s("device"), pkp, pkd, c)), 16);
            np = Arrays.copyOf(k, 32);
            state = CONFIRM;
            send(cat(b(0x13), Arrays.copyOf(hmac(kc, cat(s("phone"), pkp, pkd, c)), 16)));
        } else if (t == 0x93 && state == CONFIRM) {
            if (!same(d, cd)) { end(BAD_CODE, Lang.t("Прилад не підтвердив код", "The device did not confirm the code")); return; }
            key = np;
            out.paired(key);
            login();
        } else if (t == 0xA0 && state == LOGIN && d.length == 32) {
            byte[] sd = Arrays.copyOf(d, 16);
            if (!same(Arrays.copyOfRange(d, 16, 32), Arrays.copyOf(hmac(key, cat(s("device"), sp, sd)), 16))) { end(NO_KEY, Lang.t("Прилад не знає цього телефону. Додай його знову", "The device does not know this phone. Add it again")); return; }
            byte[] k = hkdf(cat(sp, sd), key, s("S1BW-BT session v1"));
            tx = Arrays.copyOf(k, 32);
            rx = Arrays.copyOfRange(k, 32, 64);
            sent = got = 0;
            state = IN;
            spoken = now;
            send(cat(b(0x21), Arrays.copyOf(hmac(key, cat(s("phone"), sd, sp)), 16)));
            out.entered();
        } else end(LOST, Lang.t("Неочікувана відповідь приладу", "Unexpected answer of the device"));
    }

    private void refused(int e) {
        if (e == 2) end(NO_KEY, Lang.t("На приладі телефон забуто. Додай його знову", "The device has forgotten the phone. Add it again"));
        else if (e == 3) end(WINDOW_CLOSED, Lang.t("На приладі закрите вікно «Додати телефон»", "The window “Add phone” is closed on the device"));
        else if (e == 4) end(BAD_CODE, Lang.t("Код не збігся. На екрані вже новий", "The code did not match. There is a new one on the screen"));
        else if (e == 5 && code >= 0) end(BAD_CODE, Lang.t("Код не підійшов. Спробуй новий з екрана", "The code is wrong. Try the new one from the screen"));
        else if (e == 5 && state == LOGIN) end(NO_KEY, Lang.t("Прилад не знає цього телефону. Додай його знову", "The device does not know this phone. Add it again"));
        else if (e == 7) end(WINDOW_OPEN, Lang.t("На приладі відкрите «Додати телефон». Закрий його або введи код", "“Add phone” is open on the device. Close it or enter the code"));
        else end(LOST, Lang.t("Прилад розірвав зв'язок", "The device closed the connection"));
    }

    private void login() {
        state = LOGIN;
        sp = rnd(16);
        send(cat(b(0x20), sp));
    }

    private byte[] promise(byte[] nonce, byte[] a, byte[] b2) { return hmac(nonce, cat(s("S1BW-c"), a, b2, b(0x80 | (code >> round & 1)))); }

    private void commit() {
        np = rnd(16);
        state = COMMIT;
        send(cat(b(0x11, round), promise(np, pkp, pkd)));
    }

    /** datapoints to be written, made with number() and the like; they wait for the answer to the last command. A command is never repeated by itself. */
    public boolean write(byte[] points) {
        if (state != IN) return false;
        todo.add(points);
        work();
        return true;
    }

    private void work() { if (asked == 0 && !todo.isEmpty()) say(1, todo.poll()); }

    private void say(int cmd, byte[] d) {
        request = request % 255 + 1;
        asked = request;
        askedAt = spoken = now;
        byte[] head = b(0x30, sent >> 24, sent >> 16, sent >> 8, sent);
        send(cat(head, seal(tx, sent++, head, cat(b(cmd, request), d))));
    }

    /** type: 1 yes or no, 2 number, 4 choice */
    public static byte[] point(int id, int type, long v) {
        return type == 2 ? b(id, 2, 0, 4, (int) (v >> 24), (int) (v >> 16), (int) (v >> 8), (int) v) : b(id, type, 0, 1, (int) v);
    }
    public static byte[] raw(int id, byte[] d) { return cat(b(id, 0, 0, d.length), d); }

    private void opened(byte[] m) {
        byte[] head = Arrays.copyOf(m, 5), ct = Arrays.copyOfRange(m, 5, m.length - 16);
        int n = (m[1] & 255) << 24 | (m[2] & 255) << 16 | (m[3] & 255) << 8 | m[4] & 255;
        if (n != got || !same(tag(rx, n, head, ct), Arrays.copyOfRange(m, m.length - 16, m.length))) { end(LOST, Lang.t("Повідомлення не пройшло перевірку", "A message did not pass the check")); return; }
        byte[] d = crypt(rx, n, ct);
        got++;
        if (d[0] == (byte) 0x81) {
            if ((d[1] & 255) != asked) return;
            asked = 0;
            int[] r = new int[d.length - 2];
            for (int i = 0; i < r.length; i++) r[i] = d[i + 2] & 255;
            if (r.length > 0) out.result(r);
            work();
            return;
        }
        if (d[0] != (byte) 0x82) return;
        TreeSet<Integer> fresh = new TreeSet<>();
        for (int i = 2; i + 4 <= d.length; ) {
            int id = d[i] & 255, type = d[i + 1], l = (d[i + 2] & 255) << 8 | d[i + 3] & 255;
            byte[] v = Arrays.copyOfRange(d, i + 4, i + 4 + l);
            if (type == 3) all.put(id, new String(v, StandardCharsets.UTF_8));
            else if (type != 0) all.put(id, new BigInteger(1, v).longValue());
            fresh.add(id);
            i += 4 + l;
        }
        out.values(all, fresh);
    }

    private void end(int reason, String why) {
        if (state == OVER) return;
        state = OVER;
        out.end(reason, why);
    }

    private void send(byte[] m) {
        for (int i = 0, k = 0; i < m.length; i += part, k++) {
            int l = Math.min(part, m.length - i);
            byte[] p = new byte[l + 1];
            p[0] = (byte) (k | (k == 0 ? 0x80 : 0) | (i + l == m.length ? 0x40 : 0));
            System.arraycopy(m, i, p, 1, l);
            out.part(p);
        }
    }

    // ---- sums
    private static boolean same(byte[] a, byte[] b) { return java.security.MessageDigest.isEqual(a, b); }
    private byte[] rnd(int n) { byte[] b = new byte[n]; random.nextBytes(b); return b; }
    static byte[] s(String t) { return t.getBytes(StandardCharsets.US_ASCII); }
    static byte[] b(int... v) { byte[] r = new byte[v.length]; for (int i = 0; i < v.length; i++) r[i] = (byte) v[i]; return r; }
    static byte[] cat(byte[]... p) {
        ByteArrayOutputStream o = new ByteArrayOutputStream();
        for (byte[] x : p) o.write(x, 0, x.length);
        return o.toByteArray();
    }
    static String hex(byte[] p) { StringBuilder o = new StringBuilder(); for (byte x : p) o.append(String.format("%02x", x & 255)); return o.toString(); }

    static byte[] hmac(byte[] key, byte[] m) {
        try {
            Mac h = Mac.getInstance("HmacSHA256");
            h.init(new SecretKeySpec(key, "HmacSHA256"));
            return h.doFinal(m);
        } catch (java.security.GeneralSecurityException e) { throw new IllegalStateException(e); }
    }

    static byte[] hkdf(byte[] salt, byte[] ikm, byte[] info) {
        byte[] p = hmac(salt, ikm), a = hmac(p, cat(info, b(1)));
        return cat(a, hmac(p, cat(a, info, b(2))));
    }

    static BigInteger little(byte[] p, int from, int n) { byte[] r = new byte[n]; for (int i = 0; i < n; i++) r[n - 1 - i] = p[from + i]; return new BigInteger(1, r); }
    static byte[] bytes(BigInteger v, int n) { byte[] r = new byte[n]; for (int i = 0; i < n; i++) r[i] = v.shiftRight(8 * i).byteValue(); return r; }

    static byte[] x25519(byte[] secret, byte[] point) {
        BigInteger P = BigInteger.ONE.shiftLeft(255).subtract(BigInteger.valueOf(19)), a24 = BigInteger.valueOf(121665);
        byte[] k = secret.clone();
        k[0] &= (byte) 248;
        k[31] = (byte) (k[31] & 127 | 64);
        BigInteger x1 = little(point, 0, 32).clearBit(255), x2 = BigInteger.ONE, z2 = BigInteger.ZERO, x3 = x1, z3 = BigInteger.ONE;
        for (int i = 254; i >= 0; i--) {
            boolean one = (k[i >> 3] >> (i & 7) & 1) != 0;
            BigInteger t;
            if (one) { t = x2; x2 = x3; x3 = t; t = z2; z2 = z3; z3 = t; }
            BigInteger a = x2.add(z2), b = x2.subtract(z2), aa = a.multiply(a).mod(P), bb = b.multiply(b).mod(P), e = aa.subtract(bb);
            BigInteger da = x3.subtract(z3).multiply(a).mod(P), cb = x3.add(z3).multiply(b).mod(P);
            x3 = da.add(cb).pow(2).mod(P);
            z3 = da.subtract(cb).pow(2).multiply(x1).mod(P);
            x2 = aa.multiply(bb).mod(P);
            z2 = e.multiply(aa.add(a24.multiply(e))).mod(P);
            if (one) { t = x2; x2 = x3; x3 = t; t = z2; z2 = z3; z3 = t; }
        }
        return bytes(x2.multiply(z2.modPow(P.subtract(BigInteger.valueOf(2)), P)).mod(P), 32);
    }

    static byte[] chacha(byte[] key, int block, int num) {
        int[] s = {0x61707865, 0x3320646e, 0x79622d32, 0x6b206574, 0, 0, 0, 0, 0, 0, 0, 0, block, 0, 0, Integer.reverseBytes(num)};
        for (int i = 0; i < 32; i++) s[4 + i / 4] |= (key[i] & 255) << 8 * (i & 3);
        int[] x = s.clone();
        for (int i = 0; i < 10; i++) {
            for (int j = 0; j < 4; j++) quarter(x, j, 4 + j, 8 + j, 12 + j);
            for (int j = 0; j < 4; j++) quarter(x, j, 4 + (j + 1 & 3), 8 + (j + 2 & 3), 12 + (j + 3 & 3));
        }
        byte[] r = new byte[64];
        for (int i = 0; i < 64; i++) r[i] = (byte) (x[i / 4] + s[i / 4] >> 8 * (i & 3));
        return r;
    }

    private static void quarter(int[] x, int a, int b, int c, int d) {
        x[a] += x[b]; x[d] = Integer.rotateLeft(x[d] ^ x[a], 16);
        x[c] += x[d]; x[b] = Integer.rotateLeft(x[b] ^ x[c], 12);
        x[a] += x[b]; x[d] = Integer.rotateLeft(x[d] ^ x[a], 8);
        x[c] += x[d]; x[b] = Integer.rotateLeft(x[b] ^ x[c], 7);
    }

    static byte[] crypt(byte[] key, int num, byte[] d) {
        byte[] r = d.clone(), k = null;
        for (int i = 0; i < d.length; i++) { if ((i & 63) == 0) k = chacha(key, 1 + i / 64, num); r[i] ^= k[i & 63]; }
        return r;
    }

    static byte[] tag(byte[] key, int num, byte[] aad, byte[] ct) {
        byte[] k = chacha(key, 0, num);
        BigInteger P = BigInteger.ONE.shiftLeft(130).subtract(BigInteger.valueOf(5)), h = BigInteger.ZERO;
        BigInteger r = little(k, 0, 16).and(new BigInteger("0ffffffc0ffffffc0ffffffc0fffffff", 16));
        byte[] m = cat(aad, new byte[-aad.length & 15], ct, new byte[-ct.length & 15], bytes(BigInteger.valueOf(aad.length), 8), bytes(BigInteger.valueOf(ct.length), 8));
        for (int i = 0; i < m.length; i += 16) h = h.add(little(m, i, 16).setBit(128)).multiply(r).mod(P);
        return bytes(h.add(little(k, 16, 16)), 16);
    }

    static byte[] seal(byte[] key, int num, byte[] aad, byte[] d) { byte[] c = crypt(key, num, d); return cat(c, tag(key, num, aad, c)); }
}
