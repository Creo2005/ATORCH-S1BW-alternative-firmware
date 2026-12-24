package ua.s1bw.app;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.webkit.*;
import android.widget.Toast;
import java.io.File;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.*;
import org.json.*;

/** The window: the page assets/index.html and the bridge between it and Device. The page has no access to the network. */
@SuppressWarnings("deprecation")
public class MainActivity extends Activity implements Device.Listener {
    private WebView web;
    private Device dev;
    private boolean loaded, english;
    private String saving;
    private static final HashMap<String, JSONObject> sums = new HashMap<>();

    @SuppressLint({"SetJavaScriptEnabled", "AddJavascriptInterface"})
    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        dev = Device.get(this);
        if (saved != null) saving = saved.getString("saving");
        web = new WebView(this);
        web.setBackgroundColor(Color.rgb(26, 34, 45));
        web.setOverScrollMode(WebView.OVER_SCROLL_NEVER);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setTextZoom(100);
        s.setAllowFileAccess(false);
        s.setAllowContentAccess(false);
        web.addJavascriptInterface(new Bridge(), "A");
        web.setWebViewClient(new WebViewClient() {
            @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) { return true; }
            @Override public boolean onRenderProcessGone(WebView v, RenderProcessGoneDetail d) { loaded = false; web = null; recreate(); return true; }
        });
        page("");
        setContentView(web);
    }

    /** the page of the chosen language, open at the given tab */
    private void page(String tab) {
        english = Lang.en;
        loaded = false;
        web.loadUrl("file:///android_asset/" + (english ? "en" : "uk") + ".html" + (tab.isEmpty() ? "" : "#" + tab));
    }
    private void speak() { dev.speak(); if (web != null && english != Lang.en) page(""); }                       // the language of the phone may have changed
    @Override public void onConfigurationChanged(Configuration c) { super.onConfigurationChanged(c); speak(); }

    @Override protected void onSaveInstanceState(Bundle b) { super.onSaveInstanceState(b); b.putString("saving", saving); }
    @Override protected void onStart() { super.onStart(); speak(); dev.listener = this; if (loaded) all(); dev.seen(true); }
    @Override protected void onStop() { if (dev.listener == this) dev.listener = null; dev.seen(false); super.onStop(); }
    @Override protected void onDestroy() { if (web != null) web.destroy(); web = null; super.onDestroy(); }
    @Override public void onBackPressed() {
        if (web == null || !loaded) { super.onBackPressed(); return; }
        web.evaluateJavascript("back()", new ValueCallback<String>() { public void onReceiveValue(String r) { if (!"true".equals(r)) moveTaskToBack(true); } });
    }

    private void js(String f, Object arg) { if (loaded && web != null) web.evaluateJavascript(f + "(" + (arg instanceof String ? JSONObject.quote((String) arg) : arg) + ")", null); }

    // ---- from Device
    private void all() { js("hist", history()); recording(); values(null); state(); }
    @Override public void state() {
        try { js("state", new JSONObject().put("s", dev.state).put("n", dev.note).put("k", dev.key() != null).put("l", dev.language())); } catch (JSONException ignored) { }
    }
    @Override public void values(Set<Integer> fresh) {
        JSONObject o = new JSONObject();
        try { for (Map.Entry<Integer, Object> e : dev.values.entrySet()) if (fresh == null || fresh.contains(e.getKey())) o.put("" + e.getKey(), e.getValue()); } catch (JSONException ignored) { }
        js("values", o);
        if (dev.rec != null) js("running", sum(dev.rec));
    }
    @Override public void result(int[] codes) { JSONArray a = new JSONArray(); for (int c : codes) a.put(c); js("result", a); }
    @Override public void recording() { js("running", dev.rec == null ? "" : sum(dev.rec)); }

    private JSONArray history() {
        JSONArray a = new JSONArray();
        for (double[] h : dev.history) {
            JSONArray p = new JSONArray();
            for (double x : h) p.put(Double.isNaN(x) ? JSONObject.NULL : (Object) x);
            a.put(p);
        }
        return a;
    }
    private static JSONObject sum(Rec r) {
        try { return new JSONObject().put("id", r.file.getName()).put("n", r.name).put("t0", r.start).put("t1", r.end).put("c", r.count).put("wh", r.wh).put("avg", r.average()).put("max", r.max).put("cost", r.cost); }
        catch (JSONException e) { return new JSONObject(); }
    }

    private void toast(final String s) { runOnUiThread(new Runnable() { public void run() { js("toast", s); } }); }

    /** called by the page; it comes on another thread */
    private final class Bridge {
        private void ui(Runnable r) { runOnUiThread(r); }
        @JavascriptInterface public void ready() { ui(new Runnable() { public void run() { loaded = true; all(); } }); }
        @JavascriptInterface public void send(final String json) { ui(new Runnable() { public void run() {
            try {
                JSONArray a = new JSONArray(json);
                byte[] p = new byte[0];
                for (int i = 0; i < a.length(); i++) { JSONArray x = a.getJSONArray(i); p = Core.cat(p, Core.point(x.getInt(0), x.getInt(1), x.getLong(2))); }
                if (!dev.write(p)) js("toast", Lang.t("Немає зв'язку з приладом", "No connection with the device"));
            } catch (JSONException ignored) { }
        } }); }
        @JavascriptInterface public void time() { ui(new Runnable() { public void run() { if (!dev.time()) js("toast", Lang.t("Немає зв'язку з приладом", "No connection with the device")); } }); }
        @JavascriptInterface public void pair(final int code) { ui(new Runnable() { public void run() { dev.pair(code); } }); }
        @JavascriptInterface public void language(final int l, final String tab) { ui(new Runnable() { public void run() { dev.language(l); if (english != Lang.en) page(tab.matches("[a-z]*") ? tab : ""); else state(); } }); }
        @JavascriptInterface public void retry() { ui(new Runnable() { public void run() { dev.begin(); } }); }
        @JavascriptInterface public void allow() { ui(new Runnable() { public void run() { requestPermissions(Device.permissions(), 1); } }); }
        /** the permission is asked for before the code is typed, so that the code does not grow old */
        @JavascriptInterface public void prepare() { ui(new Runnable() { public void run() { if (!dev.allowed()) requestPermissions(Device.permissions(), 4); } }); }
        @JavascriptInterface public void bluetooth() { ui(new Runnable() { public void run() {
            try { startActivity(new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)); } catch (RuntimeException e) { try { startActivity(new Intent(Settings.ACTION_BLUETOOTH_SETTINGS)); } catch (RuntimeException ignored) { } }
        } }); }
        @JavascriptInterface public void record(final String name) { ui(new Runnable() { public void run() {
            String e = dev.record(name);
            if (e != null) js("toast", e);
            else if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, 2);
        } }); }
        @JavascriptInterface public void recordEnd() { ui(new Runnable() { public void run() { dev.recordEnd(); } }); }
        /** the finished recordings, the newest first; answers with records([...]) */
        @JavascriptInterface public void records() {
            final String now = dev.rec == null ? "" : dev.rec.file.getName();
            new Thread() { public void run() {
                File[] f = dev.folder().listFiles();
                final JSONArray a = new JSONArray();
                if (f != null) {
                    Arrays.sort(f, Collections.<File>reverseOrder());
                    for (File x : f) if (!x.getName().equals(now)) try {
                        JSONObject o;
                        synchronized (sums) { o = sums.get(x.getName()); if (o == null) sums.put(x.getName(), o = sum(Rec.open(x))); }
                        a.put(o);
                    } catch (Exception ignored) { }
                }
                Bridge.this.ui(new Runnable() { public void run() { js("records", a); } });
            } }.start();
        }
        @JavascriptInterface public void save(final String id) { ui(new Runnable() { public void run() {
            final File f = file(id);
            if (f == null) return;
            saving = id;
            String n = "S1BW " + new SimpleDateFormat("yyyy-MM-dd HH-mm", Locale.ROOT).format(new Date(Long.parseLong(id.replace(".csv", ""))));
            try { String s = Rec.open(f).name; if (!s.isEmpty()) n = s.replaceAll("[\\\\/:*?\"<>|]", " ") + " " + n.substring(5); } catch (Exception ignored) { }
            Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet").putExtra(Intent.EXTRA_TITLE, n + ".xlsx");
            try { startActivityForResult(i, 3); } catch (RuntimeException e) { js("toast", Lang.t("У телефоні немає програми для збереження файлів", "The phone has no app for saving files")); }
        } }); }
        @JavascriptInterface public void remove(String id) { File f = file(id); if (f != null) f.delete(); records(); }
    }
    private File file(String id) { return id.matches("[0-9]+\\.csv") && new File(dev.folder(), id).isFile() ? new File(dev.folder(), id) : null; }

    @Override public void onRequestPermissionsResult(int request, String[] p, int[] r) {
        if (request != 1) return;
        if (!dev.allowed() && p.length > 0 && !shouldShowRequestPermissionRationale(p[0]) && r.length > 0)      // refused for good: only the settings of the phone help
            startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", getPackageName(), null)));
        else dev.begin();
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (request != 3 || result != RESULT_OK || data == null || data.getData() == null || saving == null) return;
        final Uri u = data.getData();
        final File f = file(saving);
        saving = null;
        if (f == null) return;
        if (dev.rec != null && dev.rec.file.equals(f)) try { dev.rec.flush(); } catch (Exception ignored) { }
        toast(Lang.t("Зберігаю…", "Saving…"));
        new Thread() { public void run() {
            try (OutputStream o = getContentResolver().openOutputStream(u, "w")) { Rec.open(f).excel(o, TimeZone.getDefault()); toast(Lang.t("Файл для Excel збережено", "The file for Excel is saved")); }
            catch (Exception e) { toast(Lang.t("Не вдалося зберегти: ", "Could not save: ") + e.getMessage()); }
        } }.start();
    }
}
