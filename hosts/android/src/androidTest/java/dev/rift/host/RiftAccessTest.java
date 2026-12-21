package dev.rift.host;

import android.accessibilityservice.AccessibilityServiceInfo;
import android.app.Activity;
import android.app.Instrumentation;
import android.app.UiAutomation;
import android.content.Intent;
import android.graphics.Rect;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.accessibility.AccessibilityNodeInfo;

/** Run the default example with actual platform requests, without injecting a tap. */
public final class RiftAccessTest extends Instrumentation {
    private UiAutomation service;

    @Override public void onCreate(Bundle arguments) {
        super.onCreate(arguments);
        start();
    }

    private AccessibilityNodeInfo find(String name, boolean exact) {
        AccessibilityNodeInfo root = service.getRootInActiveWindow();
        if (root != null) {
            for (AccessibilityNodeInfo node : root.findAccessibilityNodeInfosByText(name)) {
                CharSequence text = node.getContentDescription();
                if (text != null && (exact ? name.contentEquals(text) : text.toString().contains(name))) {
                    return node;
                }
            }
        }
        return null;
    }

    private AccessibilityNodeInfo await(String name, boolean exact) {
        long deadline = SystemClock.uptimeMillis() + 12000;
        do {
            AccessibilityNodeInfo node = find(name, exact);
            if (node != null && node.isVisibleToUser()) return node;
            SystemClock.sleep(60);
        } while (SystemClock.uptimeMillis() < deadline);
        throw new AssertionError("Missing accessible element " + name);
    }

    private static void require(boolean ok, String message) {
        if (!ok) throw new AssertionError(message);
    }

    private AccessibilityNodeInfo activate(String name) {
        AccessibilityNodeInfo node = await(name, true);
        Rect box = new Rect();
        node.getBoundsInScreen(box);
        require(!box.isEmpty() && node.isEnabled() && node.isClickable(), "Unavailable " + name);
        require(node.performAction(AccessibilityNodeInfo.ACTION_CLICK), "Failed to activate " + name);
        return node;
    }

    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            service = getUiAutomation();
            // Android accepts accessibility focus requests while a service
            // is exploring by touch. Register for this instrumentation only.
            AccessibilityServiceInfo info = service.getServiceInfo();
            info.flags |= AccessibilityServiceInfo.FLAG_REQUEST_TOUCH_EXPLORATION_MODE;
            service.setServiceInfo(info);
            Intent launch = getTargetContext().getPackageManager()
                    .getLaunchIntentForPackage(getTargetContext().getPackageName());
            require(launch != null, "Missing launcher");
            startActivitySync(launch);
            await("Warden health 180", false);
            AccessibilityNodeInfo bag = await("Open inventory", true);
            require("android.widget.Button".contentEquals(bag.getClassName()), "Missing button role");
            require(bag.isAccessibilityFocused() ||
                    bag.performAction(AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS), "Cannot focus");
            activate("Open inventory");
            AccessibilityNodeInfo ring = await("Oathkeeper", true);
            require(ring.isChecked() && ring.isCheckable(), "Missing selected state");
            require(!bag.performAction(AccessibilityNodeInfo.ACTION_CLICK), "Obsolete action survived");
            await("+9 strike damage", false);
            activate("Equip");
            require(!await("Equipped", true).isEnabled(), "Equipped action is still enabled");
            activate("Close inventory");
            activate("Ward");
            await("Ward will block", false);
            require(!await("Ward", true).isEnabled(), "Second ward was enabled");
            activate("Ember");
            // Oathkeeper adds 9 to Ember's 36 and each Strike's 16.
            await("Warden health 135. Aster health 86", false);
            for (int health : new int[] {110, 85, 60, 35, 10, 0}) {
                activate("Strike");
                await(health == 0 ? "Warden defeated" : "Warden health " + health + ".", false);
            }
            require(!await("Strike", true).isEnabled(), "Strike allowed after victory");
            activate("Open chest");
            await("sunstone", false);
            activate("Play again");
            await("Defeat the Warden.", false);
            result.putString("result", "Android accessibility actions, roles, status and restart passed");
            finish(Activity.RESULT_OK, result);
        } catch (Throwable failure) {
            result.putString("failure", failure.toString());
            finish(Activity.RESULT_CANCELED, result);
        }
    }
}
