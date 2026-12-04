/*
 * Build 1 of the Android port: toolchain, window and GL ES 2 proof.
 *
 * This is deliberately not the game yet. It opens a fullscreen EGL surface on
 * android.app.NativeActivity, clears it with an animated pattern and reacts to
 * touch, so the APK pipeline (NDK, CMake, Gradle, signing, install) is proven
 * end to end before the port's platform layer is wired in.
 */

#include <android/input.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>

#include <EGL/egl.h>
#include <GLES2/gl2.h>

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#define LOG_TAG "gtasa-android"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

typedef struct {
    struct android_app *app;

    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;

    int32_t width;
    int32_t height;

    bool have_surface;
    bool animating;

    float hue;          /* 0..1, moved by touch */
    double started_at;
    double fps_mark;
    int frames;
} app_state;

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void hsv_to_rgb(float h, float s, float v, float *r, float *g, float *b)
{
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h * 6.0f, 2.0f) - 1.0f));
    float m = v - c;
    float rr = 0.0f, gg = 0.0f, bb = 0.0f;

    int sector = (int)(h * 6.0f) % 6;
    switch (sector) {
    case 0: rr = c; gg = x; break;
    case 1: rr = x; gg = c; break;
    case 2: gg = c; bb = x; break;
    case 3: gg = x; bb = c; break;
    case 4: rr = x; bb = c; break;
    default: rr = c; bb = x; break;
    }

    *r = rr + m;
    *g = gg + m;
    *b = bb + m;
}

static bool egl_start(app_state *s)
{
    if (s->app->window == NULL) {
        return false;
    }

    s->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (s->display == EGL_NO_DISPLAY) {
        LOGE("eglGetDisplay failed");
        return false;
    }

    EGLint major = 0, minor = 0;
    if (!eglInitialize(s->display, &major, &minor)) {
        LOGE("eglInitialize failed: 0x%x", eglGetError());
        return false;
    }
    LOGI("EGL %d.%d", major, minor);

    const EGLint config_attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 16,
        EGL_NONE
    };

    EGLConfig config;
    EGLint num_configs = 0;
    if (!eglChooseConfig(s->display, config_attribs, &config, 1, &num_configs) ||
        num_configs < 1) {
        LOGE("eglChooseConfig found no ES2 window config: 0x%x", eglGetError());
        return false;
    }

    EGLint native_format = 0;
    eglGetConfigAttrib(s->display, config, EGL_NATIVE_VISUAL_ID, &native_format);
    ANativeWindow_setBuffersGeometry(s->app->window, 0, 0, native_format);

    s->surface = eglCreateWindowSurface(s->display, config, s->app->window, NULL);
    if (s->surface == EGL_NO_SURFACE) {
        LOGE("eglCreateWindowSurface failed: 0x%x", eglGetError());
        return false;
    }

    const EGLint context_attribs[] = {
        EGL_CONTEXT_CLIENT_VERSION, 2,
        EGL_NONE
    };
    s->context = eglCreateContext(s->display, config, EGL_NO_CONTEXT, context_attribs);
    if (s->context == EGL_NO_CONTEXT) {
        LOGE("eglCreateContext failed: 0x%x", eglGetError());
        return false;
    }

    if (!eglMakeCurrent(s->display, s->surface, s->surface, s->context)) {
        LOGE("eglMakeCurrent failed: 0x%x", eglGetError());
        return false;
    }

    eglSwapInterval(s->display, 1);
    eglQuerySurface(s->display, s->surface, EGL_WIDTH, &s->width);
    eglQuerySurface(s->display, s->surface, EGL_HEIGHT, &s->height);

    LOGI("GL ES: %s | %s", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    LOGI("surface %dx%d", s->width, s->height);

    s->have_surface = true;
    s->fps_mark = now_seconds();
    s->frames = 0;
    return true;
}

static void egl_stop(app_state *s)
{
    if (s->display != EGL_NO_DISPLAY) {
        eglMakeCurrent(s->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (s->context != EGL_NO_CONTEXT) {
            eglDestroyContext(s->display, s->context);
        }
        if (s->surface != EGL_NO_SURFACE) {
            eglDestroySurface(s->display, s->surface);
        }
        eglTerminate(s->display);
    }

    s->display = EGL_NO_DISPLAY;
    s->surface = EGL_NO_SURFACE;
    s->context = EGL_NO_CONTEXT;
    s->have_surface = false;
}

static void draw_frame(app_state *s)
{
    if (!s->have_surface) {
        return;
    }

    if (s->width <= 0 || s->height <= 0) {
        eglQuerySurface(s->display, s->surface, EGL_WIDTH, &s->width);
        eglQuerySurface(s->display, s->surface, EGL_HEIGHT, &s->height);
    }

    double t = now_seconds() - s->started_at;

    float r, g, b;
    hsv_to_rgb(s->hue, 0.55f, 0.10f, &r, &g, &b);

    glViewport(0, 0, s->width, s->height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    /* A few scrolling bands, so a frozen frame is obvious at a glance. */
    glEnable(GL_SCISSOR_TEST);
    const int bands = 9;
    int band_h = s->height / bands;
    for (int i = 0; i < bands; i++) {
        float phase = (float)t * 0.15f + (float)i / (float)bands;
        float h = fmodf(s->hue + phase, 1.0f);
        hsv_to_rgb(h, 0.75f, 0.95f, &r, &g, &b);

        int offset = (int)(fmodf((float)t * 90.0f + (float)i * 47.0f,
                                 (float)(s->width + 240))) - 120;
        int x = offset;
        int w = s->width / 3;

        glScissor(x < 0 ? 0 : x,
                  i * band_h,
                  x < 0 ? w + x : w,
                  band_h - 2);
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);

    eglSwapBuffers(s->display, s->surface);

    s->frames++;
    double now = now_seconds();
    if (now - s->fps_mark >= 2.0) {
        LOGI("%.1f fps, %dx%d, hue %.2f",
             (double)s->frames / (now - s->fps_mark),
             s->width, s->height, s->hue);
        s->frames = 0;
        s->fps_mark = now;
    }
}

static int32_t handle_input(struct android_app *app, AInputEvent *event)
{
    app_state *s = (app_state *)app->userData;

    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION) {
        return 0;
    }

    int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    if (action == AMOTION_EVENT_ACTION_DOWN ||
        action == AMOTION_EVENT_ACTION_MOVE ||
        action == AMOTION_EVENT_ACTION_POINTER_DOWN) {

        size_t index = (size_t)(AMotionEvent_getAction(event) >>
                                AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        float x = AMotionEvent_getX(event, index);
        float y = AMotionEvent_getY(event, index);

        if (s->width > 0) {
            s->hue = fmodf(x / (float)s->width + 0.0001f, 1.0f);
        }
        if (action != AMOTION_EVENT_ACTION_MOVE) {
            LOGI("touch %.0f,%.0f -> hue %.2f", x, y, s->hue);
        }
        return 1;
    }

    return 0;
}

static void handle_cmd(struct android_app *app, int32_t cmd)
{
    app_state *s = (app_state *)app->userData;

    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        LOGI("APP_CMD_INIT_WINDOW");
        if (s->app->window != NULL) {
            if (!s->have_surface) {
                egl_start(s);
            }
            s->animating = true;
        }
        break;

    case APP_CMD_TERM_WINDOW:
        LOGI("APP_CMD_TERM_WINDOW");
        egl_stop(s);
        break;

    case APP_CMD_GAINED_FOCUS:
        LOGI("APP_CMD_GAINED_FOCUS");
        s->animating = true;
        break;

    case APP_CMD_LOST_FOCUS:
        LOGI("APP_CMD_LOST_FOCUS");
        s->animating = false;
        break;

    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONFIG_CHANGED:
        if (s->have_surface) {
            eglQuerySurface(s->display, s->surface, EGL_WIDTH, &s->width);
            eglQuerySurface(s->display, s->surface, EGL_HEIGHT, &s->height);
            LOGI("resized to %dx%d", s->width, s->height);
        }
        break;

    case APP_CMD_DESTROY:
        LOGI("APP_CMD_DESTROY");
        egl_stop(s);
        break;

    default:
        break;
    }
}

void android_main(struct android_app *app)
{
    app_state state;
    memset(&state, 0, sizeof(state));
    state.app = app;
    state.display = EGL_NO_DISPLAY;
    state.surface = EGL_NO_SURFACE;
    state.context = EGL_NO_CONTEXT;
    state.hue = 0.58f;
    state.animating = true;
    state.started_at = now_seconds();

    app->userData = &state;
    app->onAppCmd = handle_cmd;
    app->onInputEvent = handle_input;

    LOGI("GTA SA Android port, build 1 (%s %s)", __DATE__, __TIME__);

    while (true) {
        int events = 0;
        struct android_poll_source *source = NULL;

        int timeout = (state.have_surface && state.animating) ? 0 : -1;
        while (ALooper_pollOnce(timeout, NULL, &events, (void **)&source) >= 0) {
            if (source != NULL) {
                source->process(app, source);
            }
            if (app->destroyRequested) {
                egl_stop(&state);
                LOGI("exit");
                return;
            }
            timeout = 0;
        }

        if (state.have_surface && state.animating) {
            draw_frame(&state);
        }
    }
}
