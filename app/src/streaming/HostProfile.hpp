#pragma once
// Per-host streaming profile metadata.
//
// This is a *client-side* hint attached to a saved Host. It does NOT depend on
// the Polaris server: generic Moonlight/Sunshine/GFE hosts can leave the
// profile at `Default` and stream behavior is unchanged.
//
// When set, the profile feeds `apply_host_profile()` at session start, layering
// a small number of stream-config overrides (codec preference, bitrate cap,
// frame queue depth, HDR allowance) over the global `Settings`. The persisted
// user settings are NEVER mutated by the profile — the profile only adjusts
// the LiStartConnection STREAM_CONFIGURATION values for that one session.
//
// New profiles can be added without breaking serialized settings.json files:
// unknown integer values round-trip back to `Default`.

#include <cstdint>
#include <string>

#include "Limelight.h"

enum class HostProfile : int {
    Default = 0,        // Use global settings as-is.
    Compatibility = 1,  // Maximum interop: H.264, no HDR, modest bitrate, deeper queue.
    VisualNovel = 2,    // Polaris Visual Novel host: SDR, moderate bitrate, larger queue,
                        // tolerates higher latency for crisper still frames.
    LowLatency = 3,     // Smallest decode queue, H.264 preferred, no HDR.
                        // Use when input-to-photon latency matters more than fidelity.
};

inline bool host_profile_is_known(int value) {
    return value == static_cast<int>(HostProfile::Default) ||
           value == static_cast<int>(HostProfile::Compatibility) ||
           value == static_cast<int>(HostProfile::VisualNovel) ||
           value == static_cast<int>(HostProfile::LowLatency);
}

inline HostProfile host_profile_from_int(int value) {
    return host_profile_is_known(value) ? static_cast<HostProfile>(value) : HostProfile::Default;
}

std::string getHostProfileName(HostProfile profile);

// Soft detector: returns true when the GFE/Sunshine `gfeVersion` string looks
// like a Polaris host. Pure UI hint — no behaviour is gated on this returning
// true, and generic hosts simply get `false`.
bool host_looks_like_polaris(const std::string& gfeVersion, const std::string& hostname);

// Safe default for newly discovered hosts. Only Visual Novel Polaris hosts
// get a non-default profile automatically; latency/codec-sensitive
// profiles remain explicit user choices until tested on Switch hardware.
HostProfile suggest_host_profile(const std::string& gfeVersion, const std::string& hostname);

// Applied overrides for a session. Each field is "optional" in the sense that
// when the host profile leaves a knob untouched the layer falls back to global
// Settings.
struct HostProfileOverrides {
    bool override_video_format = false;
    int video_format = 0;           // e.g. VIDEO_FORMAT_H264 from Limelight.h

    bool override_bitrate_cap = false;
    int max_bitrate_kbps = 0;       // upper cap; effective = min(user bitrate, cap)

    bool override_frame_queue_size = false;
    int frame_queue_size = 0;       // 1..N; used only when present

    bool disable_hdr = false;       // when true, profile forbids requesting HDR

    bool force_stereo_audio = false;
};

// Resolve a profile to its concrete overrides. Pure function — no Settings I/O.
HostProfileOverrides resolve_host_profile_overrides(HostProfile profile);

// Mutate a `STREAM_CONFIGURATION` in place to apply the profile overrides.
// `user_bitrate_kbps` is the user-configured bitrate already applied to `config`.
// The function may lower bitrate, swap video format, or shrink decode queue,
// but it never undoes a stricter user choice (e.g. it won't raise bitrate or
// enlarge a queue the user already shrank).
void apply_host_profile_to_stream_config(
    HostProfile profile,
    PSTREAM_CONFIGURATION config,
    int user_bitrate_kbps,
    int user_frame_queue_size,
    bool user_requested_hdr);

// Session-active host profile.
//
// MoonlightSession::start() sets this to the profile of the host being
// connected to (Default for generic hosts); session teardown resets it to
// Default. Decoder/queue code can call `effective_frame_queue_size_for_profile`
// to get the runtime queue depth without needing to know about the active
// Host object. Thread-safe via std::atomic.
void set_active_host_profile(HostProfile profile);
HostProfile active_host_profile();

// Returns the effective frame queue size for the active session, layering the
// active host profile's `frame_queue_size` override on top of the supplied
// global setting. If no profile override applies (Default profile, or profile
// doesn't set the override), returns `global_queue_size` unchanged so generic
// hosts behave exactly as before this code existed.
int effective_frame_queue_size_for_profile(int global_queue_size);

