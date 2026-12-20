package org.ax8.tracker;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.graphics.drawable.Icon;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.os.IBinder;

/** Keeps audio running while the app is in the background and offers play/stop on the lock screen. */
public final class PlaybackService extends Service {
    private static final String CHANNEL = "playback", TOGGLE = "toggle";
    // Main thread only. Stopping a service that was asked to go foreground but has not done so yet crashes
    // the app, so a stop that arrives early is remembered and carried out once startForeground has run.
    private static boolean wanted, foreground;
    private MediaSession session;

    static void start(Context c) { wanted = true; c.startForegroundService(new Intent(c, PlaybackService.class)); }

    static void stop(Context c) { wanted = false; if (foreground) c.stopService(new Intent(c, PlaybackService.class)); }

    @Override
    public void onCreate() {
        super.onCreate();
        getSystemService(NotificationManager.class).createNotificationChannel(new NotificationChannel(CHANNEL, "Playback", NotificationManager.IMPORTANCE_LOW));
        session = new MediaSession(this, "AX8");
        session.setCallback(new MediaSession.Callback() {
            @Override public void onPlay() { set(1); }
            @Override public void onPause() { set(0); }
            @Override public void onStop() { set(0); }
        });
        session.setActive(true);
    }

    private void set(int op) { Native.transport(op); refresh(); }

    @Override
    public int onStartCommand(Intent i, int flags, int id) {
        if (i != null && TOGGLE.equals(i.getAction())) Native.transport(2);
        refresh();
        foreground = true;
        if (!wanted) stopSelf();
        return START_NOT_STICKY;
    }

    private void refresh() {
        boolean p = Native.playing();
        session.setMetadata(new MediaMetadata.Builder().putString(MediaMetadata.METADATA_KEY_TITLE, Native.title()).putString(MediaMetadata.METADATA_KEY_ARTIST, "AX8 Tracker").build());
        session.setPlaybackState(new PlaybackState.Builder().setActions(PlaybackState.ACTION_PLAY | PlaybackState.ACTION_PAUSE | PlaybackState.ACTION_PLAY_PAUSE | PlaybackState.ACTION_STOP).setState(p ? PlaybackState.STATE_PLAYING : PlaybackState.STATE_PAUSED, PlaybackState.PLAYBACK_POSITION_UNKNOWN, p ? 1f : 0f).build());
        PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP), PendingIntent.FLAG_IMMUTABLE);
        PendingIntent tog = PendingIntent.getService(this, 1, new Intent(this, PlaybackService.class).setAction(TOGGLE), PendingIntent.FLAG_IMMUTABLE);
        Notification n = new Notification.Builder(this, CHANNEL).setSmallIcon(R.drawable.ic_launcher_fg).setContentTitle(Native.title()).setContentText(p ? "Playing" : "Stopped").setContentIntent(open).setOngoing(p)
                .addAction(new Notification.Action.Builder(Icon.createWithResource(this, p ? android.R.drawable.ic_media_pause : android.R.drawable.ic_media_play), p ? "Stop" : "Play", tog).build())
                .setStyle(new Notification.MediaStyle().setMediaSession(session.getSessionToken()).setShowActionsInCompactView(0)).build();
        startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
    }

    @Override
    public void onTaskRemoved(Intent i) { Native.transport(0); Native.audio(false); wanted = false; stopSelf(); }

    @Override
    public void onDestroy() { foreground = false; session.release(); super.onDestroy(); }

    @Override
    public IBinder onBind(Intent i) { return null; }
}
