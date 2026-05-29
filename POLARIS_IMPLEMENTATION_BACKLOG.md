# Polaris Moonlight-Switch implementation backlog

## Current executable slice

1. Add selectable controller emulation: Xbox/XInput for compatibility and Nintendo/Switch for emulator-focused Polaris sessions.
2. Advertise controller arrival type and capabilities from the selected mode.
3. Enable trigger-rumble callbacks and map regular plus trigger rumble into Switch HD-rumble low/high frequency bands.
4. Rebuild the NRO and refresh `dist/switch/Moonlight-Switch` after verification.

## Later hyperplan waves

- Library image normalization for non-PNG Polaris artwork.
- Polaris metadata enrichment for categories/profile hints.
- H.264 vs HEVC hardware benchmark instrumentation.
- Gyro opt-in and controller index validation.
- Low-latency audio/frame experiments behind profile gates.
