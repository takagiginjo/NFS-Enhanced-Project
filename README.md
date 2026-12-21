# NFS Rivals Enhanced / Unleashed Hybrid

Migrated from [takagiginjo/AC-Probe-repo — rivals-unleashed-hybrid](https://github.com/takagiginjo/AC-Probe-repo/tree/rivals-unleashed-hybrid) at [`374a0b4`](https://github.com/takagiginjo/AC-Probe-repo/commit/374a0b4e36105529ca1d3acbd0090996071ccbf1). The original source history and previous Actions artifacts remain available in the original repository.

The full editable Unleashed project is under `unleashed/`, together with the custom ReShade addon under `rivals-enhanced/`. The large generated third-party Zydis.c file is restored from the checksum-verified archived source by CI. The Windows workflow builds both `RivalsUnleashed.asi` and `dinput8.dll` alongside the addon. Use either the standalone dinput8 proxy OR the ASI with a compatible loader, not both. See [HYBRID.md](HYBRID.md) for installation and features.
