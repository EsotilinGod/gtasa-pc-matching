/*
 * The Android entry point.
 *
 * SDLActivity loads libSDL2.so and libmain.so and calls SDL_main (SDL.h renames
 * main() to it). This sets up the folders the game expects, redirects the
 * game's stdout/stderr to logcat, and runs the Linux port's entry point
 * (port/linux/platform/osw_linux.cpp, gtasa_main).
 *
 * The game files are the player's own: /storage/emulated/0/GTA-SA must hold
 * models/, data/, audio/ ... (models/gta3.img and data/gta.dat are checked by
 * PortSelectDataDirectory). Nothing of the game ships in the APK.
 */

#include <SDL.h>

#include <android/log.h>

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOG_TAG "gtasa-android"

/* The folder the player copies the PC game into (GateActivity checks it too). */
#define GAME_DIR "/storage/emulated/0/GTA-SA"

extern int gtasa_main(int argc, char **argv);

/* ---- the game's stdout/stderr into logcat --------------------------------- */

static void *logcat_reader(void *arg)
{
    int fd = (int)(intptr_t)arg;
    char buffer[1024];

    for (;;) {
        ssize_t n = read(fd, buffer, sizeof(buffer) - 1);
        if (n <= 0)
            break;
        buffer[n] = 0;
        __android_log_write(ANDROID_LOG_INFO, LOG_TAG, buffer);
    }
    return NULL;
}

static void logcat_start(void)
{
    int fds[2];
    pthread_t thread;

    if (pipe(fds) != 0)
        return;
    dup2(fds[1], STDOUT_FILENO);
    dup2(fds[1], STDERR_FILENO);
    close(fds[1]);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    if (pthread_create(&thread, NULL, logcat_reader, (void *)(intptr_t)fds[0]) == 0)
        pthread_detach(thread);
}

/* ---- the folders --------------------------------------------------------- */

static int game_files_at(const char *dir)
{
    char path[1024];

    snprintf(path, sizeof(path), "%s/models/gta3.img", dir);
    if (access(path, R_OK) != 0)
        return 0;
    snprintf(path, sizeof(path), "%s/data/gta.dat", dir);
    return access(path, R_OK) == 0;
}

int main(int argc, char **argv)
{
    static char game[1024];
    static char user[1024];
    const char *dir = GAME_DIR;
    const char *external, *internal;
    char *args[2];
    int result;

    (void)argc;
    (void)argv;

    logcat_start();

    /* the player's folder, else the app's own external/internal folders */
    if (!game_files_at(dir)) {
        external = SDL_AndroidGetExternalStoragePath();
        if (external) {
            snprintf(game, sizeof(game), "%s/game", external);
            if (game_files_at(game))
                dir = game;
        }
    }
    if (!game_files_at(dir)) {
        internal = SDL_AndroidGetInternalStoragePath();
        if (internal) {
            snprintf(game, sizeof(game), "%s/game", internal);
            if (game_files_at(game))
                dir = game;
        }
    }

    internal = SDL_AndroidGetInternalStoragePath();
    if (internal)
        snprintf(user, sizeof(user), "%s/user", internal);
    else
        snprintf(user, sizeof(user), "/data/data/mu.alma.gtasa.port/files/user");
    mkdir(user, 0770);

    setenv("GTASA_DATA", dir, 1);
    setenv("GTASA_USER_DIR", user, 1);

    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "game data %s", dir);
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "user files %s", user);

    if (chdir(dir) != 0)
        __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "chdir %s failed", dir);

    /* the game reads argc/argv for --data and friends; the folders are set above */
    args[0] = (char *)"gta_sa";
    args[1] = NULL;
    result = gtasa_main(1, args);

    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "gtasa_main returned %d", result);
    return result;
}
