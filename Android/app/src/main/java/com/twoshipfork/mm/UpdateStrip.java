package com.twoshipfork.mm;

import android.app.Activity;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

/** A small launch status line, not a window that grabs the game's input. */
final class UpdateStrip extends LinearLayout {
    private static final int MUTED = 0xffa6a09b, READY = 0xffd8f999, FOCUS = 0xfffee685;

    UpdateStrip(Activity activity, String message, String action, Runnable accept, String dismiss, Runnable cancel) {
        super(activity);
        setOrientation(VERTICAL);
        setGravity(Gravity.END);
        setPadding(dp(16), dp(11), dp(10), dp(2));
        GradientDrawable panel = new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
                new int[]{0xea111312, 0xf5151614});
        panel.setCornerRadius(dp(6));
        setBackground(panel);
        TextView status = label(message, MUTED);
        status.setMaxWidth(Math.min(dp(370), (int)(getResources().getDisplayMetrics().widthPixels * .75f)));
        status.setGravity(Gravity.END);
        status.setPadding(0, 0, dp(7), 0);
        addView(status);
        LinearLayout choices = new LinearLayout(activity);
        addView(choices);
        choices.addView(button(dismiss, MUTED, cancel));
        if (action != null) choices.addView(button(action + "  →", READY, accept));
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
                LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT, Gravity.BOTTOM | Gravity.END);
        params.setMargins(dp(16), dp(16), dp(24), dp(24));
        activity.<FrameLayout>findViewById(android.R.id.content).addView(this, params);
        setAlpha(0);
        animate().alpha(1).setDuration(220).start();
    }

    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }

    private TextView label(String text, int color) {
        TextView label = new TextView(getContext());
        label.setTextColor(color);
        label.setTextSize(15);
        label.setText(text);
        return label;
    }

    private View button(String title, int color, Runnable action) {
        TextView button = label(title, color);
        button.setGravity(Gravity.CENTER);
        button.setMinHeight(dp(48));
        button.setMinWidth(dp(72));
        button.setPadding(dp(9), 0, dp(9), 0);
        button.setTypeface(Typeface.DEFAULT_BOLD);
        button.setFocusable(true);
        button.setOnFocusChangeListener((v, focused) -> button.setTextColor(focused ? FOCUS : color));
        button.setOnClickListener(v -> {
            dismiss();
            if (action != null) action.run();
        });
        return button;
    }

    void dismiss() {
        if (getParent() instanceof ViewGroup) ((ViewGroup)getParent()).removeView(this);
    }
}
