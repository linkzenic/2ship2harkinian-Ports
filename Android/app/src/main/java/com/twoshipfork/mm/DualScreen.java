package com.twoshipfork.mm;

import android.app.Presentation;
import android.widget.FrameLayout;
import android.content.Context;
import android.graphics.SurfaceTexture;
import android.view.Surface;
import android.view.TextureView;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.drawable.Drawable;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;

/** One SDL game, with a non-focus-stealing touch dashboard on the second display. */
final class DualScreen implements DisplayManager.DisplayListener {
    private final MainActivity activity;
    private final DisplayManager displays;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private DashboardWindow window;
    private static final int IN_DUNGEON=114, SMALL_KEYS=115, FAIRIES=116;
    private final int[] state = new int[FAIRIES+1];
    private final int[] lastDrawnState = new int[state.length];
    private boolean hasDrawnState;
    // App startup is distinct from a new scene or a recreated presentation surface.
    private static boolean hasPresentedGame;
    private boolean resumed, navigating, controllerNavigation, selectingTarget, stickNeutral = true;
    private int armed = -1, cell, target, sequence = -1, dashboardSession = -1, pageIndex;
    private static final String[] TAB_NAMES = {"Map", "Items", "Masks", "Quest", "Notebook"};
    static native void output(Surface target, boolean readback);
    static native void geometry(float[] rects);
    static native void mapLabel(byte[] alpha);
    static native boolean enabled();
    static native void surface(boolean ready);
    static native void page(int selected);
    static native void bookInput(int x,int y);
    static native void songSlot(int index);
    static native int frame();
    static native String description(int id);
    static native void state(int[] inventory);
    static native void assign(int slot, int target, int scene, int item);
    static native boolean focused();
    static native void focus(boolean value, boolean controller);
    static native void floor(int slot);
    static native void rotate(int delta);

    private final Runnable poll = new Runnable() {
        @Override public void run() {
            if (!resumed) return;
            Display display = enabled() ? findDisplay() : null;
            if (display == null) closeWindow();
            else if (window == null || window.getDisplay().getDisplayId() != display.getDisplayId()) {
                closeWindow();
                try {
                    window = new DashboardWindow(activity, display);
                    window.show();
                } catch (WindowManager.InvalidDisplayException | WindowManager.BadTokenException e) {
                    closeWindow();
                }
            }
            if (window != null) {
                state(state);
                if (dashboardSession != state[95]) {
                    dashboardSession = state[95];
                    sequence = -1;
                    selectPage(0, false);
                }
                if (pageIndex==3 && state[97]==3 && !ownedRemains(remains) && !learned(song)) chooseSong(0,1);
                if (pageIndex >= pageCount() || (navigating && state[83] == 0)) selectPage(0, false);
                if (!navigating && state[94] != 0) selectPage(1, true);
                Dashboard dashboard = window.dashboard;
                dashboard.sendGeometry();
                int next = frame();
                boolean stateChanged = !hasDrawnState || !java.util.Arrays.equals(state, lastDrawnState);
                if (stateChanged) {
                    System.arraycopy(state, 0, lastDrawnState, 0, state.length);
                    hasDrawnState = true;
                }
                boolean frameChanged = next != sequence;
                sequence = next;
                if (next > 0 && state[0] >= 0) hasPresentedGame = true;
                // A transformation temporarily blocks equipping; it doesn't exit gameplay.
                activity.setDualScreenOverlayHidden(state[0] >= 0);
                if (stateChanged || frameChanged) {
                    window.dashboard.invalidate();
                }
            }
            handler.postDelayed(this, window == null ? 250 : 33);
        }
    };
    DualScreen(MainActivity activity) {
        this.activity = activity;
        displays = (DisplayManager) activity.getSystemService(Context.DISPLAY_SERVICE);
        // Rasterize once with the same face and size as "Gear". The GPU places
        // this label against the visible map, which varies by scene and floor.
        android.graphics.Bitmap label=android.graphics.Bitmap.createBitmap(96,48,android.graphics.Bitmap.Config.ALPHA_8);
        Paint ink=new Paint(Paint.ANTI_ALIAS_FLAG);
        ink.setTypeface(android.graphics.Typeface.create("serif",android.graphics.Typeface.BOLD));
        ink.setColor(Color.WHITE);
        ink.setTextSize(32);
        ink.setTextAlign(Paint.Align.CENTER);
        new Canvas(label).drawText("Map",48,33,ink);
        java.nio.ByteBuffer alpha=java.nio.ByteBuffer.allocate(label.getByteCount());
        label.copyPixelsToBuffer(alpha);
        mapLabel(alpha.array());
        label.recycle();
    }
    void resume() {
        if (resumed) return;
        resumed = true;
        displays.registerDisplayListener(this, handler);
        handler.post(poll);
    }
    void pause() {
        resumed = false;
        handler.removeCallbacks(poll);
        displays.unregisterDisplayListener(this);
        closeWindow();
    }
    private Display findDisplay() {
        for (Display display : displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
            if (display.isValid() && display.getState() == Display.STATE_ON &&
                    display.getDisplayId() != activity.getWindowManager().getDefaultDisplay().getDisplayId()) return display;
        }
        return null;
    }
    private void closeWindow() {
        if (window == null && !navigating) return;
        surface(false);
        output(null,false);
        activity.setDualScreenOverlayHidden(false);
        selectPage(0,false);
        if (window != null) { DashboardWindow old = window; window = null; old.dismiss(); }
        sequence = -1;
        hasDrawnState = false;
    }
    private int firstPage() { return 0; }
    private int pageCount() { return TAB_NAMES.length; }
    private static final String[] PEOPLE={"Bombers","Anju","Kafei","Curiosity Shop Man","Bomb Shop Lady",
        "Romani","Cremia","Mayor Dotour","Madame Aroma","Toto","Gorman","Postman","Rosa Sisters",
        "???","Anju's Grandmother","Kamaro","Grog","Gorman Brothers","Shiro","Guru-Guru"};
    private static final String[] EVENTS={"Room Key","Midnight meeting","Meet Kafei","Letter to Kafei",
        "Mail the letter","Pendant of Memories","Deliver the pendant","Escape Sakon's Hideout",
        "Agree to help Romani","Defend the ranch","Romani's bottle","Escort Cremia","Romani's Mask",
        "Keaton Mask","Priority Mail","Deliver Priority Mail","Secret code","Bombers' Notebook",
        "Mayor's Piece of Heart","Rosa Sisters' Piece of Heart","Hand's Piece of Heart","Short story",
        "Long story","Postman's Piece of Heart","Kafei's Mask","All-Night Mask","Bunny Hood",
        "Garo's Mask","Circus Leader's Mask","Postman's Hat","Couple's Mask","Blast Mask",
        "Kamaro's Mask","Stone Mask","Bremen Mask"};
    private int song = -1, remains = -1;
    private static final String[] SONG_NAMES = {
        "Sonata of Awakening", "Goron Lullaby", "New Wave Bossa Nova", "Elegy of Emptiness",
        "Oath to Order", "Saria's Song", "Song of Time", "Song of Healing", "Epona's Song",
        "Song of Soaring", "Song of Storms", "Sun's Song"
    };
    private static final String[] BOSSES = {"Odolwa", "Goht", "Gyorg", "Twinmold"};
    private boolean ownedRemains(int i) {
        return i>=0 && i<4 && (state[98] & (1<<i))!=0;
    }
    private boolean learned(int index) {
        return index>=0 && index<12 && state[100+index]>=0;
    }
    private void setSong(int index) {
        remains=-1;
        if (index!=song) {
            song=index;
            songSlot(index);
        }
    }
    private void chooseSong(int start, int step) {
        for (int n=0;n<12;n++) {
            int index=Math.floorMod(start+step*n,12);
            if (learned(index)) { setSong(index); return; }
        }
        setSong(-1);
    }
    private void setNavigating(boolean value) { selectPage(value ? 1 : 0, false); }
    private void setNavigation(boolean value, boolean pad) { selectPage(value ? 1 : 0, pad); }
    private void selectPage(int index, boolean pad) {
        if (index < 0 || index >= pageCount()) return;
        if (pageIndex != index || !pad) {
            selectingTarget = false;
            armed = -1;
        }
        if (pageIndex != index && (index == 1 || index == 2)) {
            cell = 0;
            int base = index == 1 ? 2 : 26;
            while (cell<23 && state[base+cell]==255) cell++;
            if (state[base+cell]==255) cell=0;
        }
        if (index==3 && pageIndex!=3) setSong(-1);
        pageIndex = index;
        controllerNavigation = pad;
        navigating = pad || index != 0;
        page(index);
        focus(navigating, pad);
        if (window != null && window.dashboard != null) window.dashboard.invalidate();
    }
    private void confirm() {
        if (!navigating || state[83] == 0 || state[97] != pageIndex) return;
        if (pageIndex == 0) { floor(-1); return; }
        if (pageIndex >= 3) return;
        int slot = cell + (pageIndex == 2 ? 24 : 0);
        if (state[2+slot] == 255) return;
        if (armed >= 0 || selectingTarget) {
            assign(slot, armed >= 0 ? armed : target, state[0], state[slot+2]);
            selectingTarget = false;
            armed = -1;
        } else {
            selectingTarget = true;
            target = 0;
        }
    }
    private void move(int dx, int dy) {
        if (pageIndex == 0) {
            if (dy != 0) {
                int current = state[87] >= 0 ? state[87] : state[86];
                for (int i = current - dy; i >= 0 && i < 6; i -= dy) {
                    if (state[88+i] != 0) { floor(i); break; }
                }
            }
        } else if (pageIndex == 4) {
            if (state[97]!=4) return;
            bookInput(dx!=0?-2:-3,dx!=0?dx:dy);
        } else if (pageIndex == 3) {
            if (song>=0 && dy!=0 && learned((song+6)%12)) setSong((song+6)%12);
            else chooseSong(song+dx-dy,dx-dy<0?-1:1);
        } else if (selectingTarget && state[1] > 0) {
            target = Math.floorMod(target+dx+dy,state[1]);
        } else cell = Math.floorMod(cell/6+dy,4)*6 + Math.floorMod(cell%6+dx,6);
        if (window != null) window.dashboard.invalidate();
    }
    boolean key(KeyEvent event) {
        if (window == null) return false;
        final int code = event.getKeyCode();
        if (code == KeyEvent.KEYCODE_VOLUME_UP || code == KeyEvent.KEYCODE_VOLUME_DOWN ||
                code == KeyEvent.KEYCODE_VOLUME_MUTE) return false;
        if (code == KeyEvent.KEYCODE_BUTTON_THUMBL && state[84] != 0) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0 && state[83] != 0)
                setNavigation(!controllerNavigation, !controllerNavigation);
            return true;
        }
        if (!controllerNavigation) return false;
        if (event.getAction() == KeyEvent.ACTION_DOWN) {
            switch (code) {
                case KeyEvent.KEYCODE_BUTTON_L1:
                case KeyEvent.KEYCODE_BUTTON_R1:
                    if (event.getRepeatCount() == 0) {
                        int next = firstPage() + Math.floorMod(pageIndex - firstPage() +
                                (code == KeyEvent.KEYCODE_BUTTON_R1 ? 1 : -1), pageCount());
                        selectPage(next, true);
                    }
                    break;
                case KeyEvent.KEYCODE_DPAD_LEFT: move(-1, 0); break;
                case KeyEvent.KEYCODE_DPAD_RIGHT: move(1, 0); break;
                case KeyEvent.KEYCODE_DPAD_UP: move(0, -1); break;
                case KeyEvent.KEYCODE_DPAD_DOWN: move(0, 1); break;
                case KeyEvent.KEYCODE_BUTTON_A: if (event.getRepeatCount() == 0) confirm(); break;
                case KeyEvent.KEYCODE_BUTTON_B:
                case KeyEvent.KEYCODE_BACK:
                    if (selectingTarget) selectingTarget = false;
                    else if (armed >= 0) armed = -1;
                    else setNavigating(false);
                    break;
                case KeyEvent.KEYCODE_BUTTON_START: setNavigating(false); break;
            }
        }
        return true;
    }
    boolean motion(MotionEvent event) {
        if (!controllerNavigation || (event.getSource() & InputDevice.SOURCE_JOYSTICK) == 0) return false;
        if (pageIndex == 0 && Math.abs(event.getAxisValue(MotionEvent.AXIS_Z)) > .2f)
            rotate((int)(event.getAxisValue(MotionEvent.AXIS_Z)*1250));
        float x = event.getAxisValue(MotionEvent.AXIS_X), y = event.getAxisValue(MotionEvent.AXIS_Y);
        float hatX = event.getAxisValue(MotionEvent.AXIS_HAT_X), hatY = event.getAxisValue(MotionEvent.AXIS_HAT_Y);
        if (Math.abs(hatX) > .5f || Math.abs(hatY) > .5f) { x = hatX; y = hatY; }
        if (Math.abs(x) < .35f && Math.abs(y) < .35f) stickNeutral = true;
        else if (stickNeutral) {
            stickNeutral = false;
            if (Math.abs(x) >= Math.abs(y)) move(x > 0 ? 1 : -1, 0);
            else move(0, y > 0 ? 1 : -1);
        }
        return true;
    }
    @Override public void onDisplayAdded(int id) { handler.removeCallbacks(poll); handler.post(poll); }
    @Override public void onDisplayChanged(int id) { onDisplayAdded(id); }
    @Override public void onDisplayRemoved(int id) { onDisplayAdded(id); }

    private final class DashboardWindow extends Presentation {
        Dashboard dashboard;
        DashboardWindow(Context context, Display display) { super(context, display); }
        @Override protected void onCreate(Bundle bundle) {
            super.onCreate(bundle);
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE |
                    WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            dashboard = new Dashboard(getContext());
            FrameLayout content=new FrameLayout(getContext());
            content.setBackgroundColor(Color.rgb(10,13,18));
            TextureView video=new TextureView(getContext());
            video.setSurfaceTextureListener(new TextureView.SurfaceTextureListener() {
                @Override public void onSurfaceTextureAvailable(SurfaceTexture texture,int width,int height) {
                    texture.setDefaultBufferSize(1280,1152);
                    Surface target=new Surface(texture);
                    try { output(target,false); } finally { target.release(); }
                    surface(true);
                }
                @Override public void onSurfaceTextureSizeChanged(SurfaceTexture texture,int width,int height) {}
                @Override public void onSurfaceTextureUpdated(SurfaceTexture texture) {}
                @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture texture) {
                    if (window==DashboardWindow.this) {
                        surface(false);
                        output(null,false);
                    }
                    return true;
                }
            });
            content.addView(video);
            content.addView(dashboard);
            content.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)-> {
                float fit=Math.min((r-l)/320f,(b-t)/288f);
                video.setScaleX(320*fit/Math.max(1,r-l));
                video.setScaleY(288*fit/Math.max(1,b-t));
            });
            setContentView(content);
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN |
                    View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
            setOnDismissListener(dialog -> {
                if (window != this) return;
                window = null;
                surface(false);
                        output(null,false);
                activity.setDualScreenOverlayHidden(false);
                selectPage(0,false);
                sequence = -1;
            });
        }
    }
    private final class Dashboard extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        private float scale, left, top;
        private final Drawable loadingIcon;
        Dashboard(Context context) {
            super(context);
            setBackgroundColor(Color.TRANSPARENT);
            loadingIcon = context.getDrawable(context.getApplicationInfo().icon);
            loadingIcon.setBounds(112,96,208,192);
            paint.setTypeface(android.graphics.Typeface.create("serif", android.graphics.Typeface.BOLD));
        }
        @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
            scale = Math.min(w / 320f, h / 288f);
            left = (w - 320 * scale) / 2;
            top = (h - 288 * scale) / 2;

        }
        private void text(Canvas canvas, String text, float x, float y, int color, float size) {
            paint.setColor(color); paint.setTextSize(size); paint.setStyle(Paint.Style.FILL);
            canvas.drawText(text, x, y, paint);
        }
        // Coordinates in the native HUD capture, and their destinations on the touch screen.
        private final RectF pageSource = new RectF(40,80,280,240);
        private final RectF page = new RectF(32,91.333f,288,262);
        private static final float TAB_TOP = 267;
        private float pageX(float x) { return page.left + (x-pageSource.left)*page.width()/pageSource.width(); }
        private float pageY(float y) { return page.top + (y-pageSource.top)*page.height()/pageSource.height(); }
        private final float[] rects=new float[16];
        private final float[] sentRects=new float[16];
        private boolean geometrySent;
        private void sendGeometry() {
            layoutHud();
            putRect(0,faceSource); putRect(4,faceDest);
            putRect(8,padSource); putRect(12,padDest);
            if (state[1]!=7) rects[11]=0;
            if (!geometrySent || !java.util.Arrays.equals(rects, sentRects)) {
                System.arraycopy(rects, 0, sentRects, 0, rects.length);
                geometrySent = true;
                geometry(rects);
            }
        }
        private void putRect(int i,RectF r) {
            rects[i]=r.left; rects[i+1]=r.top; rects[i+2]=r.right; rects[i+3]=r.bottom;
        }
        // Match Unbound's 320x288 layout. Use the same transforms for painting,
        // selection rings and taps so the hit areas move with the artwork.
        private final RectF padSource = new RectF(8,119,70,168);
        private final RectF padDest = new RectF(), faceDest = new RectF();
        private final RectF faceSource = new RectF();
        private void layoutHud() {
            // 2 Ship's themed plates have less visible artwork inside their source bounds.
            // Include the sword below the Wind Waker B plate, not just the plate itself.
            boolean wind = state[96] == 2;
            faceSource.set(229,state[96]==0?0:16,320,state[96]==0?84:wind?72:68);
            // Scale the entire themed cluster from its right edge, including R and ammo.
            float factor = state[96] == 0 ? .95f : .90f * Math.min(1.72f,(page.top-2)/faceSource.height());
            faceDest.set(320-faceSource.width()*factor,0,320,faceSource.height()*factor);
            int topSlot = 55+6*4, bottomSlot = 55+5*4;
            padSource.set(8,state[topSlot+1]-1,70,state[bottomSlot+1]+state[bottomSlot+2]+3);
            float bottom = state[51]>160 || state[96]==2 ? 20 : 12;
            if (state[53]!=0 || state[96]==2) bottom = bottom==20 ? 33 : 28;
            float fit = Math.min(1.8f,(page.top-bottom-4)/padSource.height());
            float x = 57-(38-padSource.left)*fit;
            float topY = (page.top+bottom-padSource.height()*fit)/2;
            padDest.set(x,topY,x+padSource.width()*fit,topY+padSource.height()*fit);
        }
        private RectF slotBounds(int i) {
            int k = 55+i*4;
            layoutHud();
            RectF dest = i<3 ? faceDest : padDest;
            float factor = i<3 ? faceDest.width()/faceSource.width() : padDest.width()/padSource.width();
            float x = dest.left+(state[k]-(i<3?faceSource.left:padSource.left))*factor;
            float y = dest.top+(state[k+1]-(i<3?faceSource.top:padSource.top))*factor;
            return new RectF(x,y,x+state[k+2]*factor,y+state[k+3]*factor);
        }
        private int hitSlot(float x, float y) {
            int nearest = -1;
            float best = Float.MAX_VALUE;
            for (int i = 0; i < 7; i++) {
                if (i >= state[1]) continue;
                RectF r = slotBounds(i);
                float dx = x - r.centerX(), dy = y - r.centerY();
                r.inset(-2, -2);
                if (r.contains(x, y) && dx * dx + dy * dy < best) {
                    nearest = i;
                    best = dx * dx + dy * dy;
                }
            }
            return nearest;
        }
        @Override protected void onDraw(Canvas canvas) {
            if (scale <= 0) return;
            canvas.save(); canvas.translate(left,top); canvas.scale(scale,scale);
            paint.setColor(Color.WHITE);
            if (sequence <= 0 || state[0] < 0) {
                if (!hasPresentedGame) loadingIcon.draw(canvas);
                canvas.restore();
                return;
            }
            if (pageIndex==4) {
                if (state[97]==4) drawNotebook(canvas);
            } else {
                layoutHud();
                boolean inventory = pageIndex == 1 || pageIndex == 2;
                float walletTop = page.top-16;

                text(canvas,Integer.toString(state[52]),page.right-20,walletTop+11,0xffc0ed8c,10);

                if (state[97]==3 && pageIndex==3) drawQuestShelf(canvas);
                if (state[97]==pageIndex && pageIndex==0) {
                    android.graphics.Typeface original=paint.getTypeface();
                    paint.setTypeface(android.graphics.Typeface.create("sans-serif",android.graphics.Typeface.NORMAL));
                    paint.setShadowLayer(1.1f,.65f,.8f,0x85000000);
                    // Centers of the dungeon and overworld map columns in DashboardRenderer.
                    float mapCenter = state[86]>=0 && state[85]!=0 ? 211f : 223f;
                    if (state[IN_DUNGEON]==0) centered(canvas,"MAP",160,page.top+17,0xff201b12,16);
                    paint.clearShadowLayer();
                    paint.setTypeface(original);
                    if (state[IN_DUNGEON]!=0) {
                        if(state[85]==0) centered(canvas,"Map off",206,190,0xffffe5a8,8);
                        paint.setShadowLayer(1,.6f,.7f,Color.BLACK);
                        text(canvas,"×"+state[SMALL_KEYS],pageX(92),pageY(173),Color.WHITE,8);
                        text(canvas,state[FAIRIES]+"/15",pageX(92),pageY(197),Color.WHITE,8);
                        paint.clearShadowLayer();
                    } else {
                        centered(canvas,"Gear",pageX(74),pageY(106),0xffffe5a8,8);
                        if (state[85]==0) centered(canvas,"Map off",mapCenter,pageY(106),0xffffe5a8,8);
                        paint.setStyle(Paint.Style.STROKE);
                        paint.setStrokeWidth(.75f);
                        paint.setColor(0xffac925c);
                        for (int i=0;i<2;i++) {
                            float x=pageX(74), y=pageY(120+i*23);
                            canvas.drawRoundRect(x-13,y-12,x+13,y+12,3,3,paint);
                        }
                        paint.setStyle(Paint.Style.FILL);
                    }
                }
                if (pageIndex == 1 || pageIndex == 2) {
                    if (state[97] == pageIndex && navigating) {
                        float x = 65 + cell%6*32, y = 103 + cell/6*32;
                        paint.setColor(0xffffdd70); paint.setStyle(Paint.Style.STROKE); paint.setStrokeWidth(1.5f);
                        canvas.drawRoundRect(pageX(x),pageY(y),pageX(x+30),pageY(y+30),3,3,paint);
                        if (selectingTarget || armed >= 0) {
                            for (int i=0;i<state[1];i++) {
                                if (armed>=0 && i!=armed) continue;
                                paint.setColor(!controllerNavigation || i==target ? 0xffffdd70 : 0xff909284);
                                canvas.drawOval(slotBounds(i),paint);
                            }
                        }
                        paint.setStyle(Paint.Style.FILL);
                    }
                    String prompt = state[97]!=pageIndex ? "Loading…" : selectingTarget ? (controllerNavigation ? "Choose a HUD slot" : "Tap a highlighted button above") : armed>=0 ? "Choose an item" :
                            state[54]<0 ? "Cannot equip this item here" : controllerNavigation ? "Paused • B to return" : "";
                    centered(canvas,prompt,160,page.top+22,Color.WHITE,8);
                }
            }
            float width = 304f/pageCount();
            for (int i=0;i<pageCount();i++) tab(canvas,TAB_NAMES[i],8+i*width,width-3,pageIndex==i);
            canvas.restore();
        }
        private void centered(Canvas canvas, String value, float x, float y, int color, float size) {
            paint.setTextAlign(Paint.Align.CENTER);
            text(canvas, value, x, y, color, size);
            paint.setTextAlign(Paint.Align.LEFT);
        }
        private void tab(Canvas canvas, String name, float x, float width, boolean selected) {
            RectF rect = new RectF(x, TAB_TOP, x + width, 286);
            paint.setColor(selected ? 0xff34435a : 0xff1b232e);
            canvas.drawRoundRect(rect, 4, 4, paint);
            paint.setColor(selected ? 0xffd8bd75 : 0xff687482);
            paint.setStyle(Paint.Style.STROKE); paint.setStrokeWidth(1);
            canvas.drawRoundRect(rect, 4, 4, paint);
            paint.setStyle(Paint.Style.FILL);
            centered(canvas, name, x + width/2, 281, selected ? 0xffffe6a7 : Color.WHITE, 11);
        }
        // Hit cells extend to the midpoint between adjacent pause-menu notes.
        // The upper row is Time through Storms; the lower starts with Sonata.
        private int noteAt(float x, float y) {
            if (!page.contains(x,y)) return -1;
            float px=pageSource.left+(x-page.left)*pageSource.width()/page.width();
            float py=pageSource.top+(y-page.top)*pageSource.height()/page.height();
            if (py<154 || py>=205) return -1;
            int row=py<181?6:0;
            int[] edges={48,70,92,115,138,161,184};
            for (int i=0;i<6;i++) {
                if (px>=edges[i] && px<edges[i+1] && learned(row+i)) return row+i;
            }
            return -1;
        }
        private boolean tapFloor(float x, float y) {
            if (state[86] < 0 || state[85] == 0) return false;
            int row = 0, entries=0;
            for(int i=0;i<5;++i) if(state[88+i]!=0) entries++;
            for (int i=4; i>=0; --i) {
                if (state[88+i]==0) continue;
                // Match the native floor buttons, including a five-storey dungeon.
                int cx=entries<=3?94:74+40*(row/3);
                float y0=106+(row++%3)*17;
                RectF rect=new RectF(pageX(cx-20),pageY(y0-1),pageX(cx+20),pageY(y0+16));
                if (rect.contains(x,y)) { floor(i); return true; }
            }
            return false;
        }
        private float lastX;
        private final RectF bookRect=new RectF(6,9,294,171);
        private static final float THUMB=32, TRAVEL=162-THUMB;
        private int scrollPointer=-1, scrollPosition;
        private float grabOffset;
        private float bookStartX,bookStartY;
        private android.text.StaticLayout details;
        private int lastNote=-2, noteSession=-1;
        private void drawNotebook(Canvas c) {
            if ((state[98] & (1<<18))==0) {
                centered(c,"You haven't received the notebook yet.",160,page.top+86,0xfff9e7bf,9);
                return;
            }
            // The native page extends to y=350. The pause dialogue normally fills the rest.
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0xffd0b677);
            // The live GPU layer underneath owns the page interior.
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(2);
            c.drawRoundRect(5,8,295,bookRect.bottom+1,2,2,paint);
            paint.setStyle(Paint.Style.FILL);
            float thumbTop=bookRect.top+TRAVEL*(scrollPointer<0?state[113]:scrollPosition)/16f;
            paint.setColor(0xff222b37);
            c.drawRoundRect(299,bookRect.top,314,bookRect.bottom,6,6,paint);
            paint.setColor(scrollPointer<0?0xffd0b677:0xffffe7a0);
            c.drawRoundRect(299,thumbTop,314,thumbTop+THUMB,6,6,paint);
            paint.setColor(0xff514027);
            for (int i=-1;i<=1;i++) c.drawRect(303,thumbTop+15+i*3,310,thumbTop+16+i*3,paint);

            int id=state[112];
            String label=id<0?"—":id<20?PEOPLE[id]:id<55?EVENTS[id-20]:"";
            paint.setColor(0xff231f19);
            c.drawRoundRect(6,181,314,252,5,5,paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(1);
            paint.setColor(0xffbba16a);
            c.drawRoundRect(6,181,314,252,5,5,paint);
            paint.setStyle(Paint.Style.FILL);
            centered(c,label,160,197,0xffffe7b1,11);
            if (id!=lastNote || dashboardSession!=noteSession) {
                noteSession=dashboardSession;
                lastNote=id;
                String message=id<0?"No entry recorded.":description(id);
                android.text.TextPaint body=new android.text.TextPaint(Paint.ANTI_ALIAS_FLAG);
                body.setColor(0xfff7edd6);
                body.setTypeface(android.graphics.Typeface.create("sans-serif",android.graphics.Typeface.NORMAL));
                for (float size=11;size>=6;size-=.5f) {
                    body.setTextSize(size);
                    details=android.text.StaticLayout.Builder.obtain(message,0,message.length(),body,284)
                        .setAlignment(android.text.Layout.Alignment.ALIGN_CENTER).setIncludePad(false).build();
                    if (details.getHeight()<=47) break;
                }
            }
            c.save();
            c.clipRect(14,199,306,251);
            c.translate(18,201+Math.max(0,47-details.getHeight())*.5f);
            details.draw(c);
            c.restore();
        }
        private void drawQuestShelf(Canvas canvas) {
            boolean boss=ownedRemains(remains);
            String title=boss ? BOSSES[remains] + "'s Remains" :
                learned(song) ? (state[100+song]==14 ? "Lullaby Intro" : SONG_NAMES[song]) : "Tap a note or mask";
            float x=pageX(221), y=pageY(199);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0xff32291c);
            canvas.drawRoundRect(pageX(169),pageY(166),pageX(273),pageY(233),3,3,paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(.8f);
            paint.setColor(0xffcca869);
            canvas.drawRoundRect(pageX(171),pageY(168),pageX(271),pageY(231),2,2,paint);
            canvas.drawLine(x-18,y-5,x+18,y-5,paint);
            centered(canvas,boss?"BOSS REMAINS":"SONG",x,y-10,0xffedc681,7);
            paint.setTextSize(10);
            float size=Math.min(10, page.width()*.38f/paint.measureText(title)*10);
            centered(canvas,title,x,y+11,0xfffff1cc,size);
        }
        private int dollPointer = -1;
        private float dragRemainder;
        @Override public boolean onTouchEvent(MotionEvent event) {
            int action=event.getActionMasked();
            if (action==MotionEvent.ACTION_DOWN) {
                scrollPointer=-1;
                if (pageIndex==4 && scale>0 && state[97]==4 && state[83]!=0 && (state[98] & (1<<18))!=0) {
                    float x=(event.getX()-left)/scale, y=(event.getY()-top)/scale;
                    if (x>=295 && y>=4 && y<=bookRect.bottom+4) {
                        scrollPointer=event.getPointerId(0);
                        float offset=y-bookRect.top-TRAVEL*state[113]/16f;
                        grabOffset=offset>=0 && offset<=THUMB?offset:THUMB/2;
                    }
                }
            }
            if (scrollPointer>=0) {
                int i=event.findPointerIndex(scrollPointer);
                if (action==MotionEvent.ACTION_CANCEL || i<0 || pageIndex!=4 || scale<=0) {
                    scrollPointer=-1;
                    return true;
                }
                float y=(event.getY(i)-top)/scale;
                scrollPosition=Math.max(0,Math.min(16,Math.round((y-bookRect.top-grabOffset)*16/TRAVEL)));
                bookInput(-5,scrollPosition);
                if (action==MotionEvent.ACTION_UP || (action==MotionEvent.ACTION_POINTER_UP && event.getActionIndex()==i))
                    scrollPointer=-1;
                invalidate();
                return true;
            }
            if (pageIndex==3 && scale>0 && state[97]==3 && state[83]!=0) {
                float px=(event.getX()-left)/scale, py=(event.getY()-top)/scale;
                if (page.contains(px,py)) {
                    int note=noteAt(px,py);
                    if (note>=0 && (event.getActionMasked()==MotionEvent.ACTION_DOWN ||
                                    event.getActionMasked()==MotionEvent.ACTION_MOVE ||
                                    event.getActionMasked()==MotionEvent.ACTION_UP)) {
                        setSong(note);
                        invalidate();
                    } else if (event.getActionMasked()==MotionEvent.ACTION_DOWN ||
                               event.getActionMasked()==MotionEvent.ACTION_MOVE) {
                        // Native quest icon centers, in pause-page coordinates.
                        final int[] cx={221,254,186,221}, cy={114,134,134,156};
                        float best=17*17;
                        for (int i=0;i<4;i++) {
                            float dx=px-pageX(cx[i]), dy=py-pageY(cy[i]);
                            float distance=dx*dx+dy*dy;
                            if (ownedRemains(i) && distance<best) {
                                best=distance;
                                remains=i;
                            }
                        }
                        invalidate();
                    }
                    return true;
                }
            }
            if (pageIndex==4 && scale>0 && event.getActionMasked()==MotionEvent.ACTION_DOWN) {
                bookStartX=(event.getX()-left)/scale;
                bookStartY=(event.getY()-top)/scale;
            }
            if (action == MotionEvent.ACTION_DOWN) {
                dollPointer = -1;
                if (pageIndex == 0 && state[IN_DUNGEON]==0 && scale > 0 && state[83] != 0) {
                    lastX = event.getX();
                    float x = (lastX-left)/scale, y = (event.getY()-top)/scale;
                    // DashboardRenderer's doll destination is (109,126)-(169,234),
                    // already in dashboard coordinates, not pause-page coordinates.
                    if (x >= 99 && x <= 179 && y >= 116 && y <= 244) {
                        dollPointer = event.getPointerId(0);
                        dragRemainder = 0;
                    }
                }
            }
            if (dollPointer >= 0) {
                int i = event.findPointerIndex(dollPointer);
                if (action == MotionEvent.ACTION_CANCEL || i < 0 || pageIndex != 0 || scale <= 0) {
                    dollPointer = -1;
                    return true;
                }
                if (action == MotionEvent.ACTION_MOVE || action == MotionEvent.ACTION_UP ||
                    (action == MotionEvent.ACTION_POINTER_UP && event.getActionIndex() == i)) {
                    float x = event.getX(i);
                    float travel = (x-lastX)*420f/scale + dragRemainder;
                    int delta = Math.round(travel);
                    if (delta != 0) rotate(delta);
                    lastX = x;
                    dragRemainder = travel-delta;
                    if (action != MotionEvent.ACTION_MOVE) dollPointer = -1;
                }
                return true;
            }
            if (scale <= 0 || event.getActionMasked()!=MotionEvent.ACTION_UP || sequence<=0) return true;
            float x=(event.getX()-left)/scale, y=(event.getY()-top)/scale;
            if (y>=TAB_TOP && y<=286 && x>=8 && x<312) {
                int next=(int)((x-8)*pageCount()/304);
                if (state[83]!=0 || next==0) selectPage(next,false);
                return true;
            }
            if (state[83]==0 || state[97]!=pageIndex) return true;
            if (pageIndex==0 && tapFloor(x,y)) return true;
            if (pageIndex==4) {
                if (bookRect.contains(x,y) && (state[98] & (1<<18))!=0) {
                    float dx=x-bookStartX,dy=y-bookStartY;
                    if (Math.abs(dy)>14 && Math.abs(dy)>Math.abs(dx)) bookInput(-4,dy<0?1:-1);
                    else if (Math.abs(dx)>14) bookInput(-2,dx<0?1:-1);
                    else bookInput(38+(int)((x-bookRect.left)*564/bookRect.width()),
                                   22+(int)((y-bookRect.top)*317/bookRect.height()));
                }
                return true;
            }
            if (pageIndex==3) return true;
            int hit = hitSlot(x,y);
            if (hit>=0) {
                if (selectingTarget) { target=hit; confirm(); }
                else { if (pageIndex!=2) selectPage(1,false); armed=hit; }
                invalidate(); return true;
            }
            if ((pageIndex==1 || pageIndex==2) && page.contains(x,y)) {
                float gx = pageSource.left+(x-page.left)*pageSource.width()/page.width()-64;
                float gy = pageSource.top+(y-page.top)*pageSource.height()/page.height()-102;
                if (gx>=0 && gy>=0 && gx<192 && gy<128) {
                    cell=(int)(gy/32)*6+(int)(gx/32);
                    selectingTarget=false;
                    confirm();
                }
            }
            invalidate();
            return true;
        }
    }
}
