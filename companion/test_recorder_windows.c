/* Native recorder smoke test: records the primary monitor (or, given a game
 * folder, WoW's window) for a few seconds through the real capture, encoder
 * and segment path, then cuts one clip from the segments. It needs a desktop
 * session and a GPU, so build.py compiles it and runs it only when
 * SF_RECORDER_SMOKE names an output folder.
 *
 *   test-recorder-windows.exe <folder> <seconds> [<_forever_ folder>]
 *   test-recorder-windows.exe <folder> fight <_forever_ folder>
 *
 * The fight mode runs the whole recorder against WoW's window with a scratch
 * game folder whose combat log receives a synthetic fight stamped with the
 * current time, and waits for its clip. */
#define SF_DESKTOP_TEST
#define main sf_launcher_main
#define wmain sf_launcher_wmain
#include "launcher.c"
#undef main
#undef wmain
#include <assert.h>

static void fight_line(FILE *f, double at, const char *body) {
    time_t whole = (time_t)at; struct tm t; localtime_s(&t, &whole);
    fprintf(f, "%d/%d/%d %02d:%02d:%02d.%04d  %s\n", t.tm_mon + 1, t.tm_mday, t.tm_year + 1900, t.tm_hour, t.tm_min, t.tm_sec, (int)((at - (double)whole) * 10000), body);
}
static int fight(const char *folder, const char *game) {
    Recorder *r = calloc(1, sizeof(*r)); RecorderSettings settings; char *logs = malloc(PATH_CAP), *log = malloc(PATH_CAP), *config = malloc(PATH_CAP), *fake = malloc(PATH_CAP);
    assert(r && logs && log && config && fake);
    assert(!addon_join(config, folder, "config") && !mkdir_tree(config));
    assert(!addon_join(fake, folder, "game") && !addon_join(logs, fake, "Logs") && !mkdir_tree(logs));
    recorder_settings_defaults(&settings); settings.enabled = 1; assert(!addon_join(settings.folder, folder, "clips"));
    DWORD pid = 0; HWND window = rec_game_window(game, &pid);
    if (!window) { fprintf(stderr, "no game window found for %s\n", game); return 1; }
    assert(!recorder_start(r, config, fake, &settings));
    /* The recorder must be buffering before the fight it will be asked for. */
    r->test_window = window; r->test_pid = pid;
    Sleep(16000);
    assert(!addon_join(log, logs, "WoWCombatLog-120726_000000.txt"));
    FILE *f = open_file(log, "wb"); assert(f);
    double now = rec_epoch();
    fight_line(f, now - 12.0, "SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x0,Player-1-00000002,\"Foe-Realm\",0x10548,0x0,686,\"Shadow Bolt\",0x20");
    fight_line(f, now - 10.5, "SPELL_DAMAGE,Player-1-00000002,\"Foe-Realm\",0x548,0x0,Player-1-00000001,\"Self-Realm\",0x511,0x0,116,\"Frostbolt\",0x10");
    fight_line(f, now - 8.0, "SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x0,Player-1-00000002,\"Foe-Realm\",0x10548,0x0,686,\"Shadow Bolt\",0x20");
    fight_line(f, now - 6.0, "SPELL_DAMAGE,Player-1-00000002,\"Foe-Realm\",0x548,0x0,Player-1-00000001,\"Self-Realm\",0x511,0x0,116,\"Frostbolt\",0x10");
    fight_line(f, now - 5.0, "UNIT_DIED,0000000000000000,nil,0x80000000,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x0");
    fclose(f);
    char *pattern = malloc(PATH_CAP); int found = 0; assert(pattern && !addon_join(pattern, settings.folder, "*PvP vs Foe (Mage) - died.mp4"));
    for (int i = 0; i < 120 && !found; ++i) {
        Sleep(500);
        wchar_t *w = wide_path(pattern); WIN32_FIND_DATAW data; HANDLE h = w ? FindFirstFileW(w, &data) : INVALID_HANDLE_VALUE; free(w);
        if (h != INVALID_HANDLE_VALUE) { found = 1; FindClose(h); }
    }
    recorder_stop(r);
    printf("fight clip %s in %s\n", found ? "saved" : "missing", settings.folder);
    return found ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[2], "fight")) return fight(argv[1], argv[3]);
    if (argc != 3 && argc != 4) { fprintf(stderr, "usage: %s <folder> <seconds> [<game folder>]\n", argv[0]); return 2; }
    Recorder *r = calloc(1, sizeof(*r)); assert(r);
    assert(strlen(argv[1]) < PATH_CAP); strcpy(r->config, argv[1]); assert(!mkdir_tree(r->config));
    assert(!addon_join(r->temp, r->config, "buffer") && !mkdir_tree(r->temp));
    recorder_settings_defaults(&r->settings); r->settings.enabled = 1;
    assert(!addon_join(r->settings.folder, r->config, "clips"));
    r->test_seconds = atof(argv[2]); assert(r->test_seconds > 0);
    InitializeCriticalSection(&r->lock); r->stop = CreateEventW(NULL, TRUE, FALSE, NULL); assert(r->stop);
    HWND window = NULL; DWORD pid = 0;
    if (argc == 4) {
        assert(strlen(argv[3]) < PATH_CAP); strcpy(r->game, argv[3]);
        window = rec_game_window(r->game, &pid);
        if (!window) { fprintf(stderr, "no game window found for %s\n", r->game); return 1; }
    } else {
        POINT origin = {0, 0}; r->test_monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY); r->test_device_audio = 1;
    }
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    assert(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED))); assert(SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET)));
    int rc = rec_session_run(r, window, pid);
    int segments = 0; double from = 0, to = 0;
    for (RecSegment *g = r->segments; g; g = g->next) {
        printf("segment %s %.3f-%.3f closed=%d %dx%d codec=%d\n", g->path, g->start, g->end, g->closed, g->w, g->h, g->codec);
        if (g->closed == 1) { if (!segments) from = g->start; to = g->end; ++segments; }
    }
    if (rc < 0 || !segments) { fprintf(stderr, "recording failed: session %d, %d segments\n", rc, segments); return 1; }
    RecClipJob job; memset(&job, 0, sizeof(job));
    job.from = from; job.to = to; job.fight.start = from + REC_PREROLL; job.fight.end = to - REC_POSTROLL; job.fight.nopp = 1; job.fight.won = 1;
    strcpy(job.fight.opp[0].name, "Smoke-Test"); job.fight.opp[0].cls = 5;
    rec_clip(r, &job);
    MFShutdown(); RoUninitialize();
    printf("segments: %d, clip folder: %s\n", segments, r->settings.folder);
    return 0;
}
