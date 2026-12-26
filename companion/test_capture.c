#ifdef _WIN32
#define wmain sf_launcher_wmain
#else
#define main sf_launcher_main
#endif
#include "launcher.c"
#ifdef _WIN32
#undef wmain
#else
#undef main
#endif
#include <assert.h>

static const char sample[] =
    "SimforeverProbeDB = {\r\n"
    "[\"version\"] = \"0.33.0\", [\"build\"] = {[\"version\"]=\"1.60.1\",[\"build\"]=\"70245\",[\"toc\"]=16001},\n"
    "[\"character\"] = {[\"name\"]=\"Fixture\",[\"guid\"]=\"Player-0-TEST\",[\"level\"]=30},\n"
    "[\"snapshots\"] = {[1] = {[\"id\"]=602,[\"build\"]={[\"build\"]=\"70245\"},[\"stats\"]={[\"intellectPos\"]=12}}},\n"
    "[\"people\"]={[\"peer\"]={[\"race\"]=\"Orc\"}}, [\"loot\"]={[\"source\"]={[\"npc\"]=5}},\n"
    "[\"pulls\"]={{[\"at\"]=10,[\"own\"]={[\"localTime\"]=\"2026-12-10 11:53:20\",[\"attackPower\"]={[\"neg\"]=-5,[\"pos\"]=40},\n"
    "  [\"weapons\"]={[\"mainHand\"]={[\"has\"]=true,[\"enchantId\"]=7099,[\"expiresMs\"]=1700000}},[\"ammo\"]={[\"slot\"]=0,[\"slotKnown\"]=false},\n"
    "  [\"wellFed\"]={{[\"spellId\"]=1249519,[\"points\"]={1, -- [1]\n},[\"tooltip\"]={\"Attack power increased by 40.\", -- [1]\n}}}}}},[\"history\"]={[\"old\"]={[\"build\"]={[\"build\"]=\"70235\"}}},\n"
    "[\"unknownFutureField\"]={[\"text\"]=\"line\\n\\195\\169\\\"\\\\\",[\"tiny\"]=1.25e-6},\n"
    "[\"clientApi\"]={[\"issecretvalue\"]=true,[\"IsSecretValue\"]=false},\n"
    "}\r\n";
static int attempts, fail_upload;
static char posted_hash[65];
static size_t posted_bytes;
/* What the collector posts: the header line naming the original file's hash,
 * then the original bytes, compressed. */
static int fake_post(const char *url, const char *body, size_t n, int record, long *status) {
    assert(strstr(url, "/v1/games/forever/probe") && record);
    mz_ulong plain_n = CAPTURE_SOURCE_LIMIT + 1024u * 1024u; unsigned char *plain = malloc(plain_n); assert(plain);
    assert(mz_uncompress(plain, &plain_n, (const unsigned char *)body, (mz_ulong)n) == MZ_OK);
    unsigned char *nl = memchr(plain, '\n', plain_n); assert(nl);
    cJSON *head = cJSON_ParseWithLengthOpts((const char *)plain, (size_t)(nl - plain), NULL, 0); assert(head);
    const char *hash = capture_text(head, "sha256"); assert(hash && strlen(hash) == 64); strcpy(posted_hash, hash);
    size_t raw_n = 0; char *raw = capture_record_open((const unsigned char *)body, n, hash, &raw_n); assert(raw);
    posted_bytes = raw_n; free(raw); cJSON_Delete(head); free(plain);
    ++attempts; *status = fail_upload ? 503 : 201; return fail_upload ? -1 : 0;
}
static void write_config(const char *dir, const char *source, int consent, const char *api) {
    cJSON *root = cJSON_CreateObject(), *paths = cJSON_CreateArray();
    cJSON_AddBoolToObject(root, "consentGranted", consent);
    cJSON_AddStringToObject(root, "apiBase", api);
    cJSON_AddStringToObject(root, "game", "forever");
    cJSON_AddItemToArray(paths, cJSON_CreateString(source));
    cJSON_AddItemToObject(root, "watch", paths);
    char *json = cJSON_PrintUnformatted(root); char path[PATH_CAP]; assert(!path_join(path, dir, "config.json"));
    assert(!capture_atomic(path, json, strlen(json))); free(json); cJSON_Delete(root);
}
static void write_grant(const char *dir, int approved, const char *url) {
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "approved", approved); cJSON_AddStringToObject(root, "endpoint", url);
    char *json = cJSON_PrintUnformatted(root); char path[PATH_CAP]; assert(!path_join(path, dir, "capture-consent.json"));
    assert(!capture_atomic(path, json, strlen(json))); free(json); cJSON_Delete(root);
}
int main(int argc, char **argv) {
#ifdef SF_CAPTURE_TEST
    if (argc == 4 && !strcmp(argv[1], "--post")) {
        size_t n = 0; char *json = capture_read(argv[3], &n); if (!json) return 1;
        long status = 0; int rc = capture_post(argv[2], json, strlen(json), 0, &status); free(json);
        printf("HTTP %ld\n", status); return rc ? 1 : 0;
    }
#endif
    assert(argc == 2); char dir[PATH_CAP], source[PATH_CAP];
    assert(strlen(argv[1]) < PATH_CAP); strcpy(dir, argv[1]); assert(!mkdir_tree(dir));
    assert(!path_join(source, dir, "probe-Π.lua")); assert(!capture_atomic(source, sample, strlen(sample)));
    char hash[65]; char *payload = capture_payload(sample, strlen(sample), source, hash); assert(payload);
    char identity[80]; snprintf(identity, sizeof(identity), "%s.json", hash);
    assert(capture_valid(payload, identity));
    char *bad_encoded = capture_decode("Zh==", &(size_t){0}); assert(!bad_encoded);
    cJSON *root = cJSON_Parse(payload), *record = cJSON_GetObjectItemCaseSensitive(root, "capture");
    assert(cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(record, "snapshots")));
    assert(cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(record, "pulls")));
    cJSON *api = cJSON_GetObjectItemCaseSensitive(record, "clientApi");
    assert(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(api, "issecretvalue")));
    assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(api, "IsSecretValue")));
    /* Probe 0.47.0's pull reading travels whole. */
    cJSON *own = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(record, "pulls"), 0), "own");
    cJSON *hand = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(own, "weapons"), "mainHand");
    assert(cJSON_GetObjectItemCaseSensitive(hand, "enchantId")->valuedouble == 7099);
    assert(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(own, "attackPower"), "neg")->valuedouble == -5);
    cJSON *fed = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(own, "wellFed"), 0);
    assert(!strcmp(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(fed, "tooltip"), 0)->valuestring, "Attack power increased by 40."));
    assert(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(fed, "points"), 0)->valuedouble == 1);
    cJSON *future = cJSON_GetObjectItemCaseSensitive(record, "unknownFutureField");
    assert(!strcmp(capture_text(future, "text"), "line\né\"\\"));
    cJSON_ReplaceItemInObjectCaseSensitive(record, "people", cJSON_CreateObject());
    char *damaged = cJSON_PrintUnformatted(root); assert(!capture_valid(damaged, identity)); free(damaged);
    cJSON_Delete(root); free(payload);
    /* The upload form: the original bytes behind a header, compressed, and
     * opened only by the name that carries their hash. */
    size_t packed_n = 0; unsigned char *packed = capture_record(sample, strlen(sample), source, hash, &packed_n); assert(packed);
    char record_name[80]; snprintf(record_name, sizeof(record_name), "%s.rec", hash); assert(capture_record_name(record_name));
    size_t opened_n = 0; char *opened = capture_record_open(packed, packed_n, record_name, &opened_n);
    assert(opened && opened_n == strlen(sample) && !memcmp(opened, sample, opened_n)); free(opened);
    char wrong[80]; strcpy(wrong, record_name); wrong[0] = wrong[0] == '0' ? '1' : '0';
    assert(!capture_record_open(packed, packed_n, wrong, &opened_n));
    packed[packed_n / 2] ^= 0x55; assert(!capture_record_open(packed, packed_n, record_name, &opened_n)); free(packed);
    const char *bad[] = {
        "SimforeverProbeDB={version='x',value=os.execute('touch bad')}",
        "SimforeverProbeDB={version='x',a=1,a=2}",
        "SimforeverProbeDB={version='x',a=1e}",
        "SimforeverProbeDB={version='x',a=1e999}",
        "SimforeverProbeDB={version='x',a='\\999'}",
        "SimforeverProbeDB={version='x'", "SimforeverProbeDB={};evil=1",
    };
    for (size_t i = 0; i < sizeof(bad)/sizeof(*bad); ++i) {
        assert(!capture_payload(bad[i], strlen(bad[i]), source, hash));
        assert(!capture_record(bad[i], strlen(bad[i]), source, hash, &packed_n));
    }
    /* A recording past the parser's reach (over 8 MiB) is sent as it is, once
     * it starts as the probe's; anything else is not. */
    size_t big_n = 9u * 1024u * 1024u; char *big = malloc(big_n + 1); assert(big);
    memcpy(big, "SimforeverProbeDB = {\n", 22); for (size_t i = 22; i < big_n; ++i) big[i] = (char)('a' + i % 23);
    big[big_n - 1] = '}'; big[big_n] = 0; char big_hash[65]; assert(!capture_hash_bytes(big, big_n, big_hash));
    packed = capture_record(big, big_n, source, big_hash, &packed_n); assert(packed && packed_n < big_n / 4);
    snprintf(record_name, sizeof(record_name), "%s.rec", big_hash);
    opened = capture_record_open(packed, packed_n, record_name, &opened_n); assert(opened && opened_n == big_n); free(opened); free(packed);
    big[0] = 'X'; assert(!capture_record(big, big_n, source, big_hash, &packed_n)); free(big);
    char depth[512] = "SimforeverProbeDB="; for (int i = 0; i < 70; ++i) strcat(depth, "{");
    for (int i = 0; i < 70; ++i) strcat(depth, "}");
    assert(!capture_lua(depth, strlen(depth)));
    const char *sparse = "SimforeverProbeDB={version='x', t={[1]=1,[3]=3}, z={[0]='zero'}, list={true,false,nil}}";
    root = capture_lua(sparse, strlen(sparse)); assert(root);
    assert(cJSON_IsObject(cJSON_GetObjectItemCaseSensitive(root, "t")));
    assert(cJSON_IsObject(cJSON_GetObjectItemCaseSensitive(root, "z")));
    assert(cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(root, "list"))); cJSON_Delete(root);

    char *options[] = {"test", "-config", dir, NULL}; CaptureCollector collector;
    assert(capture_init(&collector, 3, options));
    write_config(dir, source, 0, SF_ORIGIN);
    capture_tick(&collector, fake_post); assert(!attempts && !collector.active);
    write_config(dir, source, 1, SF_ORIGIN);
    write_grant(dir, 0, SF_ORIGIN "/v1/games/forever/probe");
    collector.poll = 0; capture_tick(&collector, fake_post); assert(!attempts && collector.active);
    CaptureFiles files; assert(!capture_files(collector.queue, &files)); assert(files.count == 1);
    uint64_t used = files.size; capture_files_free(&files);
    assert(!capture_enqueue(&collector, source, &used));
    assert(!capture_files(collector.queue, &files) && files.count == 1); capture_files_free(&files);
    collector.grant = 1; collector.poll = 0; fail_upload = 1;
    capture_tick(&collector, fake_post); assert(attempts == 1);
    assert(!capture_files(collector.queue, &files) && files.count == 1); capture_files_free(&files);
    capture_close(&collector);

    assert(capture_init(&collector, 3, options)); fail_upload = 0;
    capture_tick(&collector, fake_post);
    if (attempts != 2) {
        fprintf(stderr, "restart check: attempts=%d active=%d\n", attempts, collector.active);
#ifdef _WIN32
        fprintf(stderr, "Windows error=%lu\n", GetLastError());
#endif
    }
    assert(attempts == 2);
    collector.poll = 0; capture_tick(&collector, fake_post); assert(attempts == 2);
    capture_close(&collector); assert(capture_init(&collector, 3, options));
    capture_tick(&collector, fake_post); assert(attempts == 2);
    write_config(dir, source, 0, SF_ORIGIN); collector.poll = 0; capture_tick(&collector, fake_post); assert(attempts == 2);
    write_config(dir, source, 1, SF_ORIGIN "/other");
    write_grant(dir, 0, SF_ORIGIN "/other/v1/games/forever/probe");
    collector.poll = 0; capture_tick(&collector, fake_post); assert(attempts == 2);
    collector.grant = 1; collector.poll = 0; capture_tick(&collector, fake_post); assert(attempts == 3);

    /* Parsing errors retain the exact source locally and consume the archive
     * quota, but are never sent as a partial/guessed recording. */
    assert(!capture_atomic(source, bad[0], strlen(bad[0])));
    collector.poll = 0; capture_tick(&collector, fake_post); assert(attempts == 3);
    assert(!capture_files(collector.queue, &files) && files.count == 1 && files.size > used); capture_files_free(&files);
    const char *changed = "SimforeverProbeDB={version='0.33.0',unknownFutureField={}}";
    assert(!capture_atomic(source, changed, strlen(changed))); used = CAPTURE_QUOTA;
    assert(capture_enqueue(&collector, source, &used) == -1);
    assert(!capture_files(collector.queue, &files) && files.count == 1); capture_files_free(&files);
    capture_close(&collector);
    /* A failing oldest file must not prevent a newer capture from being
     * attempted, and both immutable files must survive a process restart. */
    char retry_dir[PATH_CAP]; assert(!path_join(retry_dir, dir, "retry")); assert(!mkdir_tree(retry_dir));
    char *retry_options[] = {"test", "-config", retry_dir, NULL};
    assert(!capture_atomic(source, sample, strlen(sample)));
    write_config(retry_dir, source, 1, SF_ORIGIN);
    write_grant(retry_dir, 1, SF_ORIGIN "/v1/games/forever/probe");
    assert(capture_init(&collector, 3, retry_options));
    fail_upload = 1; int before = attempts;
    capture_tick(&collector, fake_post); assert(attempts == before + 1);
    char first_hash[65]; strcpy(first_hash, posted_hash);
    assert(!capture_atomic(source, changed, strlen(changed)));
    collector.poll = 0; capture_tick(&collector, fake_post);
    assert(attempts == before + 2 && strcmp(first_hash, posted_hash));
    assert(!capture_files(collector.queue, &files) && files.count == 2); capture_files_free(&files);
    capture_close(&collector); assert(capture_init(&collector, 3, retry_options));
    fail_upload = 0; capture_tick(&collector, fake_post);
    collector.poll = 0; capture_tick(&collector, fake_post); assert(attempts == before + 4);
    collector.poll = 0; capture_tick(&collector, fake_post); assert(attempts == before + 4);
    capture_close(&collector);
    /* A full store gives up the oldest copy the server confirmed, keeps its
     * receipt so it is not sent again, and never gives up an unsent one. */
    {
        char queue[PATH_CAP]; assert(!path_join(queue, retry_dir, "recordings"));
        const char *url = SF_ORIGIN "/v1/games/forever/probe";
        collector.url = url; strcpy(collector.queue, queue);
        const char *third = "SimforeverProbeDB={version='0.33.0',third={}}";
        assert(!capture_files(queue, &files) && files.count == 2);
        for (size_t i = 0; i < 2; ++i) assert(capture_acked(&collector, files.names[i]));
        char kept[80]; strcpy(kept, files.names[1]); capture_files_free(&files);
        char ack[PATH_CAP]; assert(!capture_ack_path(&collector, kept, url, ack)); remove_file(ack); /* now unsent */
        assert(!capture_atomic(source, third, strlen(third))); used = CAPTURE_QUOTA;
        assert(!capture_enqueue(&collector, source, &used) && used <= CAPTURE_QUOTA);
        assert(!capture_files(queue, &files) && files.count == 2); int found_kept = 0;
        for (size_t i = 0; i < 2; ++i) found_kept |= !strcmp(files.names[i], kept);
        assert(found_kept); capture_files_free(&files);
        const char *fourth = "SimforeverProbeDB={version='0.33.0',fourth={}}";
        assert(!capture_atomic(source, fourth, strlen(fourth))); used = CAPTURE_QUOTA;
        assert(capture_enqueue(&collector, source, &used) == -1);
        assert(!capture_files(queue, &files) && files.count == 2); capture_files_free(&files);
        /* The dropped recording is still known as sent. */
        used = 0; int still = 0;
        const char *again[] = {sample, changed};
        for (int i = 0; i < 2; ++i) {
            assert(!capture_atomic(source, again[i], strlen(again[i])) && !capture_enqueue(&collector, source, &used));
        }
        assert(!capture_files(queue, &files)); still = (int)files.count; capture_files_free(&files); assert(still == 2);
        collector.url = NULL;
    }
    /* No watch list: the probe file under the game folder's accounts is found. */
    static char wow[PATH_CAP], wtf[PATH_CAP], accounts[PATH_CAP], account[PATH_CAP], saved[PATH_CAP], probe[PATH_CAP];
    assert(!path_join(wow, dir, "wow") && !path_join(wtf, wow, "WTF") && !path_join(accounts, wtf, "Account") &&
           !path_join(account, accounts, "12345#1") && !path_join(saved, account, "SavedVariables") && !path_join(probe, saved, "SimforeverProbe.lua"));
    assert(!mkdir_tree(saved)); assert(!capture_atomic(probe, sample, strlen(sample)));
    static char found[16][PATH_CAP]; assert(capture_probe_files(wow, found, 16) == 1 && !strcmp(found[0], probe));
    char *dry[] = {"test", "-config", dir, "-dry-run", NULL}; assert(!capture_init(&collector, 4, dry));
    char *values[] = {"test", "-name", "-dry-run", "-config", dir, NULL}; assert(capture_init(&collector, 5, values));
    puts("capture checks passed: full fields, strict Lua, queue, consent, independent receipts, restart, quota and diagnostics");
    return 0;
}
