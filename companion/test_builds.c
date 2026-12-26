#define main sf_launcher_main
#define wmain sf_launcher_wmain
#include "launcher.c"
#undef main
#undef wmain
#include <assert.h>

static long fixture_status;
static const char *fixture_reply;
static int fetched;
static cJSON *fixture_fetch(const char *token, long *status) {
    assert(strlen(token) == 64); ++fetched; *status = fixture_status;
    return fixture_reply ? cJSON_Parse(fixture_reply) : NULL;
}
static void check_file(const char *path, const char *expected) {
    size_t n = 0; char *text = capture_read(path, &n);
    assert(text && !strcmp(text, expected)); free(text);
}
int main(int argc, char **argv) {
    assert(argc == 2);
    char game[PATH_CAP], path[PATH_CAP], data[PATH_CAP], core[PATH_CAP];
    assert(!path_join(game, argv[1], "Fixture game/_forever_") && !mkdir_tree(game));
    assert(!path_join(path, game, ".flavor.info") && !capture_atomic(path, "Product Flavor!STRING:0\nwowf\n", 28));
    assert(!path_join(path, game, "Wow.exe") && !capture_atomic(path, "fixture", 7));
    assert(addon_install(game) == 1);
    assert(!path_join(data, game, "Interface/AddOns/SimforeverProbe/BuildData.lua"));
    char token[65]; memset(token, 'a', 64); token[64] = 0;
    const char *good = "{\"version\":1,\"builds\":[{\"id\":\"fixture\",\"name\":\"Quote \\\"\\\\\\nΠ\",\"class\":\"WARRIOR\",\"level\":60,\"slots\":{\"1\":{\"item\":25,\"enchant\":1},\"2\":{\"item\":99999998},\"11\":{\"item\":25}}}]}";
    fixture_status = 200; fixture_reply = good;
    assert(!builds_sync(game, token, fixture_fetch));
    size_t n = 0; char *saved = capture_read(data, &n); assert(saved);
    assert(strstr(saved, "Sold by: Brammold Deepmine") && strstr(saved, "Unknown source") &&
        strstr(saved, "\\034\\092\\010Π") && !strstr(saved, token));
    assert(!path_join(path, argv[1], "rendered.lua") && !capture_atomic(path, saved, n));
    assert(!strstr(strstr(saved, "items={") + 1, "[11]"));
    const char *bad[] = { "{}", "{\"version\":2,\"builds\":[]}",
        "{\"version\":1,\"builds\":[{\"id\":\"x\",\"name\":\"x\",\"class\":\"MAGE\",\"level\":61,\"slots\":{}}]}",
        "{\"version\":1,\"builds\":[{\"id\":\"x\",\"name\":\"x\",\"class\":\"MAGE\",\"level\":60,\"slots\":{\"20\":{\"item\":1}}}]}" };
    for (size_t i = 0; i < sizeof(bad)/sizeof(*bad); ++i) {
        fixture_reply = bad[i]; assert(builds_sync(game, token, fixture_fetch) == -1); check_file(data, saved);
    }
    fixture_reply = good;
    for (int i = 0; i < 4; ++i) {
        fixture_status = (long[]){0,401,429,500}[i];
        assert(builds_sync(game, token, fixture_fetch) == -1); check_file(data, saved);
    }
    int calls = fetched;
    assert(builds_sync(game, "invalid", fixture_fetch) == -1 && fetched == calls);
    assert(addon_install(game) == 0); check_file(data, saved);
    assert(!path_join(core, game, "Interface/AddOns/SimforeverProbe/Core.lua"));
    assert(!capture_atomic(core, "fixture damaged runtime", 23));
    assert(addon_install(game) == 1); check_file(data, saved);
    /* A busy installer must not allow a concurrent refresh. */
#ifndef _WIN32
    assert(!path_join(path, game, "Interface/AddOns/.SimforeverProbe.install.lock"));
    int lock = open(path, O_RDWR); assert(lock >= 0 && !flock(lock, LOCK_EX | LOCK_NB));
    fixture_status = 200;
    assert(builds_sync(game, token, fixture_fetch) == -1); check_file(data, saved);
    close(lock);
#endif
    /* A blocked atomic staging path must leave the previous file intact. */
    assert(snprintf(path, sizeof(path), "%s.part.%lu", data, process_id()) < (int)sizeof(path));
    assert(!mkdir_tree(path)); fixture_status = 200;
    fixture_reply = "{\"version\":1,\"builds\":[]}"; /* a change, since an unchanged file is not written */
    assert(builds_sync(game, token, fixture_fetch) == -1); check_file(data, saved);
#ifdef _WIN32
    wchar_t *w = wide_path(path); assert(w && RemoveDirectoryW(w)); free(w);
#else
    assert(!rmdir(path));
#endif
    fixture_reply = "{\"version\":1,\"builds\":[]}";
    assert(!builds_sync(game, token, fixture_fetch));
    check_file(data, "SimforeverBuildData = {version=1,builds={\n},items={\n}}\n");
    /* The minute check leaves an unchanged file alone: staging it would fail here. */
    assert(snprintf(path, sizeof(path), "%s.part.%lu", data, process_id()) < (int)sizeof(path));
    assert(!mkdir_tree(path) && !builds_sync(game, token, fixture_fetch));
    free(saved); puts("build writer checks passed"); return 0;
}
