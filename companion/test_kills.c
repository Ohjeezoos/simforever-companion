#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "kills.h"

int main(void) {
    const char *saved =
        "SimforeverProbeDB = {\n[\"killShots\"] = {\n1111111111,\n},\n}\n"
        "SimforeverProbeSettings = {\n[\"killScreenshots\"] = true,\n[\"killShots\"] = {\n"
        "1795700000, -- [1]\n1795700300, -- [2]\n},\n[\"other\"] = { 1795709999 },\n}\n";
    long long kills[8];
    int n = kill_shots_from(saved, kills, 8);
    /* Only the settings' own list: not the probe's records, not a later table. */
    assert(n == 2 && kills[0] == 1795700000LL && kills[1] == 1795700300LL);
    assert(kill_shots_from("SimforeverProbeDB = {}\n", kills, 8) == 0);
    assert(kill_shots_from(NULL, kills, 8) == 0);
    assert(kill_shots_from(saved, kills, 1) == 1);

    long long at = screenshot_moment("WoWScrnShot_112526_003349.jpg");
    struct tm t = {0}; t.tm_year = 126; t.tm_mon = 10; t.tm_mday = 25; t.tm_hour = 0; t.tm_min = 33; t.tm_sec = 49; t.tm_isdst = -1;
    assert(at == (long long)mktime(&t));
    assert(screenshot_moment("WoWScrnShot_112526_003349.tga") == -1);
    assert(screenshot_moment("holiday.jpg") == -1);
    assert(screenshot_moment("WoWScrnShot_132526_003349.jpg") == -1);

    long long list[2] = { 1000, 5000 };
    assert(kill_for_shot(1000, list, 2) == 1000);
    assert(kill_for_shot(1014, list, 2) == 1000);
    assert(kill_for_shot(999, list, 2) == 1000);
    assert(kill_for_shot(1020, list, 2) == 0);
    assert(kill_for_shot(4000, list, 2) == 0);
    puts("kills: ok");
    return 0;
}
