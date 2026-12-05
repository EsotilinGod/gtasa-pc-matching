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
 * The on-screen console pad, drawn over SDL's surface.
 *
 * The port attaches a virtual SDL game controller at start ("Phone Controls"), so GTA San
 * Andreas runs in its console (joypad) mode even with no controller in the phone. This view
 * feeds that controller:
 *
 *  - the left stick is the pad's left stick (analog movement; the value is scaled by where
 *    the thumb is, so a small push walks and a full push sprints),
 *  - the right stick is the pad's right stick: the camera turns while it is held off centre,
 *    exactly as on a PlayStation,
 *  - the face buttons are Cross (fire / accelerate), Square (sprint / brake), Triangle
 *    (jump / handbrake) and Circle (enter / exit a vehicle),
 *  - the shoulders and triggers are the pad's: L2/R2 cycle weapons on foot and look left/right
 *    in a vehicle, R1 aims or pulls the handbrake,
 *  - Start pauses, Select changes the camera, pressing the left stick ducks or sounds the horn.
 *
 * The game's own Controller Setup menu therefore works, and the pad changes only its labels
 * between foot and vehicle. In a menu the overlay sends the arrow keys and Enter/Escape that
 * the PC front-end already understands, so navigation is the same as before.
 *
 * The pad follows the game: on foot it shows jump and sprint, in a vehicle brake and
 * accelerate, and in a menu the mouse-side buttons disappear so a stray tap can't click an
 * entry. A new touch, a lost pointer, the activity pausing, losing focus or being hidden all
 * release every button and centre every stick, so a missed ACTION_UP can't leave CJ walking.
 */
public class TouchControlsView extends View {

    // SDL_GameControllerAxis: the pads a game controller has
    private static final int AXIS_LEFT_X = 0, AXIS_LEFT_Y = 1, AXIS_RIGHT_X = 2, AXIS_RIGHT_Y = 3;
    private static final int AXIS_TRIGGER_LEFT = 4, AXIS_TRIGGER_RIGHT = 5;

    // SDL_GameControllerButton: the buttons a game controller has
    private static final int PAD_A = 0, PAD_B = 1, PAD_X = 2, PAD_Y = 3;
    private static final int PAD_BACK = 4, PAD_START = 6, PAD_LEFT_STICK = 7;
    private static final int PAD_RIGHT_SHOULDER = 10;

    // what the game's default pad configuration makes of each (ControllerConfig.cpp's
    // InitDefaultControlConfigJoyPad): Cross fires, Square sprints/accelerates, Triangle
    // jumps/brakes, Circle enters and exits, R1 aims/handbrakes, L2 and R2 cycle weapons and
    // look left and right, Select changes the camera, Start pauses, L3 ducks/honks.
    private static final float STICK_DEAD = 0.30f;   // the game's own pad dead zone
    private static final float LOOK_DEAD = 0.26f;
    private static final float MENU_ON = 0.34f;
    private static final float MENU_OFF = 0.22f;
    private static final float LOOK_RATE = 1.0f;     // right stick at full travel, before the launcher's slider

    private static final int FORWARD = 0, BACK = 1, LEFT = 2, RIGHT = 3;
    private static final int[][] MENU_KEYS = {
            {KeyEvent.KEYCODE_DPAD_UP},
            {KeyEvent.KEYCODE_DPAD_DOWN},
            {KeyEvent.KEYCODE_DPAD_LEFT},
            {KeyEvent.KEYCODE_DPAD_RIGHT},
    };

    private static final class Control {
        final String label;
        String menuLabel;          // what the front-end calls it, or null for the same label
        final int padButton;       // -1 for a trigger axis
        final int triggerAxis;     // -1 for a button
        final int menuKey;         // 0: not used in the front-end
        final float nx, ny, nr;    // position and radius, as fractions of the screen

        boolean showInVehicle = true;
        boolean showOnFoot = true;
        boolean showInMenu = false;
        boolean alwaysKey = false;  // a front-end key in play too (the pause button)

        float x, y, r;
        int pointerId = -1;
        boolean pressed;

        Control(String label, int padButton, int triggerAxis, int menuKey, float nx, float ny, float nr) {
            this.label = label;
            this.padButton = padButton;
            this.triggerAxis = triggerAxis;
            this.menuKey = menuKey;
            this.nx = nx;
            this.ny = ny;
            this.nr = nr;
        }

        boolean visible(boolean inVehicle, boolean frontend) {
            return frontend ? showInMenu : (inVehicle ? showInVehicle : showOnFoot);
        }

        String label(boolean frontend) {
            return frontend && menuLabel != null ? menuLabel : label;
        }
    }

    private final float scale;
    private final float opacity;
    private final float lookSensitivity;

    private final List<Control> controls = new ArrayList<Control>();
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint border = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    // the left stick: it appears where the thumb lands, inside the screen
    private float stickX, stickY, stickRadius, knobX, knobY;
    private float stickHomeX, stickHomeY;
    private float stickOriginX, stickOriginY;
    private int stickPointer = -1;
    private int leftAxisX, leftAxisY;
    private final boolean[] directionHeld = new boolean[4];

    // the right stick: a floating stick in the look half of the screen
    private float lookX, lookY, lookRadius, lookKnobX, lookKnobY;
    private int lookPointer = -1;
    private int rightAxisX, rightAxisY;

    private boolean inVehicle;
    private boolean frontend;

    /** Drawn on the overlay so a screenshot tells this build from an older one. */
    private static final String BUILD_TAG = "CONSOLE PAD 0.8";

    public TouchControlsView(Context context, float scale, float opacity, float lookSensitivity) {
        super(context);
        this.scale = scale;
        this.opacity = opacity;
        this.lookSensitivity = lookSensitivity;

        setClickable(true);
        setFocusable(false);

        // face buttons, bottom right, in the pad's diamond
        Control fire = add("FIRE", PAD_A, -1, KeyEvent.KEYCODE_ENTER, 0.880f, 0.760f, 0.088f);
        fire.showInMenu = true;
        fire.menuLabel = "OK";
        Control sprint = add("SPRINT", PAD_X, -1, 0, 0.765f, 0.845f, 0.062f);
        Control jump = add("JUMP", PAD_Y, -1, 0, 0.765f, 0.675f, 0.062f);
        Control enter = add("ENTER", PAD_B, -1, KeyEvent.KEYCODE_ESCAPE, 0.655f, 0.760f, 0.058f);
        enter.showInMenu = true;
        enter.menuLabel = "BACK";

        // triggers and shoulder: weapons on foot, looking and the handbrake in a vehicle
        add("PREV", -1, AXIS_TRIGGER_LEFT, 0, 0.800f, 0.585f, 0.050f);
        add("NEXT", -1, AXIS_TRIGGER_RIGHT, 0, 0.900f, 0.585f, 0.050f);
        add("AIM", PAD_RIGHT_SHOULDER, -1, 0, 0.905f, 0.650f, 0.050f);

        // the pad's menu buttons, top right
        Control menu = add("MENU", PAD_START, -1, KeyEvent.KEYCODE_ESCAPE, 0.972f, 0.075f, 0.045f);
        menu.showInMenu = true;
        menu.alwaysKey = true;
        menu.menuLabel = "PAUSE";
        add("CAM", PAD_BACK, -1, 0, 0.900f, 0.075f, 0.042f);

        // pressing the left stick: duck on foot, horn in a vehicle
        add("DUCK", PAD_LEFT_STICK, -1, 0, 0.690f, 0.930f, 0.045f);

        labelPaint.setTextAlign(Paint.Align.CENTER);
        labelPaint.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
    }

    private Control add(String label, int padButton, int triggerAxis, int menuKey, float nx, float ny, float nr) {
        Control control = new Control(label, padButton, triggerAxis, menuKey, nx, ny, nr);
        controls.add(control);
        return control;
    }

    private static native void nativePadAxis(int axis, int value);

    private static native void nativePadButton(int button, boolean down);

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
        lookRadius = unit * 0.120f * scale;
        for (Control c : controls) {
            c.x = w * c.nx;
            c.y = h * c.ny;
            c.r = unit * c.nr * scale;
        }
    }

    // A touch can end without an ACTION_UP: the system takes the gesture, the activity goes
    // away, or the window is hidden. Releasing here is the safety net that keeps a held stick
    // or button from moving CJ while nobody is touching.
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

        // the left stick
        fill.setStyle(Paint.Style.FILL);
        fill.setColor(Color.argb((int) (a * 0.28f), 10, 12, 14));
        canvas.drawCircle(stickX, stickY, stickRadius, fill);
        border.setStyle(Paint.Style.STROKE);
        border.setStrokeWidth(Math.max(2f, stickRadius * 0.045f));
        border.setColor(Color.argb((int) (a * 0.55f), 235, 238, 240));
        canvas.drawCircle(stickX, stickY, stickRadius, border);
        fill.setColor(Color.argb((int) (a * 0.62f), 240, 243, 245));
        canvas.drawCircle(knobX, knobY, stickRadius * 0.42f, fill);

        // the right stick, only while a thumb is on it
        if (lookPointer != -1) {
            fill.setColor(Color.argb((int) (a * 0.20f), 10, 12, 14));
            canvas.drawCircle(lookX, lookY, lookRadius, fill);
            border.setColor(Color.argb((int) (a * 0.45f), 235, 238, 240));
            canvas.drawCircle(lookX, lookY, lookRadius, border);
            fill.setColor(Color.argb((int) (a * 0.55f), 240, 243, 245));
            canvas.drawCircle(lookKnobX, lookKnobY, lookRadius * 0.36f, fill);
        }

        // the buttons
        for (Control c : controls) {
            if (!c.visible(inVehicle, frontend))
                continue;
            int accent = accentColor(c);
            int ar = Color.red(accent), ag = Color.green(accent), ab = Color.blue(accent);
            int fillAlpha = (int) (a * (c.pressed ? 0.70f : 0.30f));
            fill.setStyle(Paint.Style.FILL);
            fill.setColor(Color.argb(fillAlpha, ar, ag, ab));
            canvas.drawCircle(c.x, c.y, c.r, fill);

            border.setStyle(Paint.Style.STROKE);
            border.setStrokeWidth(Math.max(2f, c.r * 0.075f));
            border.setColor(c.pressed ? Color.argb(a, ar, ag, ab)
                                      : Color.argb((int) (a * 0.90f), ar, ag, ab));
            canvas.drawCircle(c.x, c.y, c.r, border);

            String label;
            if (frontend) {
                label = c.label(true);
            } else if (inVehicle) {
                label = vehicleLabel(c);
            } else {
                label = c.label;
            }
            float textSize = c.r * 1.65f / Math.max(2, label.length());
            textSize = Math.max(c.r * 0.34f, Math.min(c.r * 0.66f, textSize));
            labelPaint.setTextSize(textSize);
            labelPaint.setColor(Color.argb(a, 245, 247, 248));
            Paint.FontMetrics f = labelPaint.getFontMetrics();
            canvas.drawText(label, c.x, c.y - (f.ascent + f.descent) * 0.5f, labelPaint);
        }

        // a small build tag, so a screenshot shows which controls are running
        labelPaint.setTextAlign(Paint.Align.LEFT);
        labelPaint.setTextSize(Math.max(18f, getWidth() * 0.024f));
        labelPaint.setColor(Color.argb((int) (a * 0.62f), 156, 204, 101));
        canvas.drawText(BUILD_TAG, getWidth() * 0.022f, getHeight() * 0.032f, labelPaint);
        labelPaint.setTextAlign(Paint.Align.CENTER);
    }

    /** The PlayStation pad's colours: Cross blue, Circle red, Square pink, Triangle green. */
    private int accentColor(Control c) {
        switch (c.padButton) {
            case PAD_A:
                return 0xFF4D8FE0;
            case PAD_B:
                return 0xFFE05A4D;
            case PAD_X:
                return 0xFFE05A9E;
            case PAD_Y:
                return 0xFF58B85C;
            case PAD_RIGHT_SHOULDER:
                return 0xFFE0A94D;
            case PAD_START:
                return 0xFFE8ECEE;
            case PAD_BACK:
                return 0xFFA9B4BB;
            default:
                return 0xFF8FA0AC;
        }
    }

    private String vehicleLabel(Control c) {
        if (c.label.equals("FIRE"))
            return "FIRE";
        if (c.label.equals("SPRINT"))
            return "GO";
        if (c.label.equals("JUMP"))
            return "BRAKE";
        if (c.label.equals("ENTER"))
            return "EXIT";
        if (c.label.equals("AIM"))
            return "BRAKE";
        if (c.label.equals("PREV"))
            return "LOOK L";
        if (c.label.equals("NEXT"))
            return "LOOK R";
        if (c.label.equals("DUCK"))
            return "HORN";
        return c.label;
    }

    // ---- the game's state ------------------------------------------------

    /**
     * Called when the game starts or stops a vehicle and when a menu opens or closes.
     * The pad changes with it, and a menu releases everything so a direction held when the
     * menu opened cannot move CJ behind it.
     */
    public void setGameState(boolean vehicle, boolean menu) {
        if (vehicle != inVehicle) {
            for (Control c : controls) {
                if (c.pressed && !c.visible(vehicle, frontend)) {
                    release(c);
                    c.pointerId = -1;
                }
            }
            inVehicle = vehicle;
            invalidate();
        }
        if (menu != frontend) {
            releaseAll();
            frontend = menu;
            invalidate();
        }
    }

    // ---- touch -----------------------------------------------------------

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                // A down starts a gesture. Anything still marked held is a touch Android never
                // sent the end of: let it go before this one starts, or a lost up leaves CJ
                // walking on his own.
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
            if (!c.visible(inVehicle, frontend))
                continue;
            float dx = x - c.x, dy = y - c.y;
            float distance = (float) Math.hypot(dx, dy);
            if (distance <= c.r * 1.15f && distance < best) {
                hit = c;
                best = distance;
            }
        }
        if (hit != null) {
            if (hit.pointerId == -1 && press(hit))
                hit.pointerId = id;
            return;
        }

        // the left part of the screen is the movement stick: it appears where the thumb lands,
        // so it can be kept off the radar at the bottom left
        if (x < getWidth() * 0.45f) {
            if (stickPointer == -1) {
                stickPointer = id;
                stickOriginX = x;
                stickOriginY = y;
                stickX = Math.max(stickRadius * 0.7f,
                        Math.min(x, getWidth() * 0.45f - stickRadius * 0.3f));
                stickY = Math.max(stickRadius * 0.7f,
                        Math.min(y, getHeight() - stickRadius * 0.7f));
                knobX = stickX;
                knobY = stickY;
                // a direction a lost touch left held goes with the new one
                for (int d = 0; d < 4; d++)
                    setMenuDirection(d, false);
            }
            return;
        }

        // everything else is the camera stick (but not behind a menu)
        if (!frontend && lookPointer == -1) {
            lookPointer = id;
            lookX = Math.max(lookRadius * 0.7f,
                    Math.min(x, getWidth() * 0.45f + (getWidth() * 0.55f) - lookRadius * 0.7f));
            lookY = Math.max(lookRadius * 0.7f, Math.min(y, getHeight() - lookRadius * 0.7f));
            lookKnobX = lookX;
            lookKnobY = lookY;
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
                updateLook(x, y);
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
            releaseLook();
    }

    /**
     * A pointer we were tracking is gone from the event, though no ACTION_UP named it:
     * Android can lose one when a system gesture or a second window takes over. Releasing
     * it here keeps a direction or a button from staying held forever.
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
            releaseLook();
    }

    private void releaseStick() {
        stickPointer = -1;
        stickX = stickHomeX;
        stickY = stickHomeY;
        knobX = stickX;
        knobY = stickY;
        if (frontend) {
            for (int d = 0; d < 4; d++)
                setMenuDirection(d, false);
        } else {
            setAxis(AXIS_LEFT_X, 0);
            setAxis(AXIS_LEFT_Y, 0);
        }
    }

    private void releaseLook() {
        lookPointer = -1;
        setAxis(AXIS_RIGHT_X, 0);
        setAxis(AXIS_RIGHT_Y, 0);
    }

    private boolean press(Control c) {
        c.pressed = true;
        if (c.alwaysKey) {
            SDLActivity.onNativeKeyDown(c.menuKey);
        } else if (frontend) {
            if (c.menuKey != 0)
                SDLActivity.onNativeKeyDown(c.menuKey);
        } else if (c.triggerAxis != -1) {
            setAxis(c.triggerAxis, 32767);
        } else {
            nativePadButton(c.padButton, true);
        }
        return true;
    }

    private void release(Control c) {
        if (!c.pressed)
            return;
        if (c.alwaysKey) {
            SDLActivity.onNativeKeyUp(c.menuKey);
        } else if (frontend) {
            if (c.menuKey != 0)
                SDLActivity.onNativeKeyUp(c.menuKey);
        } else if (c.triggerAxis != -1) {
            setAxis(c.triggerAxis, 0);
        } else {
            nativePadButton(c.padButton, false);
        }
        c.pressed = false;
    }

    private void updateStick(float x, float y) {
        // travel from where the thumb landed, not from the drawn ring's centre
        float dx = (x - stickOriginX) / stickRadius;
        float dy = (y - stickOriginY) / stickRadius;
        float length = (float) Math.hypot(dx, dy);

        float shownX = dx, shownY = dy;
        if (length > 1f) {
            shownX /= length;
            shownY /= length;
            length = 1f;
        }
        knobX = stickX + shownX * stickRadius * 0.62f;
        knobY = stickY + shownY * stickRadius * 0.62f;

        if (frontend) {
            updateMenuDirection(FORWARD, -dy);
            updateMenuDirection(BACK, dy);
            updateMenuDirection(LEFT, -dx);
            updateMenuDirection(RIGHT, dx);
            return;
        }

        // the pad's own dead zone is 0.3 of the radius in CapturePad; below it the stick is
        // centred, and the knob still follows the thumb so the pad feels alive
        if (length < STICK_DEAD) {
            setAxis(AXIS_LEFT_X, 0);
            setAxis(AXIS_LEFT_Y, 0);
            return;
        }
        setAxis(AXIS_LEFT_X, (int) (shownX * 32767f));
        setAxis(AXIS_LEFT_Y, (int) (shownY * 32767f));
    }

    private void updateLook(float x, float y) {
        // the right stick is rate based: how far it is pushed is how fast the camera turns
        float dx = (x - lookX) / lookRadius;
        float dy = (y - lookY) / lookRadius;
        float length = (float) Math.hypot(dx, dy);
        float shownX = dx, shownY = dy;
        if (length > 1f) {
            shownX /= length;
            shownY /= length;
            length = 1f;
        }
        lookKnobX = lookX + shownX * lookRadius * 0.62f;
        lookKnobY = lookY + shownY * lookRadius * 0.62f;

        if (length < LOOK_DEAD) {
            setAxis(AXIS_RIGHT_X, 0);
            setAxis(AXIS_RIGHT_Y, 0);
            return;
        }
        float rate = Math.min(1f, lookSensitivity * LOOK_RATE);
        setAxis(AXIS_RIGHT_X, (int) (shownX * 32767f * rate));
        setAxis(AXIS_RIGHT_Y, (int) (shownY * 32767f * rate));
    }

    private void setAxis(int axis, int value) {
        // only send a change: SDL's event queue and the game's pad code both read these, and
        // a stream of identical values would keep the event thread busy
        if (axis == AXIS_LEFT_X) {
            if (leftAxisX == value)
                return;
            leftAxisX = value;
        } else if (axis == AXIS_LEFT_Y) {
            if (leftAxisY == value)
                return;
            leftAxisY = value;
        } else if (axis == AXIS_RIGHT_X) {
            if (rightAxisX == value)
                return;
            rightAxisX = value;
        } else if (axis == AXIS_RIGHT_Y) {
            if (rightAxisY == value)
                return;
            rightAxisY = value;
        }
        nativePadAxis(axis, value);
    }

    private void updateMenuDirection(int direction, float amount) {
        // hysteresis, so a thumb resting on a threshold doesn't scroll a menu forever
        float threshold = directionHeld[direction] ? MENU_OFF : MENU_ON;
        setMenuDirection(direction, amount > threshold);
    }

    private void setMenuDirection(int direction, boolean on) {
        if (directionHeld[direction] == on)
            return;
        directionHeld[direction] = on;
        for (int key : MENU_KEYS[direction]) {
            if (on)
                SDLActivity.onNativeKeyDown(key);
            else
                SDLActivity.onNativeKeyUp(key);
        }
    }

    /** Releases everything: called when the game pauses, loses focus, or opens a menu. */
    public void releaseAll() {
        for (Control c : controls) {
            if (c.pointerId != -1 || c.pressed) {
                release(c);
                c.pointerId = -1;
            }
        }
        releaseStick();
        releaseLook();
        for (int d = 0; d < 4; d++)
            setMenuDirection(d, false);
        setAxis(AXIS_TRIGGER_LEFT, 0);
        setAxis(AXIS_TRIGGER_RIGHT, 0);
        invalidate();
    }
}
