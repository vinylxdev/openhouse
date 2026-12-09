# Per-device motion smoothing

Devices > select a controller or tracker > Motion smoothing (0–150 ms). Zero is off.
Changes apply immediately and persist per serial in `~/.config/lh/settings.json`:

```json
{"deviceMotionSmoothingMs": {"LHR-BODY-TRACKER": 25}}
```

This filters continuous motion, separately from the existing Output position/rotation
settings that glide optical corrections. It runs in `DeviceTracker`, so Monado/WiVRn
and SteamVR use the same implementation. The overlay can be used as a desktop window.
The Session API takes seconds; telemetry and the settings file use milliseconds.
Hand edits to the settings file are loaded when the session starts; overlay changes are live.
Headsets are excluded. A generic tracker used for continuous headset calibration
should remain at zero: delaying it changes its relationship to the headset.

The output filter adapts the 1€ speed-based low-pass approach
(Casiez, Roussel, Vogel, CHI 2012, https://gery.casiez.net/1euro/).
Vector norms make the cutoff independent of the room's axes; rotations use shortest-arc
quaternion interpolation. Higher speed raises the cutoff to reduce movement lag.
It keeps constant state per device, with no history window or heap allocation.
It filters prediction velocities and suppresses acceleration prediction while active.
Invalid/coasting/held poses reset the filter. Gaps of 250 ms, clock resets, and large
pose jumps seed a fresh history. `LH_STOCK_FILTER` bypasses it.

The slider specifies the low-speed time constant, not a fixed delay. Smoothing trades
some responsiveness for stability. Synthetic noise, motion and reset tests are in
`tests/runtime/test_motion_smoother.cpp`; settings/lifecycle tests are beside them.
Real-device comfort and preferred strength still need an in-headset comparison.
