#include "BoxArtManager.hpp"
#include "Data.hpp"
#include "Settings.hpp"
#include "nanovg.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <vector>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Warray-bounds"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../../extern/borealis/library/lib/extern/glfw/deps/stb_image_write.h"
#pragma GCC diagnostic pop

std::mutex m_mutex;

namespace {
std::string boxart_path(int app_id) {
    return (std::filesystem::path(Settings::instance().boxart_dir()) /
            (std::to_string(app_id) + ".png"))
            .string();
}

void remove_boxart_file(const std::string& path) {
    std::error_code ec;
    std::filesystem::remove(std::filesystem::path(path), ec);
}

bool looks_like_png(const unsigned char* bytes, size_t size) {
    static const unsigned char kPng[8] = {0x89, 'P',  'N',  'G',
                                          0x0D, 0x0A, 0x1A, 0x0A};
    return size >= 8 && std::memcmp(bytes, kPng, 8) == 0;
}

bool file_looks_like_png(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    unsigned char header[8] = {};
    size_t read = std::fread(header, 1, sizeof(header), f);
    std::fclose(f);
    return looks_like_png(header, read);
}

constexpr int kTargetWidth = 300;
constexpr int kTargetHeight = 400;

void compute_fit_size(int in_w, int in_h, int& out_w, int& out_h) {
    if (in_w <= 0 || in_h <= 0) {
        out_w = kTargetWidth;
        out_h = kTargetHeight;
        return;
    }
    if (float(in_w) / float(in_h) < 0.75f) {
        out_w = kTargetWidth;
        out_h = std::max(1, int(float(in_h) * float(kTargetWidth) / float(in_w)));
    } else {
        out_w = std::max(1, int(float(in_w) * float(kTargetHeight) / float(in_h)));
        out_h = kTargetHeight;
    }
}

std::vector<unsigned char> resize_rgba_bilinear(
    const unsigned char* in_pixels, int in_w, int in_h,
    int out_w, int out_h) {
    constexpr int channels = 4;
    std::vector<unsigned char> output(size_t(out_w) * size_t(out_h) * channels);

    for (int y = 0; y < out_h; ++y) {
        const double src_y = ((double(y) + 0.5) * double(in_h) / double(out_h)) - 0.5;
        const double cy = std::clamp(src_y, 0.0, double(in_h - 1));
        const int y0 = int(std::floor(cy));
        const int y1 = std::min(y0 + 1, in_h - 1);
        const double fy = cy - double(y0);

        for (int x = 0; x < out_w; ++x) {
            const double src_x = ((double(x) + 0.5) * double(in_w) / double(out_w)) - 0.5;
            const double cx = std::clamp(src_x, 0.0, double(in_w - 1));
            const int x0 = int(std::floor(cx));
            const int x1 = std::min(x0 + 1, in_w - 1);
            const double fx = cx - double(x0);

            const size_t off00 = (size_t(y0) * in_w + x0) * channels;
            const size_t off10 = (size_t(y0) * in_w + x1) * channels;
            const size_t off01 = (size_t(y1) * in_w + x0) * channels;
            const size_t off11 = (size_t(y1) * in_w + x1) * channels;
            const size_t dst = (size_t(y) * out_w + x) * channels;

            for (int c = 0; c < channels; ++c) {
                const double t = in_pixels[off00 + c] * (1.0 - fx) + in_pixels[off10 + c] * fx;
                const double b = in_pixels[off01 + c] * (1.0 - fx) + in_pixels[off11 + c] * fx;
                output[dst + c] = static_cast<unsigned char>(
                    std::clamp(t * (1.0 - fy) + b * fy, 0.0, 255.0));
            }
        }
    }
    return output;
}

void append_to_vector(void* context, void* data, int size) {
    auto* buf = static_cast<std::vector<unsigned char>*>(context);
    const auto offset = buf->size();
    buf->resize(offset + size_t(size));
    std::memcpy(buf->data() + offset, data, size_t(size));
}
}

bool BoxArtManager::has_boxart(int app_id) {
    if (m_has_boxart.count(app_id)) {
        return m_has_boxart[app_id];
    }

    std::string path = boxart_path(app_id);
    std::error_code ec;
    if (!std::filesystem::exists(std::filesystem::path(path), ec) || ec) {
        m_has_boxart[app_id] = false;
        return false;
    }

    if (!file_looks_like_png(path)) {
        remove_boxart_file(path);
        m_has_boxart[app_id] = false;
        return false;
    }

    m_has_boxart[app_id] = true;
    return true;
}

void BoxArtManager::set_data(Data data, int app_id) {
    std::lock_guard<std::mutex> guard(m_mutex);

    std::string path = boxart_path(app_id);

    if (data.is_empty()) {
        remove_boxart_file(path);
        m_has_boxart[app_id] = false;
        return;
    }

    if (!normalize_and_cache(data.bytes(), data.size(), path)) {
        remove_boxart_file(path);
        m_has_boxart[app_id] = false;
        return;
    }

    m_has_boxart[app_id] = true;
}

bool BoxArtManager::normalize_and_cache(const unsigned char* bytes,
                                        size_t size,
                                        const std::string& path) {
    if (bytes == nullptr || size == 0) {
        return false;
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* decoded = stbi_load_from_memory(
        bytes, static_cast<int>(size), &width, &height, &channels, 4);
    if (decoded == nullptr || width <= 0 || height <= 0) {
        if (decoded) stbi_image_free(decoded);
        return false;
    }

    int target_w = 0;
    int target_h = 0;
    compute_fit_size(width, height, target_w, target_h);

    std::vector<unsigned char> rgba;
    if (target_w == width && target_h == height) {
        rgba.assign(decoded, decoded + size_t(width) * size_t(height) * 4);
    } else {
        rgba = resize_rgba_bilinear(decoded, width, height, target_w, target_h);
    }
    stbi_image_free(decoded);

    std::vector<unsigned char> png_bytes;
    png_bytes.reserve(size_t(target_w) * size_t(target_h));
    if (stbi_write_png_to_func(append_to_vector, &png_bytes,
                               target_w, target_h, 4, rgba.data(),
                               target_w * 4) == 0) {
        return false;
    }
    if (png_bytes.empty() || !looks_like_png(png_bytes.data(), png_bytes.size())) {
        return false;
    }

    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        return false;
    }
    const size_t written = std::fwrite(png_bytes.data(), 1, png_bytes.size(), f);
    std::fclose(f);
    return written == png_bytes.size();
}

std::string BoxArtManager::get_texture_path(int app_id) {
    return boxart_path(app_id);
}

void BoxArtManager::make_texture_from_boxart(NVGcontext* ctx, int app_id) {
    std::lock_guard<std::mutex> guard(m_mutex);

    std::string path = boxart_path(app_id);
    Data data = Data::read_from_file(path);

    if (data.is_empty() || !looks_like_png(data.bytes(), data.size())) {
        remove_boxart_file(path);
        m_has_boxart[app_id] = false;
        return;
    }

    int handle = nvgCreateImageMem(ctx, 0, data.bytes(), (int)data.size());

    if (handle > 0) {
        m_texture_handle[app_id] = handle;
        m_has_boxart[app_id] = true;
    } else {
        remove_boxart_file(path);
        m_has_boxart[app_id] = false;
    }
}

int BoxArtManager::texture_id(int app_id) {
    if (m_texture_handle.count(app_id)) {
        return m_texture_handle[app_id];
    }
    return -1;
}
