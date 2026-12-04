/*
 * Build 2 of the Android port: the SDL2 backend.
 *
 * SDL2 now owns the window, the GL ES 2 context, input and lifecycle, through
 * its Android activity (org.libsdl.app.SDLActivity). The game's platform layer
 * will sit on this exact interface in build 3. For now the same colour-band
 * scene as build 1 proves the whole chain: Gradle -> SDLActivity -> JNI ->
 * SDL_main -> GL ES 2 -> swap.
 */

#include <SDL.h>

#include <GLES2/gl2.h>

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define LOG_TAG "gtasa-android"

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

    switch ((int)(h * 6.0f) % 6) {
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

static void draw(float hue, double t, int w, int h)
{
    float r, g, b;

    glViewport(0, 0, w, h);
    glDisable(GL_SCISSOR_TEST);

    hsv_to_rgb(hue, 0.55f, 0.10f, &r, &g, &b);
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glEnable(GL_SCISSOR_TEST);
    const int bands = 9;
    int band_h = h / bands;
    for (int i = 0; i < bands; i++) {
        float phase = (float)t * 0.15f + (float)i / (float)bands;
        float hh = fmodf(hue + phase, 1.0f);
        hsv_to_rgb(hh, 0.75f, 0.95f, &r, &g, &b);

        int offset = (int)(fmodf((float)t * 90.0f + (float)i * 47.0f,
                                 (float)(w + 240))) - 120;
        int bw = w / 3;
        int x = offset < 0 ? 0 : offset;
        int cw = offset < 0 ? bw + offset : bw;
        if (cw < 1) {
            cw = 1;
        }

        glScissor(x, i * band_h, cw, band_h - 2);
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    SDL_Log("GTA SA Android port, build 2 (SDL2 %d.%d.%d), compiled %s %s",
            SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL,
            __DATE__, __TIME__);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    SDL_Window *window = SDL_CreateWindow(
        "GTA SA Port", 0, 0, 0, 0,
        SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN);
    if (window == NULL) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (context == NULL) {
        SDL_Log("SDL_GL_CreateContext failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(window, context);
    SDL_GL_SetSwapInterval(1);

    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(window, &w, &h);

    SDL_Log("GL: %s | %s", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    SDL_Log("drawable %dx%d, video driver %s", w, h, SDL_GetCurrentVideoDriver());

    bool running = true;
    bool paused = false;
    float hue = 0.58f;
    double started = now_seconds();
    double fps_mark = started;
    int frames = 0;

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_QUIT:
                running = false;
                break;

            case SDL_APP_WILLENTERBACKGROUND:
                SDL_Log("background");
                paused = true;
                break;

            case SDL_APP_DIDENTERFOREGROUND:
                SDL_Log("foreground");
                paused = false;
                break;

            case SDL_FINGERDOWN:
            case SDL_FINGERMOTION:
                hue = fmodf(event.tfinger.x + 0.0001f, 1.0f);
                if (event.type == SDL_FINGERDOWN) {
                    SDL_Log("touch %.2f,%.2f -> hue %.2f",
                            event.tfinger.x, event.tfinger.y, hue);
                }
                break;

            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEMOTION:
                if (w > 0) {
                    hue = fmodf((float)event.motion.x / (float)w + 0.0001f, 1.0f);
                }
                break;

            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                    event.window.event == SDL_WINDOWEVENT_RESIZED) {
                    SDL_GL_GetDrawableSize(window, &w, &h);
                    SDL_Log("resized %dx%d", w, h);
                }
                break;

            default:
                break;
            }
        }

        if (paused) {
            SDL_Delay(50);
            continue;
        }

        draw(hue, now_seconds() - started, w, h);
        SDL_GL_SwapWindow(window);

        frames++;
        double now = now_seconds();
        if (now - fps_mark >= 2.0) {
            SDL_Log("%.1f fps, %dx%d, hue %.2f",
                    (double)frames / (now - fps_mark), w, h, hue);
            frames = 0;
            fps_mark = now;
        }
    }

    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    SDL_Log("exit");
    return 0;
}
