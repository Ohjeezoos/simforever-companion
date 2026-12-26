/* Private build snapshots contain no device credentials or inventory. */
#ifndef SF_BUILDS_H
#define SF_BUILDS_H
#define SF_BUILDS_LIMIT (2u * 1024u * 1024u)
typedef struct { int id; const char *name, *source; } BuildItem;
#include "build_items.h"
static const BuildItem *builds_item(int id) {
    size_t lo = 0, hi = sizeof(sf_build_items) / sizeof(*sf_build_items);
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (sf_build_items[mid].id < id) lo = mid + 1; else hi = mid;
    }
    return lo < sizeof(sf_build_items) / sizeof(*sf_build_items) && sf_build_items[lo].id == id ? &sf_build_items[lo] : NULL;
}
static int builds_integer(const cJSON *j, int min, int max) {
    return cJSON_IsNumber(j) && j->valuedouble >= min && j->valuedouble <= max && j->valuedouble == j->valueint;
}
static int builds_string(CaptureBuffer *b, const char *s) {
    if (!s || cb_add(b, "\"", 1)) return -1;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        char escaped[5];
        if (*p < 32 || *p == 127 || *p == '\\' || *p == '"') {
            snprintf(escaped, sizeof(escaped), "\\%03u", *p);
            if (cb_add(b, escaped, 4)) return -1;
        } else if (cb_add(b, p, 1)) return -1;
    }
    return cb_add(b, "\"", 1);
}
static int builds_text(CaptureBuffer *b, const char *s) { return cb_add(b, s, strlen(s)); }
static int builds_render(const cJSON *reply, CaptureBuffer *out) {
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(reply, "builds");
    if (!builds_integer(cJSON_GetObjectItemCaseSensitive(reply, "version"), 1, 1) ||
        !cJSON_IsArray(list) || cJSON_GetArraySize(list) > 100) return -1;
    int ids[2000], count = 0;
    builds_text(out, "SimforeverBuildData = {version=1,builds={\n");
    cJSON *build;
    cJSON_ArrayForEach(build, list) {
        const char *name = capture_text(build, "name"), *id = capture_text(build, "id"), *cls = capture_text(build, "class");
        const cJSON *level = cJSON_GetObjectItemCaseSensitive(build, "level"), *slots = cJSON_GetObjectItemCaseSensitive(build, "slots");
        const char *classes[] = {"WARRIOR", "PALADIN", "HUNTER", "ROGUE", "PRIEST", "SHAMAN", "MAGE", "WARLOCK", "DRUID"};
        int valid_class = 0;
        for (size_t i = 0; cls && i < sizeof(classes)/sizeof(*classes); ++i) if (!strcmp(cls, classes[i])) valid_class = 1;
        if (!name || !*name || strlen(name) > 160 || !id || !*id || strlen(id) > 128 || !valid_class ||
            !builds_integer(level, 1, 60) || !cJSON_IsObject(slots) || cJSON_GetArraySize(slots) > 20) return -1;
        builds_text(out, "{id="); builds_string(out, id); builds_text(out, ",name="); builds_string(out, name);
        builds_text(out, ",class="); builds_string(out, cls);
        char num[64]; snprintf(num, sizeof(num), ",level=%d,slots={", level->valueint); builds_text(out, num);
        unsigned seen = 0;
        const cJSON *entry;
        cJSON_ArrayForEach(entry, slots) {
            char *end = NULL; const char *key = entry->string;
            if (!key || !*key || strlen(key) > 2 || (*key == '0' && key[1])) return -1;
            long slot = strtol(key, &end, 10);
            if (*end || slot < 0 || slot > 19 || key[0] < '0' || key[0] > '9' || (seen & (1u << slot))) return -1;
            seen |= 1u << slot;
            const cJSON *item = cJSON_GetObjectItemCaseSensitive(entry, "item"), *enchant = cJSON_GetObjectItemCaseSensitive(entry, "enchant");
            if (!builds_integer(item, 1, 99999999) || (enchant && !builds_integer(enchant, 0, 99999999))) return -1;
            ids[count++] = item->valueint;
            snprintf(num, sizeof(num), "[%ld]={item=%d", slot, item->valueint); builds_text(out, num);
            if (enchant) { snprintf(num, sizeof(num), ",enchant=%d", enchant->valueint); builds_text(out, num); }
            builds_text(out, "},");
        }
        builds_text(out, "}},\n");
    }
    builds_text(out, "},items={\n");
    for (int i = 0; i < count; ++i) {
        int duplicate = 0;
        for (int j = 0; j < i; ++j) if (ids[j] == ids[i]) duplicate = 1;
        if (duplicate) continue;
        const BuildItem *item = builds_item(ids[i]);
        char num[64]; snprintf(num, sizeof(num), "[%d]={name=", ids[i]); builds_text(out, num);
        builds_string(out, item ? item->name : "Unknown item"); builds_text(out, ",source=");
        builds_string(out, item && *item->source ? item->source : "Unknown source"); builds_text(out, "},\n");
    }
    builds_text(out, "}}\n");
    return out->failed || out->n > SF_BUILDS_LIMIT ? -1 : 0;
}
/* Share the installer's lock, so refresh cannot race directory replacement. */
static inline int builds_write(const char *game, const cJSON *reply) {
    CaptureBuffer out = {0};
    if (builds_render(reply, &out)) { free(out.s); return -1; }
    char dir[PATH_CAP], path[PATH_CAP], lock_path[PATH_CAP];
    int rc = -1;
    if (!addon_is_forever(game) || addon_join(dir, game, "Interface/AddOns") || addon_kind(dir) != 2 ||
        addon_join(lock_path, dir, ".SimforeverProbe.install.lock") ||
        (addon_kind(lock_path) != 0 && addon_kind(lock_path) != 1)) goto done;
#ifdef _WIN32
    wchar_t *w = wide_path(lock_path);
    HANDLE lock = w ? CreateFileW(w, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
    free(w); if (lock == INVALID_HANDLE_VALUE) goto done;
#else
    int lock = open(lock_path, O_RDWR | O_CREAT | O_NOFOLLOW, 0600);
    if (lock < 0) goto done;
    if (flock(lock, LOCK_EX | LOCK_NB)) { close(lock); goto done; }
#endif
    if (!addon_join(dir, game, "Interface/AddOns/SimforeverProbe") && addon_kind(dir) == 2 &&
        !addon_join(path, dir, "BuildData.lua") && (addon_kind(path) == 0 || addon_kind(path) == 1)) {
        size_t n = 0;
        char *now = capture_read_limit(path, &n, SF_BUILDS_LIMIT);
        rc = now && n == out.n && !memcmp(now, out.s, n) ? 0 : capture_atomic(path, out.s, out.n);
        free(now);
    }
#ifdef _WIN32
    CloseHandle(lock);
#else
    close(lock);
#endif
done:
    free(out.s); return rc;
}
static inline int builds_sync(const char *game, const char *token, cJSON *(*fetch)(const char *, long *)) {
    if (!token || strlen(token) != 64 || strspn(token, "0123456789abcdef") != 64) return -1;
    long status = 0;
    cJSON *reply = fetch(token, &status);
    int rc = status == 200 && reply ? builds_write(game, reply) : -1;
    cJSON_Delete(reply); return rc;
}
#endif
