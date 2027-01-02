// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.view.FocusFinder;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** The choices of Screens, over the running game. A tap on a row takes the next value at once. */
class ScreenSheet extends ScrollView {
    private final LinearLayout rows;
    private final Screens screens;
    private final Runnable changed, close;
    private final float dp = getResources().getDisplayMetrics().density;

    private final boolean second, two, library; // library: no game runs
    private final Runnable edit, picture;
    private final Motion motion;
    private final Drivers drivers;
    private final java.util.function.Consumer<android.net.Uri> pick;
    private static final int MAIN = 0, DRIVERS = 1, FOLDERS = 2;
    private int page;
    private FolderPages folders;
    private String removing;

    /** pick asks for a driver file. Null while a game runs: it has opened its driver already. */
    ScreenSheet(Context c, Screens s, boolean second, boolean two, java.util.function.Consumer<android.net.Uri> pick, Runnable changed, Runnable close,
                Runnable edit, boolean library, Motion motion, Runnable picture) {
        super(c);
        this.pick = pick;
        this.motion = motion; this.picture = picture;
        this.edit = edit; this.library = library;
        drivers = new Drivers(c);
        this.second = second; this.two = two;
        screens = s; this.changed = changed; this.close = close;
        GradientDrawable box = new GradientDrawable();
        box.setColor(0xf0202126);
        box.setCornerRadius(16 * dp);
        setBackground(box);
        rows = new LinearLayout(c);
        rows.setOrientation(LinearLayout.VERTICAL);
        int p = Math.round(8 * dp);
        rows.setPadding(p, p, p, p);
        addView(rows);
        fill();
    }

    @Override protected void onMeasure(int w, int h) {
        // Not higher than the window
        super.onMeasure(w, MeasureSpec.makeMeasureSpec(MeasureSpec.getSize(h), MeasureSpec.AT_MOST));
    }

    void showDrivers() { page = DRIVERS; fill(); }

    private int from; // the row of the first page that led to the other one
    /** With buttons: to this row, or to the nearest one that can be pressed. */
    private void focus(int row) {
        for (int i = row; i < rows.getChildCount(); i++) if (rows.getChildAt(i).requestFocus()) return;
        for (int i = Math.min(row, rows.getChildCount()) - 1; i >= 0; i--) if (rows.getChildAt(i).requestFocus()) return;
    }
    /** The D-pad never leads to what lies below the sheet. */
    @Override public View focusSearch(View focused, int direction) {
        return FocusFinder.getInstance().findNextFocus(this, focused, direction);
    }

    /** One page back. False on the first one. */
    boolean back() {
        if (page == MAIN) return false;
        if (page != FOLDERS || !folders.back()) page = MAIN;
        removing = null;
        fill();
        scrollTo(0, 0);
        focus(page == MAIN ? from : 0);
        return true;
    }

    private void fillDrivers() {
        title(R.string.driver);
        TextView about = text(getContext().getString(R.string.driver_about), 0xffb9b5ac, 13);
        about.setPadding(Math.round(12 * dp), 0, Math.round(12 * dp), Math.round(8 * dp));
        rows.addView(about);
        String current = drivers.current();
        choice("", getContext().getString(R.string.driver_system), current.isEmpty());
        for (String n : drivers.names()) choice(n, drivers.title(n), current.equals(n));
        for (java.util.Map.Entry<String, java.io.File> w : drivers.waiting().entrySet())
            row(w.getKey(), getContext().getString(R.string.driver_install), () -> pick.accept(android.net.Uri.fromFile(w.getValue())));
        row(getContext().getString(R.string.driver_add), "", () -> pick.accept(null));
        button(R.string.back, this::back);
    }

    /** A tap takes the driver. Holding it asks for a second tap that removes it. */
    private void choice(String name, String title, boolean on) {
        boolean ask = name.equals(removing);
        View v = row(ask ? getContext().getString(R.string.driver_remove, title) : title, ask ? "✕" : on ? "✓" : "", () -> {
            try { if (ask) drivers.remove(name); else drivers.choose(name); }
            catch (java.io.IOException e) { android.util.Log.w("Peel", e); }
            removing = null;
        });
        if (!name.isEmpty()) v.setOnLongClickListener(x -> { removing = name; fill(); return true; });
    }

    void note(String s, boolean strong) {
        TextView t = text(s, strong ? 0xffffa334 : 0xffb9b5ac, 13);
        t.setPadding(Math.round(12 * dp), Math.round(2 * dp), Math.round(12 * dp), Math.round(8 * dp));
        rows.addView(t);
    }
    /** A row whose name may be long. The end of a path says more than its start. */
    View path(String name, String value, Runnable next) {
        LinearLayout l = (LinearLayout) row(name, value, next);
        TextView t = (TextView) l.getChildAt(0);
        t.setSingleLine();
        t.setEllipsize(android.text.TextUtils.TruncateAt.START);
        ((TextView) l.getChildAt(1)).setPadding(Math.round(8 * dp), 0, 0, 0);
        return l;
    }
    /** One that leads to no other value. */
    View told(String name, String value, Runnable next) {
        LinearLayout l = (LinearLayout) path(name, "", next);
        ((TextView) l.getChildAt(1)).setText(value);
        if (next == null) { l.setOnClickListener(null); l.setClickable(false); }
        return l;
    }

    void title(int id) {
        TextView title = text(getContext().getString(id), 0xffffa334, 16);
        title.setPadding(Math.round(12 * dp), Math.round(6 * dp), 0, Math.round(6 * dp));
        rows.addView(title);
    }

    private void button(int label, Runnable action) {
        TextView done = text(getContext().getString(label), 0xff121215, 16);
        done.setGravity(Gravity.CENTER);
        pressable(done, 0xffffa334, 0xfff9f5ec);
        done.setOnClickListener(v -> action.run());
        rows.addView(done, new LinearLayout.LayoutParams(-1, Math.round(44 * dp)));
    }

    void fill() {
        final View on = rows.getFocusedChild();
        final int at = on == null ? -1 : rows.indexOfChild(on);
        rows.removeAllViews();
        fillPage();
        if (at >= 0) focus(at);
    }

    private void fillPage() {
        if (page == DRIVERS) { fillDrivers(); return; }
        if (page == FOLDERS) { folders.fill(); button(R.string.back, this::back); return; }
        boolean upright = getResources().getConfiguration().screenHeightDp >= getResources().getConfiguration().screenWidthDp;
        title(R.string.screens);
        if (library) row(getContext().getString(R.string.folders), "", () -> {
            if (folders == null) folders = new FolderPages(this);
            folders.open();
            page = FOLDERS;
        });
        else if (Screens.game != null) {
            row(R.string.scope, R.array.scopes, screens.own() ? 1 : 0, () -> screens.own(!screens.own()));
            if (screens.own()) note(getContext().getString(R.string.scope_about), false);
        }
        if (second) row(R.string.two, R.array.on_off, two ? 0 : 1, () -> screens.two = two ? 0 : 1);
        if (two) row(R.string.main_screen, R.array.main_screens, screens.swap ? 1 : 0, () -> screens.swap = !screens.swap);
        else {
        if (upright) row(R.string.layout, R.array.layouts_tall, screens.tall, () -> screens.tall = (screens.tall + 1) % 2);
        else row(R.string.layout, R.array.layouts_wide, screens.wide, () -> screens.wide = (screens.wide + 1) % 5);
        row(R.string.main_screen, R.array.main_screens, screens.swap ? 1 : 0, () -> screens.swap = !screens.swap);
        if (!upright && screens.wide == Screens.LARGE) {
            row(R.string.small_place, R.array.corners, screens.corner, () -> screens.corner = (screens.corner + 1) % 4);
            row(getContext().getString(R.string.small_size), Screens.SMALL[screens.small] + "%",
                () -> screens.small = (screens.small + 1) % Screens.SMALL.length);
        }
        if (!upright) row(R.string.over, R.array.on_off, screens.over ? 0 : 1, () -> screens.over = !screens.over);
        row(R.string.turn, R.array.turns, screens.turn, () -> screens.turn = (screens.turn + 1) % 3);
        if (edit != null) action(R.string.edit, edit);
        row(getContext().getString(R.string.solid), Screens.SOLID[screens.clear] + "%",
            () -> screens.clear = (screens.clear + 1) % Screens.SOLID.length);
        row(R.string.tick, R.array.on_off, screens.tick ? 0 : 1, () -> screens.tick = !screens.tick);
        }
        if (motion.exists()) {
            row(R.string.motion, R.array.on_off, screens.motion ? 0 : 1, () -> screens.motion = !screens.motion);
            if (screens.motion) note(getContext().getString(motion.turns() ? R.string.motion_about : R.string.motion_no_gyro), false);
        }
        action(R.string.picture, picture);
        if (library) row(R.string.keys, R.array.on_off, screens.keys ? 0 : 1, () -> screens.keys = !screens.keys);
        if (pick != null) {
            String d = drivers.current();
            row(getContext().getString(R.string.driver), d.isEmpty() ? getContext().getString(R.string.driver_system) : drivers.title(d),
                () -> page = DRIVERS);
        }
        button(R.string.close, close);
    }

    /** A row that leads away from the sheet. */
    private void action(int label, Runnable to) {
        row(getContext().getString(label), "", () -> {}).setOnClickListener(v -> to.run());
    }

    private GradientDrawable round(int color) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(10 * dp);
        return d;
    }

    /** The ring shows where the buttons are. */
    private void pressable(View v, int color, int ring) {
        GradientDrawable on = round(color);
        on.setStroke(Math.round(2 * dp), ring);
        StateListDrawable d = new StateListDrawable();
        d.addState(new int[]{android.R.attr.state_focused}, on);
        d.addState(new int[]{}, round(color));
        v.setBackground(d);
        v.setDefaultFocusHighlightEnabled(false);
    }

    private TextView text(String s, int color, int size) {
        TextView t = new TextView(getContext());
        t.setText(s);
        t.setTextColor(color);
        t.setTextSize(size);
        return t;
    }

    private void row(int label, int values, int at, Runnable next) {
        row(getContext().getString(label), getResources().getStringArray(values)[at], next);
    }

    private View row(String label, String value, Runnable next) {
        LinearLayout l = new LinearLayout(getContext());
        l.setGravity(Gravity.CENTER_VERTICAL);
        l.setPadding(Math.round(12 * dp), 0, Math.round(12 * dp), 0);
        pressable(l, 0xff292a33, 0xffffa334);
        l.addView(text(label, 0xfff9f5ec, 15), new LinearLayout.LayoutParams(0, -2, 1));
        TextView v2 = text(value.length() == 1 ? value : value + "  ›", 0xffffa334, 15);
        v2.setMaxWidth(Math.round(170 * dp));
        v2.setSingleLine();
        v2.setEllipsize(android.text.TextUtils.TruncateAt.END);
        l.addView(v2);
        l.setOnClickListener((View v) -> {
            boolean first = page == MAIN;
            if (first) from = rows.indexOfChild(v);
            next.run();
            // The other pages have nothing to do with the layout.
            if (first) { screens.save(); changed.run(); }
            fill();
            if (page == FOLDERS || first && page != MAIN) { scrollTo(0, 0); focus(0); } // another page
        });
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, Math.round(44 * dp));
        p.bottomMargin = Math.round(5 * dp);
        rows.addView(l, p);
        return l;
    }
}
