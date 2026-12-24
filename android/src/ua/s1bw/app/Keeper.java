package ua.s1bw.app;

import android.app.*;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.*;
import java.util.Locale;

/** Keeps the program alive while a recording goes on, and shows that in the notifications */
public class Keeper extends Service {
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Runnable show = new Runnable() { public void run() {
        ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).notify(1, note());
        ui.postDelayed(this, 10000);
    } };

    @Override public IBinder onBind(Intent i) { return null; }

    @Override public int onStartCommand(Intent i, int flags, int id) {
        ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).createNotificationChannel(new NotificationChannel("rec", Lang.t("Запис показів", "Recording"), NotificationManager.IMPORTANCE_LOW));
        try {
            if (Build.VERSION.SDK_INT >= 29) startForeground(1, note(), ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE); else startForeground(1, note());
        } catch (RuntimeException e) { stopSelf(); return START_NOT_STICKY; }
        ui.removeCallbacks(show);
        ui.postDelayed(show, 10000);
        return START_NOT_STICKY;
    }

    private Notification note() {
        Device d = Device.get(this);
        long s = d.rec == null ? 0 : (System.currentTimeMillis() - d.rec.start) / 1000;
        String t = String.format(Locale.ROOT, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
        double w = d.num(19, 100);
        t += d.state.equals("on") ? Double.isNaN(w) ? "" : String.format(Locale.ROOT, Lang.t(" · %.1f Вт", " · %.1f W"), w) : Lang.t(" · немає зв'язку, під'єднуюся", " · no connection, reconnecting");
        return new Notification.Builder(this, "rec").setSmallIcon(R.drawable.ic_note).setContentTitle(Lang.t("Запис показів триває", "Recording is on")).setContentText(t).setOngoing(true).setOnlyAlertOnce(true)
            .setContentIntent(PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class), PendingIntent.FLAG_IMMUTABLE)).build();
    }

    @Override public void onDestroy() { ui.removeCallbacksAndMessages(null); super.onDestroy(); }
}
