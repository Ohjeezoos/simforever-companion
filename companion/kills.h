/* Kill screenshots for the player's world PvP kill page.
 *
 * The probe keeps the PC clock time of each kill it took a screenshot at in
 * SimforeverProbeSettings.killShots, written to its SavedVariables file when
 * the game saves. A screenshot's file name (WoWScrnShot_MMDDYY_HHMMSS.jpg) is
 * the player's local clock; it belongs to a kill when it was taken from the
 * kill's second to KILL_SHOT_AFTER seconds after it. Only those are uploaded. */
#ifndef SF_KILLS_H
#define SF_KILLS_H
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define KILL_SHOTS_MAX 300
#define KILL_SHOT_AFTER 15

/* The kill moments in a SavedVariables text, at most `cap`; how many. */
static int kill_shots_from(const char *text, long long *out, int cap) {
    const char *settings = text ? strstr(text, "SimforeverProbeSettings = {") : NULL;
    const char *list = settings ? strstr(settings, "[\"killShots\"] = {") : NULL;
    if (!list) return 0;
    const char *p = strchr(list, '{') + 1; int n = 0, depth = 1;
    while (*p && depth > 0 && n < cap) {
        if (*p == '{') ++depth;
        else if (*p == '}') --depth;
        else if (depth == 1 && *p >= '0' && *p <= '9') {
            char *end; long long v = strtoll(p, &end, 10);
            if (v > 1000000000LL && v < 10000000000LL) out[n++] = v;
            p = end; continue;
        } else if (*p == '-' && p[1] == '-') { /* a Lua comment, such as -- [1] */
            while (*p && *p != '\n') ++p;
            continue;
        }
        ++p;
    }
    return n;
}

/* The local time a screenshot's name states, as seconds since the epoch, or -1. */
static long long screenshot_moment(const char *name) {
    int mo, d, y, h, mi, s; char tail[8];
    if (!name || sscanf(name, "WoWScrnShot_%2d%2d%2d_%2d%2d%2d.%4s", &mo, &d, &y, &h, &mi, &s, tail) != 7) return -1;
    if (strcmp(tail, "jpg") || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60) return -1;
    struct tm t; memset(&t, 0, sizeof(t));
    t.tm_year = 100 + y; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = s; t.tm_isdst = -1;
    time_t when = mktime(&t);
    return when == (time_t)-1 ? -1 : (long long)when;
}

/* The kill a screenshot taken at `moment` belongs to, or 0. */
static long long kill_for_shot(long long moment, const long long *kills, int n) {
    for (int i = 0; i < n; ++i)
        if (moment >= kills[i] - 1 && moment <= kills[i] + KILL_SHOT_AFTER) return kills[i];
    return 0;
}
#endif
