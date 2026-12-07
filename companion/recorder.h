/* PvP fight recording: the parts that are plain logic and run on every
 * platform's tests. recorder_windows.h captures, encodes and writes the clips.
 *
 * A fight is the player's own combat log events (affiliation mine, type
 * player) exchanged with a hostile, player-controlled player. It ends once no
 * such event has been seen for REC_QUIET seconds, or when the player or the
 * last opponent still in it dies. Its clip runs from REC_PREROLL seconds
 * before the first event to REC_POSTROLL seconds after the end.
 *
 * Thresholds, measured on the founder's logs (2026-09-26 Redridge world PvP
 * and the 88 release sessions of 2026-12-06): 85 percent of the gaps between
 * PvP events are under a second and the counts of fights barely move between
 * a quiet of 8 and 15 seconds (388 against 342), so a quiet of 15 seconds
 * joins one brawl's lulls and equals preroll plus postroll, which keeps two
 * clips from overlapping. The client writes its combat log in bursts and was
 * measured holding lines for 300 seconds, so the replay buffer keeps
 * REC_BUFFER seconds and a fight the log stops reporting closes only after
 * REC_LOG_LAG seconds of silence. */
#ifndef SF_RECORDER_H
#define SF_RECORDER_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "vendor/cJSON.h"
#include "pvp_classes.h"

#define REC_DEFAULT_ENABLED 0
#define REC_DEFAULT_MIC 1
#define REC_DEFAULT_CAP_GB 20
#define REC_MAX_CAP_GB 10000
#define REC_MAX_W 2560
#define REC_MAX_H 1440
#define REC_FPS 60
#define REC_PREROLL 10.0
#define REC_POSTROLL 5.0
#define REC_QUIET 15.0
#define REC_LOG_LAG 310.0
#define REC_SEGMENT 4.0
#define REC_BUFFER (REC_LOG_LAG + REC_PREROLL + 2 * REC_SEGMENT)
#define REC_OPPONENTS 16
#define REC_FOLDER_CAP 1024

typedef struct { int enabled, mic; double cap_gb; char folder[REC_FOLDER_CAP]; } RecorderSettings;

static void recorder_settings_defaults(RecorderSettings *s) {
    memset(s, 0, sizeof(*s));
    s->enabled = REC_DEFAULT_ENABLED; s->mic = REC_DEFAULT_MIC; s->cap_gb = REC_DEFAULT_CAP_GB;
}
/* desktop-settings.json keys; anything missing or malformed keeps its default.
 * An empty folder means the user's Videos folder, subfolder Simforever. */
static void recorder_settings_read(RecorderSettings *s, const cJSON *prefs) {
    recorder_settings_defaults(s);
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(prefs, "recordPvp");
    if (cJSON_IsBool(v)) s->enabled = cJSON_IsTrue(v);
    v = cJSON_GetObjectItemCaseSensitive(prefs, "recordMic");
    if (cJSON_IsBool(v)) s->mic = cJSON_IsTrue(v);
    v = cJSON_GetObjectItemCaseSensitive(prefs, "recordingsCapGB");
    if (cJSON_IsNumber(v) && v->valuedouble >= 1 && v->valuedouble <= REC_MAX_CAP_GB) s->cap_gb = v->valuedouble;
    v = cJSON_GetObjectItemCaseSensitive(prefs, "recordingsFolder");
    if (cJSON_IsString(v) && v->valuestring && strlen(v->valuestring) < sizeof(s->folder)) strcpy(s->folder, v->valuestring);
}
static int recorder_settings_write(const RecorderSettings *s, cJSON *prefs) {
    const char *keys[] = {"recordPvp", "recordMic", "recordingsCapGB", "recordingsFolder"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(*keys); ++i) cJSON_DeleteItemFromObjectCaseSensitive(prefs, keys[i]);
    return cJSON_AddBoolToObject(prefs, "recordPvp", s->enabled) && cJSON_AddBoolToObject(prefs, "recordMic", s->mic) &&
           cJSON_AddNumberToObject(prefs, "recordingsCapGB", s->cap_gb) && cJSON_AddStringToObject(prefs, "recordingsFolder", s->folder) ? 0 : -1;
}

/* The part of the game's client area that is recorded and the size it is
 * encoded at. Wider than 16:9: the centre 16:9 region at full height, so
 * 5120x1440 records its centre 2560x1440. Never scaled up; taller than 1440
 * (or wider than 2560) is scaled down to fit 2560x1440. Sizes are even. */
typedef struct { int x, y, w, h, out_w, out_h; } RecorderCrop;
static int recorder_crop(int width, int height, RecorderCrop *c) {
    if (width < 64 || height < 64 || width > 32768 || height > 32768) return -1;
    long long w = width, h = height;
    if (w * 9 > h * 16) w = h * 16 / 9;
    w &= ~1LL; h &= ~1LL;
    c->w = (int)w; c->h = (int)h; c->x = (int)((width - w) / 2); c->y = (int)((height - h) / 2);
    long long ow = w, oh = h;
    if (oh > REC_MAX_H) { oh = REC_MAX_H; ow = (w * oh * 2 + h) / (2 * h); }
    if (ow > REC_MAX_W) { ow = REC_MAX_W; oh = (h * ow * 2 + w) / (2 * w); }
    c->out_w = (int)(ow & ~1LL); c->out_h = (int)(oh & ~1LL);
    return c->out_w >= 64 && c->out_h >= 64 ? 0 : -1;
}

/* One combat log line, the fields a fight needs. */
#define COMBATLOG_MINE 0x1u
#define COMBATLOG_HOSTILE 0x40u
#define COMBATLOG_CONTROL_PLAYER 0x100u
#define COMBATLOG_TYPE_PLAYER 0x400u
typedef struct {
    double t; char event[48];
    char src[64], src_name[96], dst[64], dst_name[96];
    unsigned src_flags, dst_flags, spell;
} RecLogLine;

static long long recorder_days(int y, int m, int d) {
    y -= m <= 2; long long era = (y >= 0 ? y : y - 399) / 400; long long yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
/* The line's time as seconds since the epoch. Lines state local time, as the
 * player's PC clock reads, or carry a zone offset in hours after the fraction. */
static double recorder_line_time(int mo, int d, int y, int H, int M, double S, int zoned, int zone) {
    if (zoned) return (double)(recorder_days(y, mo, d) * 86400 + H * 3600 + M * 60 - zone * 3600) + S;
    static int cy, cm, cd, cH, cM; static double base;
    if (y != cy || mo != cm || d != cd || H != cH || M != cM) {
        struct tm t; memset(&t, 0, sizeof(t));
        t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = H; t.tm_min = M; t.tm_isdst = -1;
        time_t when = mktime(&t); if (when == (time_t)-1) return -1;
        base = (double)when; cy = y; cm = mo; cd = d; cH = H; cM = M;
    }
    return base + S;
}
static const char *recorder_field(const char *p, const char *end, char *out, size_t cap) {
    size_t n = 0; int quoted = p < end && *p == '"';
    if (quoted) ++p;
    while (p < end && (quoted ? *p != '"' : *p != ',')) { if (n + 1 < cap) out[n++] = *p; ++p; }
    if (quoted && p < end) ++p;
    out[n] = 0;
    return p < end && *p == ',' ? p + 1 : end;
}
static int recorder_parse_line(const char *line, size_t n, RecLogLine *l) {
    const char *end = line + n, *p = line;
    while (end > p && (end[-1] == '\n' || end[-1] == '\r')) --end;
    int mo, d, y, H, M, used = 0; double S;
    char head[64]; size_t hn = (size_t)(end - p) < sizeof(head) - 1 ? (size_t)(end - p) : sizeof(head) - 1;
    memcpy(head, p, hn); head[hn] = 0;
    if (sscanf(head, "%d/%d/%d %d:%d:%lf%n", &mo, &d, &y, &H, &M, &S, &used) != 6 || mo < 1 || mo > 12 || d < 1 || d > 31 || y < 2000) return -1;
    p += used; int zoned = 0, zone = 0;
    if (p < end && (*p == '+' || *p == '-')) {
        int sign = *p == '-' ? -1 : 1; ++p; zoned = 1;
        while (p < end && *p >= '0' && *p <= '9') zone = zone * 10 + (*p++ - '0');
        zone *= sign;
    }
    if (p + 2 > end || p[0] != ' ' || p[1] != ' ') return -1;
    p += 2;
    memset(l, 0, sizeof(*l));
    l->t = recorder_line_time(mo, d, y, H, M, S, zoned, zone);
    if (l->t < 0) return -1;
    char flags[24], spell[24];
    p = recorder_field(p, end, l->event, sizeof(l->event));
    p = recorder_field(p, end, l->src, sizeof(l->src));
    p = recorder_field(p, end, l->src_name, sizeof(l->src_name));
    p = recorder_field(p, end, flags, sizeof(flags)); l->src_flags = (unsigned)strtoul(flags, NULL, 16);
    p = recorder_field(p, end, flags, sizeof(flags));
    p = recorder_field(p, end, l->dst, sizeof(l->dst));
    p = recorder_field(p, end, l->dst_name, sizeof(l->dst_name));
    p = recorder_field(p, end, flags, sizeof(flags)); l->dst_flags = (unsigned)strtoul(flags, NULL, 16);
    p = recorder_field(p, end, flags, sizeof(flags));
    if (!strncmp(l->event, "SPELL_", 6) || !strncmp(l->event, "RANGE_", 6)) {
        recorder_field(p, end, spell, sizeof(spell)); l->spell = (unsigned)strtoul(spell, NULL, 10);
    }
    return 0;
}

/* Events that are the two sides acting on each other. An aura running out
 * (_REMOVED) is not, or a curse would stretch a fight by its duration. */
static int recorder_counted(const char *e) {
    static const char *suffix[] = {"_DAMAGE", "_MISSED", "_DAMAGE_LANDED", "_CAST_SUCCESS", "_AURA_APPLIED",
        "_AURA_APPLIED_DOSE", "_AURA_REFRESH", "_INTERRUPT", "_DISPEL", "_STOLEN", "_DRAIN", "_LEECH", "_INSTAKILL"};
    if (!strcmp(e, "PARTY_KILL")) return 1;
    if (strncmp(e, "SWING_", 6) && strncmp(e, "RANGE_", 6) && strncmp(e, "SPELL_", 6)) return 0;
    size_t n = strlen(e);
    for (size_t i = 0; i < sizeof(suffix) / sizeof(*suffix); ++i) {
        size_t k = strlen(suffix[i]);
        if (n > k && !strcmp(e + n - k, suffix[i])) return 1;
    }
    return 0;
}
static int recorder_is_me(unsigned f) { return (f & COMBATLOG_MINE) && (f & COMBATLOG_TYPE_PLAYER); }
static int recorder_is_enemy(unsigned f) {
    return (f & COMBATLOG_HOSTILE) && (f & COMBATLOG_TYPE_PLAYER) && (f & COMBATLOG_CONTROL_PLAYER) && !(f & COMBATLOG_MINE);
}
/* The class a spell belongs to by the client's class spell table, or 0. */
static int recorder_spell_class(unsigned spell) {
    unsigned lo = 0, hi = rec_class_spell_count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (rec_class_spells[mid] == spell) return rec_class_family[mid];
        if (rec_class_spells[mid] < spell) lo = mid + 1; else hi = mid;
    }
    return 0;
}

typedef struct { char guid[64], name[96]; int cls, dead; double last; } RecOpponent;
typedef struct {
    double start, end, last; int died, won, count, from_me, from_them;
    RecOpponent opp[REC_OPPONENTS]; int nopp;
} RecFightResult;
/* `closing` is when the last opponent still standing died. A player killed in
 * these logs can act again seconds later (one was killed twice in ten seconds
 * by the same player in the 2026-12-06 sessions), so that death ends the fight
 * only if nothing is exchanged within REC_POSTROLL. */
typedef struct { int open; char me[64]; double closing; RecFightResult cur; } RecFight;

static RecOpponent *recorder_opponent(RecFightResult *r, const char *guid, const char *name) {
    for (int i = 0; i < r->nopp; ++i) if (!strcmp(r->opp[i].guid, guid)) return &r->opp[i];
    if (r->nopp == REC_OPPONENTS) return NULL;
    RecOpponent *o = &r->opp[r->nopp++]; memset(o, 0, sizeof(*o));
    snprintf(o->guid, sizeof(o->guid), "%s", guid); snprintf(o->name, sizeof(o->name), "%s", name);
    return o;
}
static int recorder_close(RecFight *f, double end, RecFightResult *done) {
    if (f->closing > 0) { f->cur.won = 1; end = f->closing; }
    f->cur.end = end; f->open = 0; f->closing = 0; *done = f->cur; return 1;
}
/* Feeds one parsed line. Returns 1 and fills `done` when a fight ended; a line
 * after a quiet gap both ends the old fight and can start the next one. */
static int recorder_fight_line(RecFight *f, const RecLogLine *l, RecFightResult *done) {
    int ended = 0;
    if (f->open && f->closing > 0 && l->t - f->closing > REC_POSTROLL) ended = recorder_close(f, f->closing, done);
    else if (f->open && l->t - f->cur.last > REC_QUIET) ended = recorder_close(f, f->cur.last, done);
    if (!strcmp(l->event, "UNIT_DIED")) {
        if (!f->open) return ended;
        if (!strcmp(l->dst, f->me)) { f->closing = 0; f->cur.died = 1; return recorder_close(f, l->t, done); }
        for (int i = 0; i < f->cur.nopp; ++i) {
            RecOpponent *o = &f->cur.opp[i];
            if (strcmp(o->guid, l->dst)) continue;
            o->dead = 1; o->last = l->t;
            /* Over when everyone the fight saw lately is dead. */
            int standing = 0;
            for (int j = 0; j < f->cur.nopp; ++j)
                if (!f->cur.opp[j].dead && l->t - f->cur.opp[j].last <= REC_QUIET) standing = 1;
            if (!standing) f->closing = l->t;
            break;
        }
        return ended;
    }
    if (f->open && l->spell)
        for (int i = 0; i < f->cur.nopp; ++i)
            if (!f->cur.opp[i].cls && !strcmp(f->cur.opp[i].guid, l->src)) f->cur.opp[i].cls = recorder_spell_class(l->spell);
    if (!recorder_counted(l->event)) return ended;
    int out = recorder_is_me(l->src_flags) && recorder_is_enemy(l->dst_flags);
    int in = !out && recorder_is_me(l->dst_flags) && recorder_is_enemy(l->src_flags);
    if (!out && !in) return ended;
    const char *me = out ? l->src : l->dst, *them = out ? l->dst : l->src, *name = out ? l->dst_name : l->src_name;
    if (!f->open) {
        memset(&f->cur, 0, sizeof(f->cur)); f->open = 1; f->closing = 0; f->cur.start = l->t;
        snprintf(f->me, sizeof(f->me), "%s", me);
    }
    /* A dead player's damage over time keeps ticking; it is not them back. */
    for (int i = 0; i < f->cur.nopp; ++i)
        if (f->cur.opp[i].dead && !strcmp(f->cur.opp[i].guid, them) && strstr(l->event, "_PERIODIC_")) return ended;
    f->closing = 0; f->cur.last = l->t; ++f->cur.count;
    if (out) ++f->cur.from_me; else ++f->cur.from_them;
    RecOpponent *o = recorder_opponent(&f->cur, them, name);
    if (o) {
        o->last = l->t; o->dead = 0;
        if (in && !o->cls) o->cls = recorder_spell_class(l->spell);
    }
    return ended;
}
/* With the log silent, a fight closes on the PC clock once even a held-back
 * log would have shown it going on. */
static int recorder_fight_tick(RecFight *f, double now, RecFightResult *done) {
    if (!f->open) return 0;
    if (f->closing > 0 && now - f->closing > REC_POSTROLL + REC_LOG_LAG) return recorder_close(f, f->closing, done);
    if (now - f->cur.last > REC_QUIET + REC_LOG_LAG) return recorder_close(f, f->cur.last, done);
    return 0;
}
/* Whether a finished fight deserves a clip: both sides acted, or someone died.
 * A lone damage tick on a passing enemy does not. */
static int recorder_fight_worth(const RecFightResult *r) {
    return (r->from_me && r->from_them) || r->died || r->won;
}

/* The clip's file name: local date and time of the fight's start, the
 * opponents with their classes where the log showed one, and the outcome. */
static void recorder_name_part(char *out, size_t cap, const char *name) {
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)name; *p && *p != '-' && n + 1 < cap; ++p) {
        if (*p < 32 || strchr("<>:\"/\\|?*", *p)) continue;
        out[n++] = (char)*p;
    }
    while (n && (out[n - 1] == ' ' || out[n - 1] == '.')) --n;
    out[n] = 0;
}
static void recorder_clip_name(char *out, size_t cap, const struct tm *local, const RecFightResult *r) {
    int n = snprintf(out, cap, "%04d-%02d-%02d %02d-%02d-%02d PvP", local->tm_year + 1900, local->tm_mon + 1, local->tm_mday,
                     local->tm_hour, local->tm_min, local->tm_sec);
    int shown = 0;
    for (int i = 0; i < r->nopp && n > 0 && (size_t)n < cap; ++i) {
        char name[96]; recorder_name_part(name, sizeof(name), r->opp[i].name);
        if (!name[0]) continue;
        if (shown == 3) { int more = 0; for (int j = i; j < r->nopp; ++j) ++more; n += snprintf(out + n, cap - (size_t)n, " and %d more", more); break; }
        const char *cls = r->opp[i].cls > 0 && r->opp[i].cls < 12 ? rec_class_names[r->opp[i].cls] : NULL;
        n += snprintf(out + n, cap - (size_t)n, "%s%s%s%s%s", shown ? ", " : " vs ", name, cls ? " (" : "", cls ? cls : "", cls ? ")" : "");
        ++shown;
    }
    if (n > 0 && (size_t)n < cap && (r->died || r->won)) n += snprintf(out + n, cap - (size_t)n, " - %s", r->died ? "died" : "won");
    if (n < 0 || (size_t)n + 5 > cap) n = (int)cap - 5;
    snprintf(out + n, cap - (size_t)n, ".mp4");
}
/* A file the recorder made, so the storage cap never deletes anything else. */
static int recorder_is_clip_name(const char *name) {
    int y, mo, d, H, M, S; char tail[8] = {0};
    size_t n = strlen(name);
    return n > 27 && !strcmp(name + n - 4, ".mp4") &&
           sscanf(name, "%4d-%2d-%2d %2d-%2d-%2d PvP%1s", &y, &mo, &d, &H, &M, &S, tail) >= 6 &&
           name[4] == '-' && name[10] == ' ' && !strncmp(name + 19, " PvP", 4);
}

/* A buffer segment may go once it ended more than REC_BUFFER seconds ago and
 * no open or pending clip reaches back into it (`needed_from` < 0: none). */
static int recorder_segment_expired(double seg_end, double now, double needed_from) {
    if (seg_end >= now - REC_BUFFER) return 0;
    return needed_from < 0 || seg_end < needed_from;
}
/* Which clips to delete, oldest first, to bring the total under the cap.
 * Marks `drop`; returns how many. */
static int recorder_cap_select(const unsigned long long *sizes, const long long *times, int n, double cap_gb, int *drop) {
    unsigned long long total = 0, cap = (unsigned long long)(cap_gb * 1024.0 * 1024.0 * 1024.0);
    for (int i = 0; i < n; ++i) { total += sizes[i]; drop[i] = 0; }
    int count = 0;
    while (total > cap) {
        int oldest = -1;
        for (int i = 0; i < n; ++i) if (!drop[i] && (oldest < 0 || times[i] < times[oldest])) oldest = i;
        if (oldest < 0) break;
        drop[oldest] = 1; total -= sizes[oldest]; ++count;
    }
    return count;
}
#endif
