# RenHDrum (macOS)

HD rumble translation by [trzz1214/RenHDrum](https://github.com/trzz1214/RenHDrum), MIT OR Apache-2.0
(`LICENSE-MIT`, `LICENSE-APACHE`).

- `renhdrum_recomp_bridge.c`, `renhdrum_recomp_bridge.h` (from `integrations/recomp-c/bridge/`) and `renhdrum.h`
  (from `include/`): **unchanged** copies of v0.8.0 (commit `493dfddc7967bd184423d16b84287882e0e363ec`). To update,
  copy the new files over these and change the version in `recomp/renhdrum_mac.py`.
- `posix/windows.h`: ours. The bridge is written for Windows; this header gives it the few calls it uses on top of
  POSIX, so the bridge itself needs no change.

The engine (`librenhdrum.dylib`) is not stored here. `python3 recomp/renhdrum_mac.py` builds it from source with Rust
and puts it next to the game. Without it the game uses its own two-motor rumble, as before.
