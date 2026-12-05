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
 * Multi-touch: one finger can hold the stick while another looks and a third fires.
 */
public class TouchControlsView extends View {

    private static final class Control {
        final String label;
        final int keyCode;       // 0 for a mouse button
        final int mouseButton;   // MotionEvent.BUTTON_PRIMARY or BUTTON_SECONDARY
        final float nx, ny, nr;  // position and radius, as fractions of the screen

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
    }

    // the movement directions, each sent as a letter and an arrow key
    private static final int FORWARD = 0, BACK = 1, LEFT = 2, RIGHT = 3;
    private static final int[][] DIRECTION_KEYS = {
            {KeyEvent.KEYCODE_W, KeyEvent.KEYCODE_DPAD_UP},
            {KeyEvent.KEYCODE_S, KeyEvent.KEYCODE_DPAD_DOWN},
            {KeyEvent.KEYCODE_A, KeyEvent.KEYCODE_DPAD_LEFT},
            {KeyEvent.KEYCODE_D, KeyEvent.KEYCODE_DPAD_RIGHT},
    };

    private final float scale;
    private final float opacity;
    private final float lookSensitivity;

    private final List<Control> controls = new ArrayList<Control>();
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint border = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private float stickX, stickY, stickRadius, knobX, knobY;
    private float stickHomeX, stickHomeY;
    private int stickPointer = -1;
    private final boolean[] directionHeld = new boolean[4];

    private int lookPointer = -1;
    private float lookX, lookY, lookCarryX, lookCarryY;

    private int mouseMask;

    public TouchControlsView(Context context, float scale, float opacity, float lookSensitivity) {
        super(context);
        this.scale = scale;
        this.opacity = opacity;
        this.lookSensitivity = lookSensitivity;

        setClickable(true);
        setFocusable(false);

        // the main cluster, bottom right
        add("FIRE", 0, MotionEvent.BUTTON_PRIMARY, 0.885f, 0.755f, 0.090f);
        add("AIM", 0, MotionEvent.BUTTON_SECONDARY, 0.775f, 0.845f, 0.062f);
        add("JUMP", KeyEvent.KEYCODE_SHIFT_LEFT, 0, 0.775f, 0.665f, 0.062f);
        add("RUN", KeyEvent.KEYCODE_SPACE, 0, 0.665f, 0.755f, 0.062f);

        // vehicle and menu keys, above the cluster
        add("USE", KeyEvent.KEYCODE_F, 0, 0.905f, 0.585f, 0.052f);
        add("OK", KeyEvent.KEYCODE_ENTER, 0, 0.808f, 0.560f, 0.050f);
        add("CAM", KeyEvent.KEYCODE_V, 0, 0.905f, 0.445f, 0.045f);

        // top right: weapons and the pause menu
        add("PREV", KeyEvent.KEYCODE_Q, 0, 0.855f, 0.105f, 0.042f);
        add("NEXT", KeyEvent.KEYCODE_E, 0, 0.925f, 0.105f, 0.042f);
        add("MENU", KeyEvent.KEYCODE_ESCAPE, 0, 0.978f, 0.105f, 0.046f);

        labelPaint.setTextAlign(Paint.Align.CENTER);
        labelPaint.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
    }

    private void add(String label, int keyCode, int mouseButton, float nx, float ny, float nr) {
        controls.add(new Control(label, keyCode, mouseButton, nx, ny, nr));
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

            float textSize = c.r * 1.65f / Math.max(2, c.label.length());
            textSize = Math.max(c.r * 0.34f, Math.min(c.r * 0.66f, textSize));
            labelPaint.setTextSize(textSize);
            labelPaint.setColor(Color.argb(a, 245, 247, 248));
            Paint.FontMetrics f = labelPaint.getFontMetrics();
            canvas.drawText(c.label, c.x, c.y - (f.ascent + f.descent) * 0.5f, labelPaint);
        }
    }

    // ---- touch -----------------------------------------------------------

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                pointerDown(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_MOVE:
                pointerMove(event);
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                pointerUp(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_CANCEL:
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
            float dx = x - c.x, dy = y - c.y;
            float distance = (float) Math.hypot(dx, dy);
            if (distance <= c.r * 1.12f && distance < best) {
                hit = c;
                best = distance;
            }
        }
        if (hit != null) {
            if (hit.pointerId == -1) {
                hit.pointerId = id;
                press(hit, x, y);
            }
            return;
        }

        // the left part of the screen is the movement stick: it appears where the thumb
        // lands, so it can be kept off the radar at the bottom left
        if (x < getWidth() * 0.45f) {
            if (stickPointer == -1) {
                stickPointer = id;
                stickX = Math.max(stickRadius * 0.7f,
                        Math.min(x, getWidth() * 0.45f - stickRadius * 0.3f));
                stickY = Math.max(stickRadius * 0.7f,
                        Math.min(y, getHeight() - stickRadius * 0.7f));
                knobX = stickX;
                knobY = stickY;
                updateStick(x, y);
            }
            return;
        }

        // everything else looks around
        if (lookPointer == -1) {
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
        if (id == stickPointer) {
            stickPointer = -1;
            stickX = stickHomeX;
            stickY = stickHomeY;
            knobX = stickX;
            knobY = stickY;
            setDirection(FORWARD, false);
            setDirection(BACK, false);
            setDirection(LEFT, false);
            setDirection(RIGHT, false);
        }
        if (id == lookPointer)
            lookPointer = -1;
    }

    private void press(Control c, float x, float y) {
        if (c.keyCode != 0) {
            SDLActivity.onNativeKeyDown(c.keyCode);
        } else {
            mouseMask |= c.mouseButton;
            SDLActivity.onNativeMouse(mouseMask, MotionEvent.ACTION_DOWN, x, y, false);
        }
        c.pressed = true;
    }

    private void release(Control c) {
        if (!c.pressed)
            return;
        if (c.keyCode != 0) {
            SDLActivity.onNativeKeyUp(c.keyCode);
        } else {
            mouseMask &= ~c.mouseButton;
            // the release happens where the button is, not wherever the last look ended
            SDLActivity.onNativeMouse(mouseMask, MotionEvent.ACTION_UP, c.x, c.y, false);
        }
        c.pressed = false;
    }

    private void updateStick(float x, float y) {
        float dx = (x - stickX) / stickRadius;
        float dy = (y - stickY) / stickRadius;
        float length = (float) Math.hypot(dx, dy);
        if (length > 1f) {
            dx /= length;
            dy /= length;
            length = 1f;
        }
        knobX = stickX + dx * stickRadius * 0.62f;
        knobY = stickY + dy * stickRadius * 0.62f;

        // thirds of the stick, so a direction is held until the thumb leaves it
        float threshold = 0.30f;
        setDirection(FORWARD, dy < -threshold);
        setDirection(BACK, dy > threshold);
        setDirection(LEFT, dx < -threshold);
        setDirection(RIGHT, dx > threshold);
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
        lookCarryX += dx * lookSensitivity;
        lookCarryY += dy * lookSensitivity;
        int moveX = (int) lookCarryX;
        int moveY = (int) lookCarryY;
        if (moveX == 0 && moveY == 0)
            return;
        lookCarryX -= moveX;
        lookCarryY -= moveY;
        SDLActivity.onNativeMouse(0, MotionEvent.ACTION_MOVE, moveX, moveY, true);
    }

    /** Releases everything: called when the game pauses or loses focus. */
    public void releaseAll() {
        for (Control c : controls) {
            if (c.pointerId != -1) {
                release(c);
                c.pointerId = -1;
            }
        }
        stickPointer = -1;
        for (int d = 0; d < 4; d++)
            setDirection(d, false);
        lookPointer = -1;
        mouseMask = 0;
        stickX = stickHomeX;
        stickY = stickHomeY;
        knobX = stickX;
        knobY = stickY;
        invalidate();
    }
}
