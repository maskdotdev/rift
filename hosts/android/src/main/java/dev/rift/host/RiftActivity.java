package dev.rift.host;

import android.view.ViewGroup;

import org.libsdl.app.SDLActivity;

public final class RiftActivity extends SDLActivity {
    private RiftAccessibility overlay;
    private byte[] nextFrame, nextStatus;
    private int nextToken;

    static native boolean riftAction(int token, int index, boolean press);

    // Called from SDL's thread. A single posted update reads the latest
    // complete frame, even if the UI thread was busy for several frames.
    private synchronized void riftAccessibility(int token, byte[] frame, byte[] status) {
        boolean queued = nextFrame != null;
        nextFrame = frame;
        nextStatus = status;
        nextToken = token;
        if (!queued) runOnUiThread(this::presentControls);
    }

    private void presentControls() {
        byte[] frame, status;
        int token;
        synchronized (this) {
            frame = nextFrame;
            status = nextStatus;
            token = nextToken;
            nextFrame = nextStatus = null;
        }
        if (isFinishing() || isDestroyed() || mLayout == null || mLayout.getContext() != this) return;
        if (overlay == null) {
            overlay = new RiftAccessibility(this);
            mLayout.addView(overlay, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
        }
        overlay.update(token, frame, status);
    }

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
