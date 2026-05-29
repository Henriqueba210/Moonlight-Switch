# Polaris Moonlight-Switch notes

## Current patch: keep same-IP Polaris hosts separate

Branch: `polaris/host-port-identity`

Goal: allow the Switch client to keep the main Polaris host and the Visual Novel Polaris host as separate entries when they share the same LAN IP but advertise different GameStream base ports.

Local hosts:

- Main: `192.168.8.215:47989`, hostname `Henrique-PC`
- Visual Novel: `192.168.8.215:48089`, hostname `Polaris Visual Novels`

Patch shape:

- Preserve mDNS SRV ports in discovered host addresses, e.g. `192.168.8.215:48089`.
- Match stored hosts by address/port before MAC.
- Treat `00:00:00:00:00:00` as not a useful host identity.
- Emit `--ip=` in forwarder args even when `--host=` is also available, then prefer `--ip=` when launching from args.

## Deferred: trigger rumble / HD rumble

Do not bundle this into the host-separation patch.

Switch has no adaptive triggers, so `rumbleTriggers` is not directly valuable as an adaptive-trigger feature. GameStream currently exposes low/high motor amplitudes and optional trigger magnitudes, not native Switch HD-rumble waveforms. A future session should separately evaluate whether to synthesize Switch HD rumble via libnx/Borealis from those amplitudes, with hardware testing.

## Other promising follow-ups

- Set stream color space/range explicitly in `MoonlightSession::start` to avoid washed-out Polaris streams.
- Hide or gate AV1 on Switch unless the decoder path is implemented.
- Improve high-resolution scroll for stick/mouse input.
- Consider per-host stream profiles after the two-host workflow is stable.

## Local Switch build setup

Build wrapper: `scripts/switch-devkit-build.sh`

- Uses the official `docker.io/devkitpro/devkita64:20260219` image through the local Docker/Podman compatibility layer.
- No sudo/devkitPro host install is required.
- Applies the vendored ENet include-order fix before configuring so `moonlight-common-c/enet` uses its own newer ENet headers instead of `/opt/devkitpro/portlibs/switch/include/enet`.
- Builds the Switch target and explicitly refreshes `build/switch/Moonlight.nro` with `elf2nro`.

Verified artifact:

- Build output: `build/switch/Moonlight.nro`
- SD-card package copy: `dist/switch/Moonlight-Switch/Moonlight.nro`
- SHA-256: `cc3f018566090fdc140f6c883c07b5527dac6f4f1a7ede0087a2cb7f5e41655a`
- NRO header contains `HOMEBREW` / `NRO0`.

## Controller fidelity / lowest-latency follow-up plan

Keep this separate from the host-identity patch unless explicitly testing on Switch hardware.

Priority order:

1. Advertise real Nintendo controller identity and only capabilities the Switch client actually supports.
2. Fix controller arrival/removal to be style/count driven, not button-change driven.
3. Replace the current Borealis/libnx rumble mapping with bounded `HidVibrationValue` synthesis from GameStream low/high amplitudes. Treat GameStream values as amplitudes, not frequencies.
4. Add gyro/accelerometer reporting only when the host requests motion state.
5. Add battery reporting once `hidGetNpadPowerInfoSingle` / split power info is wired.
6. Consider trigger-rumble only as haptic approximation folded into Joy-Con/Pro Controller HD rumble; Switch has no adaptive triggers.
7. For lowest latency, prefer targeted stream/input-path profiling before broad rewrites: decoder queue depth, frame pacing, audio buffering, input send cadence, and any SwitchWave-inspired direct-output path.

## SwitchWave ideas worth borrowing

SwitchWave is useful mostly as a low-latency Switch media/rendering reference, not as a controller/rumble source.

Prioritized candidates:

1. Audio latency tuning: compare SwitchWave audren/audrv usage with `app/src/streaming/audio/AudrenAudioRenderer.cpp`. First experiment should reduce Moonlight-Switch `m_latency` / `BUFFER_COUNT` from the current conservative values and measure underruns.
2. Direct video presentation: borrow the idea of bypassing the UI compositor when the overlay is hidden. In Moonlight-Switch this belongs around `app/src/streaming/video/deko3d/DKVideoRenderer.cpp`, not as an mpv renderer port.
3. Queue-depth latency mode: expose/test `AVFrameHolder` queue size `1` for a lowest-latency profile, with visible drop/underrun stats.
4. Color-space/range correctness: update `MoonlightSession::start()` stream config from renderer capabilities/defaults to avoid washed-out Polaris/Sunshine streams.
5. Controller work should stay libnx/Moonlight-specific: SwitchWave does not provide HD rumble/gyro logic to port. Use `switch_input.cpp` and `InputManager.cpp` instead.

Host/profile guidance for lowest latency on Switch: prefer H.264 or 8-bit HEVC, stereo Opus, minimal frame queueing, and no unnecessary overlay/compositor path while streaming.
