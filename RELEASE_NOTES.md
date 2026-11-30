# v0.1.0 — первая тестовая сборка

Windows GUI launcher, signed release downloads and the open.mp co-op server core for up to 10 human players.

- Download `ZS-Launcher-Windows.zip` for the launcher, instructions and publisher utility.
- `ZS-Launcher.exe` also contains its public update profile and server bundle.
- `zs-server.zip` contains the separate server core and save/backup tools.
- No GTA game files, player database, login tokens or private signing key are included.
- Server runtime is installed separately from its pinned official release.

Passed Go tests, Windows cross-build/static checks, and actual open.mp server persistence/restart/crash tests. Windows UI and ten real GTA clients have not yet been tested. This server core does not yet port every feature of the single-player 30-module pack.

The launcher uses an installed GTA copy or the user's local ZIP/installer. It does not download full GTA game files. The included server binds to localhost until the owner configures a reachable host and creates player accounts.
