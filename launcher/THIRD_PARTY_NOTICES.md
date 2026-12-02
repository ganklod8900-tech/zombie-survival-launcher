# Third-party components

The launcher uses Go and modernc.org/sqlite (pure Go SQLite), so no Python
interpreter or external SQLite DLL is required. SQLite is public domain.
modernc.org/sqlite, modernc.org/libc, modernc.org/memory and modernc.org/mathutil
are distributed under their upstream licenses (MPL-2.0 for the modernc wrappers).
Dependency versions and checksums are recorded in go.mod and go.sum. Source and
license texts are available from https://gitlab.com/cznic/sqlite and the module
paths listed in go.mod; unchanged dependencies are obtained with `go mod download`.
Other Go dependencies retain their upstream MIT/BSD licenses, including
Go's BSD-licensed x/sys. This project does not replace those licenses.

The launcher downloads the unmodified official open.mp server and client from
openmultiplayer GitHub Releases with pinned SHA-256 hashes. They remain separate
third-party programs under their upstream license terms:
https://github.com/openmultiplayer/open.mp and
https://github.com/openmultiplayer/launcher . No GTA game files are included.

Automatic client setup obtains unmodified official SA-MP/open.mp resources from
https://assets.open.mp/samp_clients.7z and the version 7 open.mp client plugin
from https://assets.open.mp/omp-client-7.dll . Version metadata is published at
https://api.open.mp/launcher . The pinned SHA-256 values and per-file manifest
are included in client_install.go and assets/client-files.json. These files
remain under their upstream terms and are downloaded separately.
The 7z reader github.com/bodgit/sevenzip and dependencies are pure Go. Their
license texts are included in THIRD_PARTY_LICENSES.txt.
Microsoft Visual C++ and DirectX installers are downloaded unmodified from
Microsoft servers and remain subject to Microsoft terms.

## Terrain and authored infected meshes (0.11.0)

The server contains the factual one-metre SAfull height field from MapAndreas
v1.2.1 (Kye / SA-MP Team), split without changing its samples. Source:
https://github.com/philip1337/samp-plugin-mapandreas . No plugin binary is linked.
SHA256: 07e37ce9f70bc88d57589c92751915df1d24f40d62eb5c6d81dda4927232e1fb.

The infected meshes use the MakeHuman hm08 base mesh and weights (CC0 1.0,
commit a8bc2d54ff0ac92e78ff71431b1023eda42bf482). The sculpting and clothing
colors are authored for this project. Asset sources and the CC0 license are
included in client/models/source/makehuman-hm08.tar.gz.
https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/LICENSE.md
No Rockstar meshes or textures are distributed. DragonFF (GPL-3.0, external build tool, commit
319847f7803f102c5aa31fa38e8b3284117db40a) exports and reimports the models.
DragonFF code is not included in the launcher; https://github.com/Parik27/DragonFF .
Blender sources and generator: client/models and tools/build_infected_models.py.

## Physical key bridge (0.12.0)

Ultimate ASI Loader v10.1.0 (ThirteenAG, MIT) is embedded as dinput8.dll.
Official source: https://github.com/ThirteenAG/Ultimate-ASI-Loader .
The original key bridge uses SA-MP API layout metadata from BlastHack SAMP-API
(MIT, commit 6d4db99ab41f19d1a6a7c6cd48f5878bd1e14b62). Source and notices:
client/hotkeys. Full license texts are in THIRD_PARTY_LICENSES.txt and are
installed as .zs-hotkeys/LICENSES.txt. No GTA/SAMP binary is included in the bridge.
