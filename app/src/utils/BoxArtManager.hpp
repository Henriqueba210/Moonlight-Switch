#pragma once
#include "Singleton.hpp"
#include <cstddef>
#include <map>
#include <string>

struct NVGcontext;
struct Data;

class BoxArtManager : public Singleton<BoxArtManager> {
  public:
    bool has_boxart(int app_id);

    void set_data(Data data, int app_id);
    static std::string get_texture_path(int app_id);
    void make_texture_from_boxart(NVGcontext* ctx, int app_id);
    int texture_id(int app_id);

  private:
    std::map<int, bool> m_has_boxart;
    std::map<int, int> m_texture_handle;
    // Decode `bytes` (any stb_image-supported format: PNG/JPEG/BMP/GIF/TGA/
    // PSD/PIC/PNM/HDR), resize to the cell's fit box (~300x400), and write
    // the result as a Switch-loadable PNG at `path`. Returns false on any
    // failure; callers must remove the cache file on false so the next
    // refresh can retry cleanly. NOT thread-safe — call under m_mutex.
    static bool normalize_and_cache(const unsigned char* bytes,
                                    size_t size,
                                    const std::string& path);
};
