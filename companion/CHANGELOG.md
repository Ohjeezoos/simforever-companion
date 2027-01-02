# 0.71.1

- Includes addon 0.57.1: a sharp logo on the minimap button and tidier windows.

# 0.71.0

- Includes addon 0.57.0: windows, settings and menu in the game's own look.

# 0.70.1

- Includes addon 0.56.1: a softer gold on the experience bar, without text.

# 0.70.0

- Includes addon 0.56.0: an option to show on your experience bar what your
  completed quests would give.

# 0.69.0

- Includes addon 0.55.0: one settings window, map borders off until you turn
  them on, and a cleaner saved builds window.

# 0.68.0

- Includes addon 0.54.0: the world map shows borders only around the sub-zones
  the Legacy Challenge "Explorer" still asks for.

# 0.67.0

- Includes addon 0.53.0: the world map shows borders only around sub-zones you
  have not explored yet.

# 0.66.0

- Includes addon 0.52.0: the world map shows the borders of each sub-zone.

# 0.65.1

- Includes addon 0.51.1: saved builds show each item with its own icon.

# 0.65.0

- The companion says how many saved builds your account holds, and what to do
  when it holds none. A new link opens the build planner.
- Bundles addon 0.51.0.

# 0.64.0

- Saved builds reach the addon by themselves: the companion checks your account
  every minute while it is running. There is no refresh button any more.
- The local store of recordings no longer fills up: when it is full, the oldest
  copies already on the server make room for new ones.
- Bundles addon 0.50.0.

# 0.63.0

- The saved builds window says where to get most items: boss and dungeon,
  raid, quest, vendor, PvP reward or profession.
- Bundles addon 0.49.0 with the redesigned saved builds window.

# 0.62.0

- Refresh saved builds brings the builds saved to your account into the addon.
- Bundles addon 0.48.0 with the saved builds window, its minimap button and the
  reworked achievement window.

# 0.61.0

- Bundles Simforever Probe 0.47.0: at each pull the addon also writes down
  your own character's attack power, spell power and crit by school, the
  temporary enchant on each weapon, your ammunition, the zone you are in and
  the amount of the Well Fed buff you carry, readings the combat log does not
  contain. Only your own character is read.

# 0.60.0

- Windows: the companion can record your PvP fights. Turn on Record PvP
  fights in settings; it is off until you do. Each fight with another
  player, including duels and battlegrounds, is saved as a video from about
  10 seconds before it to 5 seconds after, named by date, opponents and
  whether you won or died. Only the game window is recorded, in 2560x1440 at
  60 fps from the centre of an ultrawide screen, with game sound, your
  microphone and both mixed on separate tracks. Videos are saved in
  Videos\Simforever, stay on your PC and are never uploaded; the oldest are
  deleted past a storage limit (20 GB unless you change it).

# 0.56.0

- A linked Windows companion names its account on each complete recording it
  sends, so the gold, titles, transmog appearances, achievements and
  battleground results in it count for that account's characters on the
  leaderboards and the battleground ladder. Recordings from an unlinked
  companion do not count there.
- The complete-recordings notice lists what those recordings now carry: gold,
  titles, transmog appearance counts, achievement progress, kill screenshot
  moments and battleground results.
- Bundles Simforever Probe 0.45.0. Its fixes are listed in the addon's
  changelog.

# 0.55.0

- Bundles Simforever Probe 0.44.0, which adds 171 Wrath of the Lich King
  achievements that fit WoW Forever, in a window you open with `/sfa` in game.
  Progress is kept in the addon's saved data and sent with complete
  recordings.

# 0.54.0

- Bundles Simforever Probe 0.43.0, which counts the transmog appearances and
  sets your characters have unlocked, as the game's appearance collection
  counts them, for the transmog leaderboard.

# 0.53.0

- Bundles Simforever Probe 0.42.0, which counts and names the titles each of
  your characters knows, for the titles leaderboard.

# 0.52.0

- Bundles Simforever Probe 0.41.0, which keeps the gold each of your
  characters carries for the wealth leaderboard.

# 0.51.0

- Bundles Simforever Probe 0.40.0, which keeps each battleground's final
  scoreboard and winner for the upcoming battleground ladder.

# 0.50.0

- Kill screenshots for your world PvP kill page. With your account linked and
  your kill page turned on, the companion uploads the screenshots Simforever
  Probe 0.39.0 took at your world PvP kills (`/sfp screenshots on` in game),
  and no other screenshot. Turning the page off on the website stops the
  uploads and deletes the ones already sent.
- A **My kill page** button opens the public kill pages once your account is
  linked.

# 0.49.0

- Bundles Simforever Probe 0.38.0, which also records the item in your
  ammunition slot with your gear. Combat logs never name the arrows or bullets
  a shot carries, so a hunter's recorded ammunition is what lets an Auto Shot's
  damage be split into ranged attack power and the ammunition's own share.

# 0.48.0

- Complete recordings reach the platform. The companion finds Simforever
  Probe's saved file in your game folder by itself, and sends a recording of
  any size up to 64 MB compressed (a 28 MB file goes as about 2 MB), where
  before only recordings under 8 MB could be sent and none were. Your shape-
  shift form, buffs and pet now arrive with your character's readings.
- Bundles miniz 3.0.2 (MIT) to compress recordings.

# 0.47.0

- The window no longer says Syncing for the whole time you play. A session's
  combat log is sent about 15 minutes after the game stops writing it; until
  then the window says Recording, and Syncing means an upload is under way.
- Bundles Simforever Probe 0.37.0: inspecting another player shows their gear
  again, and nearby players are read at most every five minutes each.

# 0.46.0

- Bundles Simforever Probe 0.36.0, which keeps the last time each nearby
  player was seen at a level and records the auras they carry. The addon
  installs once the release gate names 0.36.0.

# 0.45.0

- Windows companions no longer flash terminal windows when they start or
  restart into an update. The background worker looks up the game folder with
  Windows' own `reg` tool, and on a system whose default terminal is Windows
  Terminal each lookup opened a window that took focus. The worker now runs
  with a hidden console that those lookups share.

# 0.44.0

- A running companion checks for an update every six hours, as well as when
  it starts. Once a newer release is downloaded and verified, it stops its
  worker and restarts into it: on Windows quietly in the tray, between tasks
  (never during setup or account linking); on Linux and macOS in place, so a
  terminal or service keeps running it. `--no-update` turns off both checks.

# 0.43.0

- Windows companions send only the part of a combat log the Simforever
  server does not have yet. The server continues the SHA-256 of the earlier
  upload over the new bytes, so the whole log is still verified. A log the
  server no longer knows is sent whole once.
- Logs over 256 MB are sent in parts of up to 16 MB, each ending on a line,
  instead of staying queued.
- Anonymous Windows companions send combat logs again. Since 0.41.0 the
  legacy worker saved the `-logs=false` the companion gives it as
  `skipCombatLogs`, and the C uploader then read that as the player's choice,
  so no anonymous log was sent. The C uploader now follows the sharing
  setting, a `-logs=false` given on the command line, and
  `shareCombatLogs: false` in config.json. A `-logs=false` someone ran once
  by hand before 0.41.0 and that was saved is no longer kept; give it again.
- Linux and macOS companions, and companions using a custom upload server,
  send combat logs from C as well: on the Simforever server as appends, and
  to a custom server's own log route as the whole file once it has gone
  unchanged for 15 minutes. The legacy worker no longer re-sends logs every
  minute. `--no-logs` turns the C sender off for a launcher run.

# 0.42.0

- Windows companions wait until a combat log has stopped growing for 15
  minutes, as the companion itself sees its size, before sending it. The game
  keeps the log open while you play, and Windows reports an open file's old
  size and time, so 0.41.0 re-sent the whole growing log about every five
  minutes during a session.

# 0.41.0

- Windows companions on the Simforever server send combat logs from C for
  anonymous players too, after 15 unchanged minutes, through the account
  service's anonymous route. Logs the legacy uploader already sent are
  recognised by hash and not sent again. Custom upload servers keep the
  legacy uploader.

# 0.40.0

- Linked Windows companions send a session's combat log after it has been
  unchanged for 15 minutes instead of 60 seconds, so a long session is no
  longer re-sent whole after every pause. The account service also forwards
  only the new lines of a re-sent log and charges the daily allowance for them.

# 0.39.0

- Install or update Simforever Probe only once the published addon gate clears
  that exact addon version for players. A held, changed or unreachable gate
  leaves the game folder untouched; a running companion checks again every five
  minutes and installs as soon as the version is cleared.

# 0.38.0

- Link the Windows companion to a Discord contributor account with a browser
  code. Show the account's points without changing automatic collection.
- Protect device credentials with Windows DPAPI. Keep them out of the embedded
  interface, command line and legacy uploader configuration.
- Send linked combat logs through the authenticated C service. Keep existing
  sharing preferences and support revocation from the website.

# 0.37.3

- Remove the redundant Close button. Settings shows only Cancel and Save,
  which return to the sync screen.

# 0.37.2

- Match the settings scrollbar to the navy/brass interface, with a narrow
  rounded thumb, transparent track and hover feedback. Fit settings in the
  normal window without scrolling.

# 0.37.1

- Avoid hashing growing combat logs for sync status. Wait for an upload receipt
  or the uploader's stability window before checking their contents.

# 0.37.0

- Start sharing automatically on fresh Windows installations. Remove the
  separate activation button and keep pause controls in settings.
- Show Ready to sync, Syncing or Synced based on current files and upload
  receipts. Reuse file hashes while their metadata is unchanged.
- Preserve existing sharing choices, including paused sharing and complete
  recordings kept locally.
- Prepare the matching download-page disclosure for the published 0.37 release.

# 0.36.0

- Install the companion and addon automatically when a valid Forever client is
  detected. Show folder selection only when detection fails.
- Restore the original navy/brass HTML interface with a C WebView2 host.
- Keep upload permission separate from installation and preserve prior consent.
- Create the GUI browser only when the window is opened. Closing it releases
  the browser while the background worker keeps running.

# 0.35.1

- Check and update the bundled addon once at companion startup. Remove periodic
  addon checks; log collection and uploads continue normally in the background.

# 0.35.0

- Add Windows setup with common-path detection across mounted drives, recursive
  folder selection and cancellable full-disk search.
- Validate Blizzard's actual Forever product metadata before installing.
- Install a per-user companion copy and Start menu shortcut; start silently at
  sign-in through a Startup shortcut that supports long command arguments.
- Keep tracking when the window closes or minimizes. Add a tray menu to reopen
  the window, change startup behavior or quit.
- Use a compact setup screen with sharing and startup preferences in settings.
- Preserve separately recorded complete-recording consent without prompting
  during background startup.

# 0.34.0

- Bundle Simforever Probe 0.35.0 and install it automatically in the Forever
  client's addon folder, including while offline.
- Keep newer addon versions and back up the previous runtime folder when
  updating or repairing an installation.
- Follow an installed `_forever_` client from an older saved beta path.
- Add `--no-addon`, `--install-addon` and `--addon-version` commands.

Upload consent, existing recordings and watch history are preserved.
