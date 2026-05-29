#include "HostProfile.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <string>

namespace {

std::atomic<int> g_active_profile{static_cast<int>(HostProfile::Default)};

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool contains_ci(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return false;
    return to_lower(haystack).find(to_lower(needle)) != std::string::npos;
}

}  // namespace

std::string getHostProfileName(HostProfile profile) {
    switch (profile) {
        case HostProfile::Compatibility:
            return "Compatibility";
        case HostProfile::VisualNovel:
            return "Polaris Visual Novel";
        case HostProfile::LowLatency:
            return "Low Latency";
        case HostProfile::Default:
        default:
            return "Default";
    }
}

bool host_looks_like_polaris(const std::string& gfeVersion, const std::string& hostname) {
    // Polaris advertises itself via its `GfeVersion` server-info string. We
    // also accept the legacy "Polaris Visual Novels" hostname pattern that
    // Henrique's setup uses. Either match is enough to flag the host as a
    // Polaris hint — but no client behaviour changes based on this flag, so a
    // false positive on a renamed GFE/Sunshine host is harmless.
    if (contains_ci(gfeVersion, "polaris")) {
        return true;
    }
    if (contains_ci(hostname, "polaris")) {
        return true;
    }
    return false;
}

HostProfile suggest_host_profile(const std::string& gfeVersion, const std::string& hostname) {
    if (!host_looks_like_polaris(gfeVersion, hostname)) {
        return HostProfile::Default;
    }
    if (contains_ci(hostname, "visual") || contains_ci(hostname, "novel")) {
        return HostProfile::VisualNovel;
    }
    return HostProfile::Default;
}

HostProfileOverrides resolve_host_profile_overrides(HostProfile profile) {
    HostProfileOverrides o;
    switch (profile) {
        case HostProfile::Compatibility:
            // Force the most broadly compatible video format and a conservative
            // queue. Cap bitrate at 15 Mbps to play nicely with flaky LAN.
            o.override_video_format = true;
            o.video_format = VIDEO_FORMAT_H264;
            o.override_bitrate_cap = true;
            o.max_bitrate_kbps = 15000;
            o.override_frame_queue_size = true;
            o.frame_queue_size = 3;
            o.disable_hdr = true;
            break;

        case HostProfile::VisualNovel:
            // Visual novels are mostly static frames; deeper queue smooths
            // delivery without hurting perceived latency. Cap bitrate around
            // 12 Mbps and disallow HDR — VN content rarely benefits and HDR
            // requests against an SDR host cost a renegotiation.
            o.override_bitrate_cap = true;
            o.max_bitrate_kbps = 12000;
            o.override_frame_queue_size = true;
            o.frame_queue_size = 4;
            o.disable_hdr = true;
            o.force_stereo_audio = true;
            break;

        case HostProfile::LowLatency:
            // Smallest possible decode queue, prefer H.264 because it tends to
            // have the lowest decode-to-present cost on the Switch decoder
            // path, and never request HDR (forces an extra renegotiation).
            o.override_video_format = true;
            o.video_format = VIDEO_FORMAT_H264;
            o.override_frame_queue_size = true;
            o.frame_queue_size = 1;
            o.disable_hdr = true;
            break;

        case HostProfile::Default:
        default:
            // All defaults stay false — global Settings drive the session.
            break;
    }
    return o;
}

void apply_host_profile_to_stream_config(
    HostProfile profile,
    PSTREAM_CONFIGURATION config,
    int user_bitrate_kbps,
    int user_frame_queue_size,
    bool user_requested_hdr) {
    if (config == nullptr) return;
    const auto o = resolve_host_profile_overrides(profile);

    if (o.override_video_format) {
        // Stomp the format. The caller is responsible for setting any
        // HDR/Main10 bit only if the profile permits it (we strip HDR below).
        config->supportedVideoFormats = o.video_format;
    }

    if (o.disable_hdr) {
        // Strip the Main10/HDR bits regardless of what the user requested.
        config->supportedVideoFormats &= ~(VIDEO_FORMAT_H265_MAIN10);
#ifdef VIDEO_FORMAT_AV1_MAIN10
        config->supportedVideoFormats &= ~(VIDEO_FORMAT_AV1_MAIN10);
#endif
        (void)user_requested_hdr;  // intentionally ignored when profile forbids
    }

    if (o.override_bitrate_cap && o.max_bitrate_kbps > 0) {
        // Only lower; if the user already chose something more conservative,
        // keep their value.
        int effective = user_bitrate_kbps > 0 ? user_bitrate_kbps : config->bitrate;
        if (effective > o.max_bitrate_kbps) {
            config->bitrate = o.max_bitrate_kbps;
        } else {
            config->bitrate = effective;
        }
    }

    // Frame queue size is not part of STREAM_CONFIGURATION in moonlight-common-c
    // — it lives in AVFrameHolder. The session wrapper picks the runtime queue
    // size by querying `effective_frame_queue_size_for_profile()` below; this
    // function leaves `config` untouched for that knob, but we still document
    // intent here so the override stays in one place.
    (void)user_frame_queue_size;
    (void)o.override_frame_queue_size;
    (void)o.frame_queue_size;
    (void)o.force_stereo_audio;
}

void set_active_host_profile(HostProfile profile) {
    g_active_profile.store(static_cast<int>(profile), std::memory_order_relaxed);
}

HostProfile active_host_profile() {
    return host_profile_from_int(g_active_profile.load(std::memory_order_relaxed));
}

int effective_frame_queue_size_for_profile(int global_queue_size) {
    const auto o = resolve_host_profile_overrides(active_host_profile());
    if (!o.override_frame_queue_size) {
        return global_queue_size;
    }
    const int profile_size = o.frame_queue_size > 0 ? o.frame_queue_size : 1;
    if (global_queue_size <= 0) {
        return profile_size;
    }
    return std::min(global_queue_size, profile_size);
}
