package mu.alma.gtasa.port;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;

import org.libsdl.app.SDLActivity;

import java.util.ArrayList;
import java.util.List;

/**
 * The on-screen gamepad, drawn over SDL's surface.
 *
 * GTA San Andreas on the PC reads its controls from the keyboard and DirectInput's
 * mouse; this view turns touches into exactly those events, so the game's own
 * control configuration (and its remapping menu) keep working:
 *
 *  - the left stick sends W/A/S/D (and the arrow keys, which the front-end menus use),
 *  - dragging anywhere else sends relative mouse movement, which is the camera,
 *  - the buttons send the keys PC's defaults use (jump is Left Shift, sprint/handbrake
 *    is Space, enter/exit a vehicle is F, select is Enter, pause is Escape, ...),
 *  - FIRE and AIM send the left and right mouse buttons.
 *
 * The pad follows the game: on foot it shows jump and sprint, in a vehicle the same
 * corner shows the horn and the handbrake, and in a menu the mouse look and mouse
 * buttons are off so a drag or a stray tap can't click a menu entry.
 *
 * Multi-touch: one finger can hold the stick while another looks and a third fires.
 */
public class TouchControlsView extends View {

    private static final class Control {
        final String label;
        final int keyCode;       // 0 for a mouse button
        final int mouseButton;   // MotionEvent.BUTTON_PRIMARY or BUTTON_SECONDARY
        final float nx, ny, nr;  // position and radius, as fractions of the screen

        String vehicleLabel;     // null: the same label in a vehicle
        boolean showInVehicle = true;
        boolean showOnFoot = true;

        float x, y, r;
        int pointerId = -1;
        boolean pressed;

        Control(String label, int keyCode, int mouseButton, float nx, float ny, float nr) {
            this.label = label;
            this.keyCode = keyCode;
            this.mouseButton = mouseButton;
            this.nx = nx;
            this.ny = ny;
            this.nr = nr;
        }

        boolean visible(boolean inVehicle) {
            return inVehicle ? showInVehicle : showOnFoot;
        }

        String label(boolean inVehicle) {
            return inVehicle && vehicleLabel != null ? vehicleLabel : label;
        }
    }

    // the movement directions, each sent as a letter and an arrow key
    private static final int FORWARD = 0, BACK = 1, LEFT = 2, RIGHT = 3;
    private static final int[][] DIRECTION_KEYS = {
            {KeyEvent.KEYCODE_W, KeyEvent.KEYCODE_DPAD_UP},
            {KeyEvent.KEYCODE_S, KeyEvent.KEYCODE_DPAD_DOWN},
            {KeyEvent.KEYCODE_A, KeyEvent.KEYCODE_DPAD_LEFT},
            {KeyEvent.KEYCODE_D, KeyEvent.KEYCODE_DPAD_RIGHT},
    };

    /**
     * Pixels of finger travel per DirectInput mouse count, before the launcher's own
     * multiplier. The camera turns by counts, not pixels (Camera.cpp's
     * Process_FollowPed_SA: 2.5 * FOV/80 * mouse acceleration per count), so a raw
     * pixel swipe would spin it several turns; at 100% a swipe across half the screen
     * turns it roughly 110 degrees.
     */
    private static final float LOOK_SCALE = 0.30f;

    /**
     * The stick's dead zone, in fractions of its radius. A direction starts only
     * past ENGAGE and stays until the thumb comes back inside RELEASE (hysteresis,
     * so a thumb resting near a threshold doesn't chatter). DEAD is the whole
     * travel below which nothing is held: a finger that lands and stays, or
     * jitters a few pixels while the phone is held, must not walk CJ anywhere.
     */
    private static final float STICK_ENGAGE = 0.34f;
    private static final float STICK_RELEASE = 0.22f;
    private static final float STICK_DEAD = 0.12f;

    private final float scale;
    private final float opacity;
    private final float lookSensitivity;

    private final List<Control> controls = new ArrayList<Control>();
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint border = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private float stickX, stickY, stickRadius, knobX, knobY;
    private float stickHomeX, stickHomeY;
    // where the thumb landed, unclamped: directions are measured from here, not
    // from the ring's drawn (clamped) centre, so a touch near an edge is neutral
    private float stickOriginX, stickOriginY;
    private int stickPointer = -1;
    private final boolean[] directionHeld = new boolean[4];

    private int lookPointer = -1;
    private float lookX, lookY, lookCarryX, lookCarryY;

    private int mouseMask;

    private boolean inVehicle;
    private boolean frontend;

    public TouchControlsView(Context context, float scale, float opacity, float lookSensitivity) {
        super(context);
        this.scale = scale;
        this.opacity = opacity;
        this.lookSensitivity = lookSensitivity;

        setClickable(true);
        setFocusable(false);

        // the main cluster, bottom right
        add("FIRE", 0, MotionEvent.BUTTON_PRIMARY, 0.885f, 0.755f, 0.090f);
        Control aim = add("AIM", 0, MotionEvent.BUTTON_SECONDARY, 0.775f, 0.845f, 0.062f);
        aim.vehicleLabel = "LOOK";
        Control jump = add("JUMP", KeyEvent.KEYCODE_SHIFT_LEFT, 0, 0.775f, 0.665f, 0.062f);
        jump.showInVehicle = false;
        Control horn = add("HORN", KeyEvent.KEYCODE_H, 0, 0.775f, 0.665f, 0.062f);
        horn.showOnFoot = false;
        Control run = add("RUN", KeyEvent.KEYCODE_SPACE, 0, 0.665f, 0.755f, 0.062f);
        run.vehicleLabel = "BRAKE";

        // vehicle and menu keys, above the cluster
        Control use = add("USE", KeyEvent.KEYCODE_F, 0, 0.905f, 0.585f, 0.052f);
        use.vehicleLabel = "EXIT";
        add("OK", KeyEvent.KEYCODE_ENTER, 0, 0.808f, 0.560f, 0.050f);
        add("CAM", KeyEvent.KEYCODE_V, 0, 0.905f, 0.445f, 0.045f);

        // top right: weapons and the pause menu (in a vehicle Q and E look left and right)
        add("PREV", KeyEvent.KEYCODE_Q, 0, 0.855f, 0.105f, 0.042f);
        add("NEXT", KeyEvent.KEYCODE_E, 0, 0.925f, 0.105f, 0.042f);
        add("MENU", KeyEvent.KEYCODE_ESCAPE, 0, 0.978f, 0.105f, 0.046f);

        labelPaint.setTextAlign(Paint.Align.CENTER);
        labelPaint.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
    }

    private Control add(String label, int keyCode, int mouseButton, float nx, float ny, float nr) {
        Control control = new Control(label, keyCode, mouseButton, nx, ny, nr);
        controls.add(control);
        return control;
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        float unit = Math.min(w, h);
        stickRadius = unit * 0.140f * scale;
        stickHomeX = w * 0.165f;
        stickHomeY = h * 0.725f;
        stickX = stickHomeX;
        stickY = stickHomeY;
        knobX = stickX;
        knobY = stickY;
        for (Control c : controls) {
            c.x = w * c.nx;
            c.y = h * c.ny;
            c.r = unit * c.nr * scale;
        }
    }

    // A touch can end without an ACTION_UP: the system takes the gesture, the
    // activity goes away, or the window is hidden. Releasing here is the safety
    // net that keeps a held W/A/S/D from walking CJ while nobody is touching.
    @Override
    protected void onDetachedFromWindow() {
        releaseAll();
        super.onDetachedFromWindow();
    }

    @Override
    protected void onWindowVisibilityChanged(int visibility) {
        if (visibility != VISIBLE)
            releaseAll();
        super.onWindowVisibilityChanged(visibility);
    }

    // ---- drawing ---------------------------------------------------------

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        int a = (int) (opacity * 255f);

        // the stick
        fill.setStyle(Paint.Style.FILL);
        fill.setColor(Color.argb((int) (a * 0.28f), 10, 12, 14));
        canvas.drawCircle(stickX, stickY, stickRadius, fill);
        border.setStyle(Paint.Style.STROKE);
        border.setStrokeWidth(Math.max(2f, stickRadius * 0.045f));
        border.setColor(Color.argb((int) (a * 0.55f), 235, 238, 240));
        canvas.drawCircle(stickX, stickY, stickRadius, border);

        fill.setColor(Color.argb((int) (a * 0.62f), 240, 243, 245));
        canvas.drawCircle(knobX, knobY, stickRadius * 0.42f, fill);

        // the buttons
        for (Control c : controls) {
            if (!c.visible(inVehicle))
                continue;
            int fillAlpha = (int) (a * (c.pressed ? 0.62f : 0.34f));
            fill.setStyle(Paint.Style.FILL);
            fill.setColor(c.pressed ? Color.argb(fillAlpha, 108, 204, 120)
                                    : Color.argb(fillAlpha, 18, 22, 26));
            canvas.drawCircle(c.x, c.y, c.r, fill);

            border.setStyle(Paint.Style.STROKE);
            border.setStrokeWidth(Math.max(2f, c.r * 0.075f));
            border.setColor(c.pressed ? Color.argb(a, 150, 230, 160)
                                      : Color.argb((int) (a * 0.85f), 232, 236, 238));
            canvas.drawCircle(c.x, c.y, c.r, border);

            String label = c.label(inVehicle);
            float textSize = c.r * 1.65f / Math.max(2, label.length());
            textSize = Math.max(c.r * 0.34f, Math.min(c.r * 0.66f, textSize));
            labelPaint.setTextSize(textSize);
            labelPaint.setColor(Color.argb(a, 245, 247, 248));
            Paint.FontMetrics f = labelPaint.getFontMetrics();
            canvas.drawText(label, c.x, c.y - (f.ascent + f.descent) * 0.5f, labelPaint);
        }
    }

    // ---- the game's state ------------------------------------------------

    /**
     * Called when the game starts or stops a vehicle and when a menu opens or closes.
     * The pad changes with it: on foot the third button is jump, in a vehicle it is
     * the horn and Space is the handbrake; in a menu the mouse buttons and the look
     * drag are off, so they can't click an entry or turn the camera behind it.
     */
    public void setGameState(boolean vehicle, boolean menu) {
        if (vehicle != inVehicle) {
            // a button that disappears (jump) mustn't stay held in the game
            for (Control c : controls) {
                if (c.pressed && !c.visible(vehicle)) {
                    release(c);
                    c.pointerId = -1;
                }
            }
            inVehicle = vehicle;
            invalidate();
        }
        if (menu != frontend) {
            frontend = menu;
            if (menu)
                releaseAll();
            invalidate();
        }
    }

    // ---- touch -----------------------------------------------------------

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                // A down starts a gesture. Anything still marked held is a touch
                // Android never sent the end of: let it go before this one starts,
                // or a lost up leaves CJ walking on his own.
                releaseAll();
                pointerDown(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_POINTER_DOWN:
                pointerDown(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_MOVE:
                pointerMove(event);
                releaseLostPointers(event);
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                pointerUp(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_CANCEL:
            case MotionEvent.ACTION_OUTSIDE:
                releaseAll();
                break;
            default:
                break;
        }
        invalidate();
        return true;
    }

    private void pointerDown(MotionEvent event, int index) {
        int id = event.getPointerId(index);
        float x = event.getX(index);
        float y = event.getY(index);

        // a button under the finger, nearest first
        Control hit = null;
        float best = Float.MAX_VALUE;
        for (Control c : controls) {
            if (!c.visible(inVehicle))
                continue;
            float dx = x - c.x, dy = y - c.y;
            float distance = (float) Math.hypot(dx, dy);
            if (distance <= c.r * 1.12f && distance < best) {
                hit = c;
                best = distance;
            }
        }
        if (hit != null) {
            if (hit.pointerId == -1 && press(hit, x, y))
                hit.pointerId = id;
            return;
        }

        // the left part of the screen is the movement stick: it appears where the thumb
        // lands, so it can be kept off the radar at the bottom left
        if (x < getWidth() * 0.45f) {
            if (stickPointer == -1) {
                stickPointer = id;
                // Directions count from where the finger actually landed. The ring is
                // drawn a little inside the screen (a thumb at the very edge would put
                // half of it off), but that clamp must not read as a push: touching
                // down alone sends nothing, so a resting thumb never walks CJ.
                stickOriginX = x;
                stickOriginY = y;
                stickX = Math.max(stickRadius * 0.7f,
                        Math.min(x, getWidth() * 0.45f - stickRadius * 0.3f));
                stickY = Math.max(stickRadius * 0.7f,
                        Math.min(y, getHeight() - stickRadius * 0.7f));
                knobX = stickX;
                knobY = stickY;
                // a key a lost up might have left held goes with the new touch
                for (int d = 0; d < 4; d++)
                    setDirection(d, false);
            }
            return;
        }

        // everything else looks around (but not behind a menu)
        if (!frontend && lookPointer == -1) {
            lookPointer = id;
            lookX = x;
            lookY = y;
            lookCarryX = lookCarryY = 0f;
        }
    }

    private void pointerMove(MotionEvent event) {
        for (int i = 0; i < event.getPointerCount(); i++) {
            int id = event.getPointerId(i);
            float x = event.getX(i);
            float y = event.getY(i);
            if (id == stickPointer) {
                updateStick(x, y);
            } else if (id == lookPointer) {
                look(x - lookX, y - lookY);
                lookX = x;
                lookY = y;
            }
        }
    }

    private void pointerUp(MotionEvent event, int index) {
        int id = event.getPointerId(index);
        for (Control c : controls) {
            if (c.pointerId == id) {
                release(c);
                c.pointerId = -1;
            }
        }
        if (id == stickPointer)
            releaseStick();
        if (id == lookPointer)
            lookPointer = -1;
    }

    /**
     * A pointer we were tracking is gone from the event, though no ACTION_UP named
     * it: Android can lose one when a system gesture or a second window takes over.
     * Releasing it here keeps a direction or a button from staying held forever.
     */
    private void releaseLostPointers(MotionEvent event) {
        for (Control c : controls) {
            if (c.pointerId != -1 && event.findPointerIndex(c.pointerId) == -1) {
                release(c);
                c.pointerId = -1;
            }
        }
        if (stickPointer != -1 && event.findPointerIndex(stickPointer) == -1)
            releaseStick();
        if (lookPointer != -1 && event.findPointerIndex(lookPointer) == -1)
            lookPointer = -1;
    }

    private void releaseStick() {
        stickPointer = -1;
        stickX = stickHomeX;
        stickY = stickHomeY;
        knobX = stickX;
        knobY = stickY;
        for (int d = 0; d < 4; d++)
            setDirection(d, false);
    }

    private boolean press(Control c, float x, float y) {
        // a mouse button would click whatever the game's invisible pointer is over
        if (frontend && c.mouseButton != 0)
            return false;
        c.pressed = true;
        if (c.keyCode != 0) {
            SDLActivity.onNativeKeyDown(c.keyCode);
        } else {
            mouseMask |= c.mouseButton;
            // no absolute position: the game would read the jump from its last mouse
            // position to the button as camera movement
            SDLActivity.onNativeMouse(mouseMask, MotionEvent.ACTION_DOWN, 0, 0, true);
        }
        return true;
    }

    private void release(Control c) {
        if (!c.pressed)
            return;
        if (c.keyCode != 0) {
            SDLActivity.onNativeKeyUp(c.keyCode);
        } else {
            mouseMask &= ~c.mouseButton;
            SDLActivity.onNativeMouse(mouseMask, MotionEvent.ACTION_UP, 0, 0, true);
        }
        c.pressed = false;
    }

    private void updateStick(float x, float y) {
        // travel from where the thumb landed, not from the drawn ring's centre
        float dx = (x - stickOriginX) / stickRadius;
        float dy = (y - stickOriginY) / stickRadius;
        float length = (float) Math.hypot(dx, dy);

        // the knob stops at the ring; the directions read the same way
        float shownX = dx, shownY = dy;
        if (length > 1f) {
            shownX /= length;
            shownY /= length;
            length = 1f;
        }
        knobX = stickX + shownX * stickRadius * 0.62f;
        knobY = stickY + shownY * stickRadius * 0.62f;

        if (length < STICK_DEAD) {
            for (int d = 0; d < 4; d++)
                setDirection(d, false);
            return;
        }

        // Each axis engages past STICK_ENGAGE and lets go inside STICK_RELEASE, so a
        // hand that holds the phone still doesn't make CJ drift.
        setDirectionHeld(FORWARD, dy < -STICK_ENGAGE, dy < -STICK_RELEASE);
        setDirectionHeld(BACK, dy > STICK_ENGAGE, dy > STICK_RELEASE);
        setDirectionHeld(LEFT, dx < -STICK_ENGAGE, dx < -STICK_RELEASE);
        setDirectionHeld(RIGHT, dx > STICK_ENGAGE, dx > STICK_RELEASE);
    }

    private void setDirectionHeld(int direction, boolean engage, boolean stillOn) {
        if (directionHeld[direction])
            setDirection(direction, stillOn);
        else
            setDirection(direction, engage);
    }

    private void setDirection(int direction, boolean held) {
        if (directionHeld[direction] == held)
            return;
        directionHeld[direction] = held;
        for (int key : DIRECTION_KEYS[direction]) {
            if (held)
                SDLActivity.onNativeKeyDown(key);
            else
                SDLActivity.onNativeKeyUp(key);
        }
    }

    private void look(float dx, float dy) {
        if (frontend)
            return;
        lookCarryX += dx * lookSensitivity * LOOK_SCALE;
        lookCarryY += dy * lookSensitivity * LOOK_SCALE;
        int moveX = (int) lookCarryX;
        int moveY = (int) lookCarryY;
        if (moveX == 0 && moveY == 0)
            return;
        lookCarryX -= moveX;
        lookCarryY -= moveY;
        SDLActivity.onNativeMouse(0, MotionEvent.ACTION_MOVE, moveX, moveY, true);
    }

    /** Releases everything: called when the game pauses, loses focus, or opens a menu. */
    public void releaseAll() {
        for (Control c : controls) {
            if (c.pointerId != -1) {
                release(c);
                c.pointerId = -1;
            }
        }
        releaseStick();
        lookPointer = -1;
        lookCarryX = lookCarryY = 0f;
        mouseMask = 0;
        invalidate();
    }
}
