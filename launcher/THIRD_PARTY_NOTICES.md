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
