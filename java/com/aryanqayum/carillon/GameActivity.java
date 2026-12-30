// CARILLON - created by Aryan Qayum, indie developer.
// The game itself is native (src/). This class only keeps the screen on, hides the system bars and asks for 60 Hz.
package com.aryanqayum.carillon;

import android.app.NativeActivity;
import android.content.pm.ApplicationInfo;
import android.media.AudioManager;
import android.os.Build;
import android.os.Bundle;
import android.system.Os;
import android.view.View;
import android.view.WindowManager;

public class GameActivity extends NativeActivity {
    @Override
    protected void onCreate(Bundle saved) {
        // Test options, only in debuggable builds: adb shell am start ... --es args "--mission 4"
        String args = getIntent().getStringExtra("args");
        if (args != null && (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) {
            try { Os.setenv("CARILLON_ARGS", args, true); } catch (Exception e) { /* start normally */ }
        }
        WindowManager.LayoutParams p = getWindow().getAttributes();
        p.flags |= WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON;
        p.preferredRefreshRate = 60;
        if (Build.VERSION.SDK_INT >= 28) p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        getWindow().setAttributes(p);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        super.onCreate(saved);
        hideBars();
    }

    @Override
    public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) hideBars();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy(); // waits for the game thread, which has saved by now
        System.exit(0);    // the next start gets fresh native state
    }

    @SuppressWarnings("deprecation") // the newer call needs Android 11
    private void hideBars() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
}
