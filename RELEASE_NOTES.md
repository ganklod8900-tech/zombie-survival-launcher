# v0.2.1 — co-op survival preview

Includes all v0.2.0 features below and fixes the overlong `/help` message. Existing release files are kept unchanged.

- Four transactional crafting recipes: bandage, splint, Molotov and bat.
- Persistent bleeding/fracture states, treatment, medicine bonuses and on-foot movement correction.
- Three persistent skills with a level-five cap; mechanics reduces timed repairs.
- SQLite schema v2, verified pre-migration v1 backup, migration without resetting accounts/vehicles/cargo/world.
- Actual server tests for two logical accounts sharing the last cargo item and one supply cache, persistent crafted weapons, wound/XP reload, process restart and SIGKILL rollback.

Download `ZS-Launcher-Windows.zip` for the launcher or `zs-server.zip` for the host. Stop the old server, retain config.json and scriptfiles, replace program files and start through `python start.py`. Do not delete your database. New v1 databases are migrated by the Python tool after creating a checked backup; direct v1 binary startup refuses migration.

The release remains a preview. It has not been run on Windows with GTA, two actual GTA clients or ten players; logical account/database tests do not prove gameplay synchronization or visual behavior. Game files are not included. No private signing key or live player data are published.
