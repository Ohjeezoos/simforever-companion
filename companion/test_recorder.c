/* PvP recording logic: settings defaults, crop geometry, combat log fight
 * detection, retention, the storage cap and clip names. The two excerpts are
 * real fights from the founder's logs with every name and GUID replaced; the
 * events, flags, spell ids and timings are the logs' own. */
#include <assert.h>
#include <math.h>
#include "vendor/cJSON.c"
#include "recorder.h"

/* 2026-09-26 Redridge world PvP: a 32 second fight that ends in the player's
 * death (video 21-01-45 at 74 to 106 seconds). */
static const char *redridge[] = {
    "9/26/2026 21:02:49.1792  SPELL_AURA_APPLIED,Player-1-00000002,\"Other2-Realm\",0x548,0x80000000,Player-1-00000002,\"Other2-Realm\",0x548,0x80000000,16870,\"Spell\",0x8",
    "9/26/2026 21:02:49.1792  SPELL_AURA_APPLIED,Player-1-00000003,\"Other3-Realm\",0x548,0x80000000,Player-1-00000003,\"Other3-Realm\",0x548,0x80000000,1953,\"Spell\",0x40",
    "9/26/2026 21:02:49.1792  SPELL_CAST_SUCCESS,Player-1-00000003,\"Other3-Realm\",0x548,0x80000000,0000000000000000,nil,0x80000000,0x80000000,1953,\"Spell\",0x40",
    "9/26/2026 21:02:49.2792  SPELL_CAST_START,Player-1-00000005,\"Other5-Realm\",0x548,0x80000000,0000000000000000,nil,0x80000000,0x80000000,647,\"Spell\",0x2",
    "9/26/2026 21:02:49.2792  SPELL_CAST_SUCCESS,Player-1-00000006,\"Other6-Realm\",0x514,0x80000000,Player-1-00000007,\"Other7-Realm\",0x548,0x80000000,2764,\"Spell\",0x1",
    "9/26/2026 21:02:49.2792  SWING_DAMAGE,Creature-0-8,\"Creature\",0x1148,0x80000000,Creature-0-9,\"Creature\",0xa28,0x80000000",
    "9/26/2026 21:02:50.1462  SPELL_AURA_REMOVED,Player-1-0000000A,\"Other10-Realm\",0x512,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,643,\"Spell\",0x2",
    "9/26/2026 21:02:50.2632  SPELL_CAST_SUCCESS,Player-1-0000000B,\"Enemy11-Realm\",0x548,0x80000000,Creature-0-9,\"Creature\",0xa28,0x80000000,14281,\"Spell\",0x40",
    "9/26/2026 21:02:59.4732  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:02:59.4742  SPELL_AURA_APPLIED,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:01.4742  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:03.4682  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:05.5012  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:07.4552  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:09.4492  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:11.4442  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:12.5952  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000B,\"Enemy11-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:12.6012  SPELL_AURA_APPLIED,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000B,\"Enemy11-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:13.4302  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:14.0502  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-00000011,\"Enemy17-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:14.0512  SPELL_AURA_APPLIED,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-00000011,\"Enemy17-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:14.5862  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000B,\"Enemy11-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:15.4252  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:16.0592  PARTY_KILL,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-00000011,\"Enemy17-Realm\",0x10548,0x80000000",
    "9/26/2026 21:03:16.0592  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-00000011,\"Enemy17-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:16.0592  UNIT_DIED,0000000000000000,nil,0x80000000,0x80000000,Player-1-00000011,\"Enemy17-Realm\",0x10548,0x80000000",
    "9/26/2026 21:03:16.5742  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000B,\"Enemy11-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:17.4102  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:17.9232  UNIT_DIED,0000000000000000,nil,0x80000000,0x80000000,Player-1-0000000B,\"Enemy11-Realm\",0x548,0x80000000",
    "9/26/2026 21:03:19.4762  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:21.4622  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:23.4802  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:25.2672  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-00000019,\"Enemy25-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:25.2672  SPELL_AURA_APPLIED,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,Player-1-00000019,\"Enemy25-Realm\",0x10548,0x80000000,1014,\"Spell\",0x20",
    "9/26/2026 21:03:26.3052  UNIT_DIED,0000000000000000,nil,0x80000000,0x80000000,Player-1-00000019,\"Enemy25-Realm\",0x10548,0x80000000",
    "9/26/2026 21:03:27.6632  SPELL_CAST_SUCCESS,Player-1-0000000F,\"Enemy15-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,75,\"Spell\",0x1",
    "9/26/2026 21:03:28.0952  SPELL_CAST_SUCCESS,Player-1-0000000F,\"Enemy15-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,2643,\"Spell\",0x1",
    "9/26/2026 21:03:28.2972  RANGE_DAMAGE,Player-1-0000000F,\"Enemy15-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,75,\"Spell\",0x1",
    "9/26/2026 21:03:29.0302  SPELL_DAMAGE,Player-1-0000000F,\"Enemy15-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,2643,\"Spell\",0x1",
    "9/26/2026 21:03:29.1342  SWING_DAMAGE,Player-1-0000000C,\"Enemy12-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080",
    "9/26/2026 21:03:29.1342  SWING_DAMAGE_LANDED,Player-1-0000000C,\"Enemy12-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080",
    "9/26/2026 21:03:29.2232  SPELL_DAMAGE,Player-1-0000000C,\"Enemy12-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,29470,\"Spell\",0x4",
    "9/26/2026 21:03:29.8512  SPELL_CAST_SUCCESS,Player-1-00000020,\"Enemy32-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,5116,\"Spell\",0x40",
    "9/26/2026 21:03:30.4032  SPELL_CAST_SUCCESS,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,75,\"Spell\",0x1",
    "9/26/2026 21:03:30.4052  SPELL_AURA_APPLIED,Player-1-00000020,\"Enemy32-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,5116,\"Spell\",0x40",
    "9/26/2026 21:03:30.4052  SPELL_CAST_SUCCESS,Player-1-00000020,\"Enemy32-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,75,\"Spell\",0x1",
    "9/26/2026 21:03:30.4052  SPELL_AURA_APPLIED,Player-1-00000020,\"Enemy32-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,19410,\"Spell\",0x1",
    "9/26/2026 21:03:30.9142  SPELL_CAST_SUCCESS,Player-1-0000001F,\"Enemy31-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,13549,\"Spell\",0x8",
    "9/26/2026 21:03:30.9142  SWING_DAMAGE,Player-1-0000002A,\"Enemy42-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080",
    "9/26/2026 21:03:30.9142  SWING_DAMAGE_LANDED,Player-1-0000002A,\"Enemy42-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080",
    "9/26/2026 21:03:30.9162  RANGE_DAMAGE,Player-1-0000000D,\"Enemy13-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,75,\"Spell\",0x1",
    "9/26/2026 21:03:31.0492  RANGE_DAMAGE,Player-1-00000020,\"Enemy32-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,75,\"Spell\",0x1",
    "9/26/2026 21:03:31.3352  SPELL_CAST_SUCCESS,Player-1-00000021,\"Enemy33-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,8056,\"Spell\",0x10",
    "9/26/2026 21:03:31.3362  SPELL_AURA_APPLIED,Player-1-00000021,\"Enemy33-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,8056,\"Spell\",0x10",
    "9/26/2026 21:03:31.3382  SPELL_DAMAGE,Player-1-00000021,\"Enemy33-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080,8056,\"Spell\",0x10",
    "9/26/2026 21:03:31.3412  UNIT_DIED,0000000000000000,nil,0x80000000,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000080",
};
/* 2026-11-08, a release session: a 40 second fight that ends by going quiet,
 * then a second one against a warlock who is killed, acts again three seconds
 * later and is killed again. */
static const char *release[] = {
    "11/8/2026 18:39:45.5511  SPELL_AURA_REFRESH,Player-1-00000002,\"Other2-Realm\",0x518,0x80000000,Player-1-00000002,\"Other2-Realm\",0x518,0x80000000,1328826,\"Spell\",0x1",
    "11/8/2026 18:39:45.6841  SPELL_AURA_REMOVED_DOSE,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,1299038,\"Spell\",0x1",
    "11/8/2026 18:39:46.2841  SPELL_AURA_REFRESH,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,1328826,\"Spell\",0x1",
    "11/8/2026 18:39:46.6511  SPELL_AURA_REMOVED_DOSE,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,1299038,\"Spell\",0x1",
    "11/8/2026 18:39:46.7511  SPELL_AURA_REFRESH,Player-1-00000004,\"Other4-Realm\",0x518,0x80000000,Player-1-00000004,\"Other4-Realm\",0x518,0x80000000,1328826,\"Spell\",0x1",
    "11/8/2026 18:39:47.6351  SPELL_AURA_REMOVED_DOSE,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,1299038,\"Spell\",0x1",
    "11/8/2026 18:39:48.6691  SPELL_AURA_REMOVED_DOSE,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,Player-1-00000003,\"Other3-Realm\",0x518,0x80000000,1299038,\"Spell\",0x1",
    "11/8/2026 18:39:51.3361  SPELL_CAST_FAILED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,0000000000000000,nil,0x80000000,0x80000000,6770,\"Spell\",0x1",
    "11/8/2026 18:39:51.6191  SPELL_AURA_REFRESH,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,1328826,\"Spell\",0x1",
    "11/8/2026 18:39:52.1381  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,6770,\"Spell\",0x1",
    "11/8/2026 18:39:52.1381  SPELL_AURA_APPLIED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,1324482,\"Spell\",0x1",
    "11/8/2026 18:39:52.1381  SPELL_AURA_APPLIED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,6770,\"Spell\",0x1",
    "11/8/2026 18:39:56.4741  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:39:56.4741  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:39:56.4741  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,8724,\"Spell\",0x1",
    "11/8/2026 18:39:56.4751  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,8724,\"Spell\",0x1",
    "11/8/2026 18:39:57.4531  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,14278,\"Spell\",0x1",
    "11/8/2026 18:39:57.4541  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,14278,\"Spell\",0x1",
    "11/8/2026 18:39:57.9021  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:39:57.9021  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:39:58.2691  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:39:58.2691  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:39:58.2691  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:39:59.7041  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1329283,\"Spell\",0x1",
    "11/8/2026 18:39:59.7041  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1329283,\"Spell\",0x1",
    "11/8/2026 18:39:59.7051  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:39:59.7051  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:00.0691  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:00.7861  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:00.7861  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:01.1861  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:01.1861  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:01.1871  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:01.7861  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:01.8881  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:01.8881  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:02.4881  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,8724,\"Spell\",0x1",
    "11/8/2026 18:40:02.4881  SPELL_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,8724,\"Spell\",0x1",
    "11/8/2026 18:40:03.4051  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:40:03.4051  SPELL_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:40:03.7531  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:03.7541  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:03.7541  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:03.7541  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:04.2041  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:04.2041  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:05.4871  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:05.6881  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:06.1221  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:40:06.1231  SPELL_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:40:06.7041  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:06.7051  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18223,\"Spell\",0x20",
    "11/8/2026 18:40:06.7051  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:06.7051  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18223,\"Spell\",0x20",
    "11/8/2026 18:40:07.1881  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:07.1881  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:07.2881  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:07.2881  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:07.7391  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:08.5401  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:08.5411  SPELL_AURA_APPLIED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:08.9721  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1292152,\"Spell\",0x4",
    "11/8/2026 18:40:09.1401  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:09.7221  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:10.2391  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:10.2391  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:10.5061  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:11.6901  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:12.5571  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:13.1901  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,1106,\"Spell\",0x20",
    "11/8/2026 18:40:13.1901  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:13.1911  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:13.7241  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:14.0731  SPELL_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,1106,\"Spell\",0x20",
    "11/8/2026 18:40:14.5401  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:14.6411  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:14.6411  SPELL_AURA_REFRESH,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:15.7411  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:16.1911  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:16.1911  SPELL_AURA_REFRESH,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:16.5241  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:17.6911  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:17.7921  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:40:18.4581  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:19.2251  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:20.5591  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:20.6761  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:22.1431  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:22.4761  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:23.6931  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:24.4771  SPELL_PERIODIC_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1943,\"Spell\",0x1",
    "11/8/2026 18:40:25.1941  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:26.7281  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:28.1611  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:29.6951  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:31.2291  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:40:32.6371  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:40:59.3701  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,8724,\"Spell\",0x1",
    "11/8/2026 18:40:59.3711  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,8724,\"Spell\",0x1",
    "11/8/2026 18:40:59.8751  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:40:59.8751  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:00.3601  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:41:00.3611  PARTY_KILL,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:00.3611  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:41:00.4601  UNIT_DIED,0000000000000000,nil,0x80000000,0x80000000,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:03.8801  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:41:03.8801  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:41:04.0261  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:04.0281  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:41:04.0301  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:04.0301  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:41:04.1431  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1292152,\"Spell\",0x4",
    "11/8/2026 18:41:05.2931  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:41:05.2941  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:41:05.4101  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:05.7441  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:06.8441  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:41:06.8441  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:41:06.8441  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
    "11/8/2026 18:41:07.3611  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:41:07.5611  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:07.5611  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:08.3441  SPELL_CAST_SUCCESS,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18223,\"Spell\",0x20",
    "11/8/2026 18:41:08.3451  SPELL_AURA_APPLIED,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18223,\"Spell\",0x20",
    "11/8/2026 18:41:08.3451  SWING_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:09.1461  SPELL_CAST_SUCCESS,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:41:09.1461  SPELL_MISSED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1759,\"Spell\",0x1",
    "11/8/2026 18:41:09.3781  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6217,\"Spell\",0x20",
    "11/8/2026 18:41:09.3781  SWING_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:09.3791  SWING_DAMAGE_LANDED,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:09.8121  PARTY_KILL,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:09.8121  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000,1292152,\"Spell\",0x4",
    "11/8/2026 18:41:09.8121  UNIT_DIED,0000000000000000,nil,0x80000000,0x80000000,Player-1-00000006,\"Enemy6-Realm\",0x10548,0x80000000",
    "11/8/2026 18:41:09.8151  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,18265,\"Spell\",0x20",
    "11/8/2026 18:41:09.8151  SPELL_PERIODIC_DAMAGE,Player-1-00000006,\"Enemy6-Realm\",0x548,0x80000000,Player-1-00000001,\"Self-Realm\",0x511,0x80000001,6223,\"Spell\",0x20",
};

static double local_time(int y, int mo, int d, int H, int M, double S) {
    struct tm t; memset(&t, 0, sizeof(t));
    t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = H; t.tm_min = M; t.tm_isdst = -1;
    return (double)mktime(&t) + S;
}
static int near(double a, double b) { return fabs(a - b) < 0.0005; }
static int feed(RecFight *f, const char **lines, size_t n, RecFightResult *out, int cap) {
    int got = 0; RecFightResult done; RecLogLine l;
    for (size_t i = 0; i < n; ++i) {
        assert(!recorder_parse_line(lines[i], strlen(lines[i]), &l));
        if (recorder_fight_line(f, &l, &done) && got < cap) out[got++] = done;
    }
    return got;
}

int main(void) {
    /* Settings: recording is off until the player turns it on, including for
     * an existing install whose settings file predates it. */
    RecorderSettings s; recorder_settings_defaults(&s);
    assert(s.enabled == 0 && s.mic == 1 && s.cap_gb == 20 && !s.folder[0]);
    cJSON *prefs = cJSON_Parse("{\"completeRecordings\":true,\"autorun\":true}");
    recorder_settings_read(&s, prefs); assert(!s.enabled && s.mic && s.cap_gb == 20 && !s.folder[0]);
    recorder_settings_read(&s, NULL); assert(!s.enabled && s.cap_gb == 20);
    s.enabled = 1; s.mic = 0; s.cap_gb = 100; strcpy(s.folder, "D:\\Clips");
    assert(!recorder_settings_write(&s, prefs));
    RecorderSettings back; recorder_settings_read(&back, prefs);
    assert(back.enabled && !back.mic && back.cap_gb == 100 && !strcmp(back.folder, "D:\\Clips"));
    assert(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(prefs, "autorun")));
    cJSON_Delete(prefs);
    prefs = cJSON_Parse("{\"recordPvp\":1,\"recordingsCapGB\":0,\"recordMic\":\"no\"}");
    recorder_settings_read(&s, prefs); assert(!s.enabled && s.mic && s.cap_gb == 20); cJSON_Delete(prefs);

    /* Crop: the centre 16:9 of an ultrawide at full height, never scaled up. */
    RecorderCrop c;
    assert(!recorder_crop(5120, 1440, &c) && c.x == 1280 && c.y == 0 && c.w == 2560 && c.h == 1440 && c.out_w == 2560 && c.out_h == 1440);
    assert(!recorder_crop(3440, 1440, &c) && c.x == 440 && c.w == 2560 && c.out_w == 2560 && c.out_h == 1440);
    assert(!recorder_crop(2560, 1440, &c) && c.x == 0 && c.w == 2560 && c.out_w == 2560);
    assert(!recorder_crop(1920, 1080, &c) && c.w == 1920 && c.out_w == 1920 && c.out_h == 1080);
    assert(!recorder_crop(7680, 2160, &c) && c.x == 1920 && c.w == 3840 && c.h == 2160 && c.out_w == 2560 && c.out_h == 1440);
    assert(!recorder_crop(3840, 1600, &c) && c.w == 2844 && c.out_w == 2560 && c.out_h == 1440);
    assert(!recorder_crop(2560, 1600, &c) && c.w == 2560 && c.h == 1600 && c.out_w == 2304 && c.out_h == 1440);
    assert(!recorder_crop(1281, 721, &c) && c.w == 1280 && c.h == 720 && c.out_w == 1280 && c.out_h == 720);
    assert(recorder_crop(0, 1440, &c) && recorder_crop(5120, 20, &c));

    /* Lines: both timestamp forms, quoted fields holding commas. */
    RecLogLine l;
    const char *zoned = "10/6/2026 09:30:03.721-7  SPELL_DAMAGE,Player-1-00000001,\"Self, Realm\",0x511,0x0,Player-1-00000002,\"Enemy-Realm\",0x548,0x0,686,\"Shadow Bolt\",0x20";
    assert(!recorder_parse_line(zoned, strlen(zoned), &l));
    assert(near(l.t, (double)(recorder_days(2026, 10, 6) * 86400 + 9 * 3600 + 30 * 60 + 7 * 3600) + 3.721));
    assert(!strcmp(l.event, "SPELL_DAMAGE") && !strcmp(l.src_name, "Self, Realm") && l.src_flags == 0x511 && l.dst_flags == 0x548 && l.spell == 686);
    assert(recorder_spell_class(686) == 5 && recorder_spell_class(116) == 3 && recorder_spell_class(1) == 0);
    assert(recorder_parse_line("not a line", 10, &l) == -1);

    /* The Redridge fight: from its first exchange to the player's death. */
    RecFight f; memset(&f, 0, sizeof(f)); RecFightResult got[4];
    assert(feed(&f, redridge, sizeof(redridge) / sizeof(*redridge), got, 4) == 1);
    assert(near(got[0].start, local_time(2026, 9, 26, 21, 2, 59.4732)) && near(got[0].end, local_time(2026, 9, 26, 21, 3, 31.3412)));
    assert(got[0].died && !got[0].won && got[0].from_me && got[0].from_them && recorder_fight_worth(&got[0]) && !f.open);
    char name[300]; struct tm when; memset(&when, 0, sizeof(when));
    when.tm_year = 126; when.tm_mon = 8; when.tm_mday = 26; when.tm_hour = 21; when.tm_min = 2; when.tm_sec = 59;
    recorder_clip_name(name, sizeof(name), &when, &got[0]);
    assert(!strncmp(name, "2026-09-26 21-02-59 PvP vs Enemy", 32) && strstr(name, " - died.mp4") && recorder_is_clip_name(name));

    /* The release session: a quiet ending, then the warlock killed twice. */
    memset(&f, 0, sizeof(f));
    assert(feed(&f, release, sizeof(release) / sizeof(*release), got, 4) == 1);
    assert(near(got[0].start, local_time(2026, 11, 8, 18, 39, 52.1381)) && near(got[0].end, local_time(2026, 11, 8, 18, 40, 32.6371)));
    assert(!got[0].died && !got[0].won && recorder_fight_worth(&got[0]));
    assert(f.open && near(f.cur.start, local_time(2026, 11, 8, 18, 40, 59.3701)));
    double second_death = local_time(2026, 11, 8, 18, 41, 9.8121);
    assert(near(f.closing, second_death));
    /* The log may hold its last lines back; the PC clock closes it only once
     * even a held-back log would have shown the fight going on. */
    assert(!recorder_fight_tick(&f, second_death + REC_POSTROLL + REC_LOG_LAG - 1, &got[1]));
    assert(recorder_fight_tick(&f, second_death + REC_POSTROLL + REC_LOG_LAG + 1, &got[1]));
    assert(near(got[1].end, second_death) && got[1].won && !got[1].died && got[1].nopp == 1 && got[1].opp[0].cls == 5);
    memset(&when, 0, sizeof(when)); when.tm_year = 126; when.tm_mon = 10; when.tm_mday = 8; when.tm_hour = 18; when.tm_min = 40; when.tm_sec = 59;
    recorder_clip_name(name, sizeof(name), &when, &got[1]);
    assert(!strcmp(name, "2026-11-08 18-40-59 PvP vs Enemy6 (Warlock) - won.mp4"));

    /* A later line after the quiet period closes a fight at its last exchange. */
    memset(&f, 0, sizeof(f));
    const char *gap[] = {
        "9/26/2026 20:00:00.0000  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x0,Player-1-00000002,\"Enemy2-Realm\",0x10548,0x0,686,\"Spell\",0x20",
        "9/26/2026 20:00:16.0000  SPELL_AURA_REMOVED,Player-1-00000001,\"Self-Realm\",0x511,0x0,Player-1-00000002,\"Enemy2-Realm\",0x548,0x0,172,\"Spell\",0x20",
    };
    assert(feed(&f, gap, 2, got, 4) == 1 && near(got[0].end, local_time(2026, 9, 26, 20, 0, 0)) && !f.open);
    /* One damage tick on a passing enemy, never answered, earns no clip. */
    assert(got[0].from_me == 1 && !got[0].from_them && !recorder_fight_worth(&got[0]));
    /* A friendly or neutral player, a creature, or another player's fight is not PvP. */
    const char *other[] = {
        "9/26/2026 20:01:00.0000  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x0,Player-1-00000003,\"Friend-Realm\",0x518,0x0,686,\"Spell\",0x20",
        "9/26/2026 20:01:00.0000  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x0,Creature-0-1,\"Boar\",0xa48,0x0,686,\"Spell\",0x20",
        "9/26/2026 20:01:00.0000  SPELL_DAMAGE,Player-1-00000004,\"Ally-Realm\",0x514,0x0,Player-1-00000002,\"Enemy2-Realm\",0x548,0x0,686,\"Spell\",0x20",
        "9/26/2026 20:01:00.0000  SPELL_DAMAGE,Player-1-00000001,\"Self-Realm\",0x511,0x0,Pet-0-1,\"Wolf\",0x1148,0x0,686,\"Spell\",0x20",
    };
    assert(feed(&f, other, 4, got, 4) == 0 && !f.open);

    /* Clip names: realm dropped, characters Windows refuses removed, three
     * opponents named and the rest counted. */
    RecFightResult r; memset(&r, 0, sizeof(r)); r.nopp = 5;
    const char *names[] = {"Ael/inn-Realm", "Grim:ghoul-Realm-PvP-EU", "Zed", "Moo-X", "Kek-Y"};
    for (int i = 0; i < 5; ++i) strcpy(r.opp[i].name, names[i]);
    r.opp[0].cls = 3; r.opp[2].cls = 8;
    memset(&when, 0, sizeof(when)); when.tm_year = 126; when.tm_mon = 11; when.tm_mday = 7; when.tm_hour = 9; when.tm_min = 5; when.tm_sec = 3;
    recorder_clip_name(name, sizeof(name), &when, &r);
    assert(!strcmp(name, "2026-12-07 09-05-03 PvP vs Aelinn (Mage), Grimghoul, Zed (Rogue) and 2 more.mp4"));
    char tiny[40]; recorder_clip_name(tiny, sizeof(tiny), &when, &r); assert(strlen(tiny) < sizeof(tiny) && !strcmp(tiny + strlen(tiny) - 4, ".mp4"));
    assert(!recorder_is_clip_name("holiday.mp4") && !recorder_is_clip_name("2026-12-07 09-05-03 Raid.mp4") && !recorder_is_clip_name("2026-12-07 09-05-03 PvP vs A.mkv"));

    /* Buffer segments: kept for REC_BUFFER, and longer while a clip needs them. */
    double now = 100000;
    assert(!recorder_segment_expired(now - REC_BUFFER + 1, now, -1));
    assert(recorder_segment_expired(now - REC_BUFFER - 1, now, -1));
    assert(!recorder_segment_expired(now - REC_BUFFER - 1, now, now - REC_BUFFER - 5));
    assert(recorder_segment_expired(now - REC_BUFFER - 10, now, now - REC_BUFFER - 5));
    assert(REC_BUFFER >= REC_LOG_LAG + REC_PREROLL);

    /* Storage cap: oldest clips go first until the total fits. */
    unsigned long long sizes[4] = {8ull << 30, 8ull << 30, 8ull << 30, 1ull << 30};
    long long times[4] = {300, 100, 200, 400}; int drop[4];
    assert(recorder_cap_select(sizes, times, 4, 20, drop) == 1 && drop[1] && !drop[0] && !drop[2] && !drop[3]);
    assert(recorder_cap_select(sizes, times, 4, 100, drop) == 0);
    assert(recorder_cap_select(sizes, times, 4, 1, drop) == 3 && drop[0] && drop[1] && drop[2] && !drop[3]);
    puts("recorder: ok");
    return 0;
}
