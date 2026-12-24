package ua.s1bw.app;

import java.util.*;

/** For t_app2.py: the phone is this program, the device is the model. Not a part of the APK. */
public class Bench implements Core.Out {
    static long now;
    public static void main(String[] a) {
        Scanner s = new Scanner(System.in);
        Core c = null;
        while (s.hasNext()) {
            String w = s.next();
            if (w.equals("start")) { now = s.nextLong(); int mtu = s.nextInt(); String k = s.next(); c = new Core(new Bench(), mtu, k.equals("-") ? null : unhex(k), s.nextInt(), now); c.start(); }
            if (w.equals("n")) { now = s.nextLong(); c.notified(unhex(s.next()), now); }
            if (w.equals("tick")) { now = s.nextLong(); c.tick(now); }
            if (w.equals("set")) { int n = s.nextInt(); byte[] p = new byte[0]; while (n-- > 0) p = Core.cat(p, Core.point(s.nextInt(), s.nextInt(), s.nextLong())); System.out.println("q " + c.write(p)); }
            if (w.equals("raw")) System.out.println("q " + c.write(Core.raw(s.nextInt(), unhex(s.next()))));
            System.out.println(".");
            System.out.flush();
        }
    }
    static byte[] unhex(String t) { byte[] r = new byte[t.length() / 2]; for (int i = 0; i < r.length; i++) r[i] = (byte) Integer.parseInt(t.substring(2 * i, 2 * i + 2), 16); return r; }
    public void part(byte[] p) { System.out.println("w " + Core.hex(p)); }
    public void paired(byte[] k) { System.out.println("k " + Core.hex(k)); }
    public void entered() { System.out.println("i"); }
    public void values(TreeMap<Integer, Object> v, Set<Integer> f) { System.out.println("v " + v); }
    public void result(int[] r) { System.out.println("r " + Arrays.toString(r)); }
    public void end(int reason, String why) { System.out.println("e " + reason + " " + why); }
}
