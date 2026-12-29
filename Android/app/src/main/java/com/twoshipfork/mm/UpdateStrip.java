package com.twoshipfork.mm;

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
    private static final int MUTED = 0xffede7fa, READY = 0xffffffff, FOCUS = 0xff20102e;
    private final TextView status;

    UpdateStrip(MainActivity activity, String message, String action, Runnable accept, String dismiss, Runnable cancel) {
        super(activity);
        setOrientation(VERTICAL);
        setGravity(Gravity.CENTER_HORIZONTAL);
        setPadding(dp(12), dp(11), dp(12), dp(2));
        refreshColors(activity);
        status = label(message, MUTED);
        status.setMaxWidth(Math.min(dp(370), (int)(getResources().getDisplayMetrics().widthPixels * .75f)));
        status.setGravity(Gravity.CENTER);
        addView(status);
        if (dismiss != null) {
            LinearLayout choices = new LinearLayout(activity);
            choices.setGravity(Gravity.CENTER_HORIZONTAL);
            addView(choices);
            choices.addView(button(dismiss, MUTED, cancel));
            if (action != null) choices.addView(button(action + "  →", READY, accept));
        } else {
            setPadding(dp(12), dp(11), dp(12), dp(11));
        }
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
                LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.END);
        params.setMargins(dp(12), dp(16), dp(12), dp(12));
        activity.<FrameLayout>findViewById(android.R.id.content).addView(this, params);
        setAlpha(0);
        animate().alpha(1).setDuration(LaunchNotice.FADE_IN_MS).start();
    }

    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }

    void refreshColors(MainActivity activity) {
        GradientDrawable panel = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{0xf5000000 | activity.noticeTop, 0xf5000000 | activity.noticeBottom});
        panel.setCornerRadius(dp(12));
        panel.setStroke(dp(1), 0xccffffff);
        setBackground(panel);
    }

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
        button.setOnFocusChangeListener((v, focused) -> {
            button.setTextColor(focused ? FOCUS : color);
            GradientDrawable highlight = new GradientDrawable();
            highlight.setColor(0xffede7fa);
            highlight.setCornerRadius(dp(8));
            button.setBackground(focused ? highlight : null);
        });
        button.setOnClickListener(v -> {
            dismiss();
            if (action != null) action.run();
        });
        return button;
    }

    void setStatus(String message) {
        status.setText(message);
    }

    void dismiss() {
        if (getParent() instanceof ViewGroup) ((ViewGroup)getParent()).removeView(this);
    }
}
