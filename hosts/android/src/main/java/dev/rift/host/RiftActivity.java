package dev.rift.host;

import org.libsdl.app.SDLActivity;

public final class RiftActivity extends SDLActivity {
    @Override
    public void finish() {
        // SDL's main thread calls finish() when onDestroy stops it. During a
        // configuration change Android is already replacing this activity.
        // Finishing the old instance also closes the replacement.
        if (!isChangingConfigurations()) {
            super.finish();
        }
    }
}
