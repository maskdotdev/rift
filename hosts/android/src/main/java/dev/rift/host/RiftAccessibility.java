package dev.rift.host;

import android.content.Context;
import android.graphics.RectF;
import android.os.Build;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeInfo;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.RadioButton;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.nio.charset.StandardCharsets;
import java.util.HashMap;

/** Transparent, stable native controls. Drawing and ordinary input stay with SDL. */
final class RiftAccessibility extends ViewGroup {
    private HashMap<String, Target> controls = new HashMap<>();
    private final View status;
    private String lastFocus = "";
    private Target nextFocus;
    private boolean following;

    RiftAccessibility(Context context) {
        super(context);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        status = new View(context);
        status.setId(generateViewId());
        status.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
        status.setAccessibilityLiveRegion(ACCESSIBILITY_LIVE_REGION_POLITE);
        addView(status);
    }

    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        // Do not take SDL's pointer stream. Accessibility exploration uses hover.
        return false;
    }

    private final class Target extends View {
        private int token, index;
        private RectF bounds;
        private boolean checkable;
        private String role;

        Target() {
            super(RiftAccessibility.this.getContext());
            setId(generateViewId());
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
        }

        @Override public CharSequence getAccessibilityClassName() {
            return role;
        }

        @SuppressWarnings("deprecation") // The boolean overload is required through Android 15.
        @Override public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo node) {
            super.onInitializeAccessibilityNodeInfo(node);
            node.setCheckable(checkable);
            if (!checkable) return;
            if (Build.VERSION.SDK_INT >= 36) {
                node.setChecked(isSelected() ? AccessibilityNodeInfo.CHECKED_STATE_TRUE
                        : AccessibilityNodeInfo.CHECKED_STATE_FALSE);
            } else {
                node.setChecked(isSelected());
            }
        }

        private boolean request(boolean press) {
            return isEnabled() && isAttachedToWindow() && hasWindowFocus()
                    && RiftActivity.riftAction(token, index, press);
        }

        @Override public boolean performClick() {
            if (!request(true)) return false;
            sendAccessibilityEvent(AccessibilityEvent.TYPE_VIEW_CLICKED);
            return true;
        }

        @Override public boolean performAccessibilityAction(int action, Bundle arguments) {
            if (action == AccessibilityNodeInfo.ACTION_CLICK) return performClick();
            boolean handled = super.performAccessibilityAction(action, arguments);
            if (handled && action == AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS && !following) {
                request(false);
            }
            return handled;
        }
    }

    private static final class Item {
        final String id, label, role;
        final boolean selected, enabled;
        final RectF bounds;

        Item(JSONObject c, JSONArray screen) throws JSONException {
            id = c.getString("id");
            label = c.getString("label");
            role = c.getString("role");
            enabled = c.getBoolean("actionable");
            selected = c.getBoolean("selected");
            JSONArray rect = c.getJSONArray("rect_px");
            double w = screen.getDouble(2), h = screen.getDouble(3);
            double x = rect.getDouble(0) - screen.getDouble(0);
            double y = rect.getDouble(1) - screen.getDouble(1);
            bounds = new RectF((float) (x / w), (float) (y / h),
                    (float) ((x + rect.getDouble(2)) / w), (float) ((y + rect.getDouble(3)) / h));
        }
    }

    void update(int token, byte[] data, byte[] feedback) {
        final Item[] items;
        final String focus;
        try {
            // Decode the complete frame before changing the view hierarchy.
            JSONObject frame = new JSONObject(new String(data, StandardCharsets.UTF_8));
            JSONArray screen = frame.getJSONArray("bounds_px");
            JSONArray list = frame.getJSONArray("controls");
            items = new Item[list.length()];
            for (int i = 0; i < items.length; i++) items[i] = new Item(list.getJSONObject(i), screen);
            focus = frame.getBoolean("navigation") ? frame.getString("focus") : "";
        } catch (JSONException invalid) {
            return;
        }
        String message = new String(feedback, StandardCharsets.UTF_8);
        status.setVisibility(message.isEmpty() ? GONE : VISIBLE);
        if (!message.equals(status.getContentDescription())) status.setContentDescription(message);

        HashMap<String, Target> current = new HashMap<>();
        int previous = message.isEmpty() ? NO_ID : status.getId();
        for (int i = 0; i < items.length; ++i) {
            Item item = items[i];
            Target view = controls.remove(item.id);
            if (view == null) view = new Target();
            view.token = token;
            view.index = i;
            view.bounds = item.bounds;
            boolean option = item.role.equals("tab") || item.role.equals("item");
            view.checkable = option || item.role.equals("toggle");
            view.role = (option ? RadioButton.class : view.checkable ? CheckBox.class : Button.class).getName();
            if (!item.label.equals(view.getContentDescription())) view.setContentDescription(item.label);
            view.setSelected(item.selected);
            view.setEnabled(item.enabled);
            view.setClickable(item.enabled);
            view.setAccessibilityTraversalAfter(previous);
            previous = view.getId();
            if (view.getParent() == null) addView(view);
            current.put(item.id, view);
        }
        for (Target old : controls.values()) removeView(old);
        controls = current;
        nextFocus = !focus.equals(lastFocus) ? controls.get(focus) : null;
        lastFocus = focus;
        requestLayout();
    }

    @Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
        int width = right - left, height = bottom - top;
        status.layout(0, 0, width, Math.min(height, Math.round(24 * getResources().getDisplayMetrics().density)));
        for (Target view : controls.values()) {
            RectF r = view.bounds;
            view.layout(Math.round(width * r.left), Math.round(height * r.top),
                    Math.round(width * r.right), Math.round(height * r.bottom));
        }
        if (nextFocus != null && getContext().getSystemService(AccessibilityManager.class)
                .isTouchExplorationEnabled()) {
            following = true;
            nextFocus.performAccessibilityAction(AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS, null);
            following = false;
        }
        nextFocus = null;
    }
}
