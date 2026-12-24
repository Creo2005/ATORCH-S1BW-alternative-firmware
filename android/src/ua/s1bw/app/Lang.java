package ua.s1bw.app;

/** The texts of the Java part stand in both languages side by side; the texts of the page are in assets/index.html and assets/en.json. Knows nothing about Android. */
final class Lang {
    static volatile boolean en;
    static String t(String uk, String english) { return en ? english : uk; }
}
