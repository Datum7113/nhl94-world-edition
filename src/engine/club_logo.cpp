#include "nhl94_world/club_logo.hpp"

#include "miniz.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace nhl94_world {
namespace {

std::string upper_ascii(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return text;
}

std::string lower_ascii(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return text;
}

std::uint32_t read_be32(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

int paeth(int a, int b, int c) {
    const int p = a + b - c;
    const int pa = p > a ? p - a : a - p;
    const int pb = p > b ? p - b : b - p;
    const int pc = p > c ? p - c : c - p;
    if (pa <= pb && pa <= pc) {
        return a;
    }
    if (pb <= pc) {
        return b;
    }
    return c;
}

bool read_file(const std::string& path, std::vector<std::uint8_t>& out) {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        return false;
    }
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    const long size = std::ftell(file);
    if (size < 0) {
        std::fclose(file);
        return false;
    }
    std::rewind(file);
    out.resize(static_cast<std::size_t>(size));
    const std::size_t got = out.empty() ? 0 : std::fread(out.data(), 1, out.size(), file);
    std::fclose(file);
    return got == out.size();
}

}  // namespace

ClubBadge club_badge(const Team& team) {
    ClubBadge badge;
    badge.fill = team.home_color;
    badge.border = team.has_accent_color ? team.accent_color : team.away_color;
    badge.abbrev = upper_ascii(team.abbrev);
    return badge;
}

std::string club_logo_path(const std::string& league_dir, const std::string& league_id,
                           const std::string& abbrev) {
    std::string root = league_dir;
    while (!root.empty() && (root.back() == '/' || root.back() == '\\')) {
        root.pop_back();
    }
    const std::string suffix = "/leagues";
    if (root.size() >= suffix.size() &&
        root.compare(root.size() - suffix.size(), suffix.size(), suffix) == 0) {
        root.resize(root.size() - suffix.size());
    } else {
        root += "/..";
    }
    return root + "/logos/" + lower_ascii(league_id) + "/" + upper_ascii(abbrev) + ".png";
}

bool load_club_logo_png(const std::string& path, ClubLogoImage& out, std::string& error) {
    out = ClubLogoImage{};
    std::vector<std::uint8_t> file;
    if (!read_file(path, file)) {
        error = "logo file is missing";
        return false;
    }
    static const std::uint8_t kSig[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    if (file.size() < 8 || std::memcmp(file.data(), kSig, 8) != 0) {
        error = path + " is not a PNG";
        return false;
    }

    int width = 0;
    int height = 0;
    int depth = 0;
    int color = 0;
    int interlace = 0;
    std::vector<std::uint8_t> idat;
    std::vector<std::uint8_t> palette;
    std::vector<std::uint8_t> trns;
    std::size_t pos = 8;
    bool saw_hdr = false;
    while (pos + 12 <= file.size()) {
        const std::uint32_t len = read_be32(file.data() + pos);
        if (pos + 12 + len > file.size()) {
            error = path + " has a truncated PNG chunk";
            return false;
        }
        const char* tag = reinterpret_cast<const char*>(file.data() + pos + 4);
        const std::uint8_t* data = file.data() + pos + 8;
        if (std::memcmp(tag, "IHDR", 4) == 0 && len >= 13) {
            width = static_cast<int>(read_be32(data));
            height = static_cast<int>(read_be32(data + 4));
            depth = data[8];
            color = data[9];
            interlace = data[12];
            saw_hdr = true;
        } else if (std::memcmp(tag, "PLTE", 4) == 0) {
            palette.assign(data, data + len);
        } else if (std::memcmp(tag, "tRNS", 4) == 0) {
            trns.assign(data, data + len);
        } else if (std::memcmp(tag, "IDAT", 4) == 0) {
            idat.insert(idat.end(), data, data + len);
        } else if (std::memcmp(tag, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + len;
    }
    if (!saw_hdr || width <= 0 || height <= 0 || width > 1024 || height > 1024) {
        error = path + " has an unsupported PNG size";
        return false;
    }
    if (depth != 8 || interlace != 0 || (color != 2 && color != 3 && color != 6)) {
        error = path + " must be a non-interlaced 8-bit RGB, RGBA, or indexed PNG";
        return false;
    }
    if (color == 3 && palette.size() < 3) {
        error = path + " is missing a PNG palette";
        return false;
    }

    std::size_t raw_len = 0;
    void* raw_ptr = tinfl_decompress_mem_to_heap(idat.data(), idat.size(), &raw_len,
                                                 TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (!raw_ptr) {
        error = path + " PNG pixels could not be decompressed";
        return false;
    }
    std::vector<std::uint8_t> raw(static_cast<std::uint8_t*>(raw_ptr),
                                  static_cast<std::uint8_t*>(raw_ptr) + raw_len);
    mz_free(raw_ptr);

    const int channels = color == 2 ? 3 : (color == 6 ? 4 : 1);
    const int stride = width * channels;
    if (raw.size() < static_cast<std::size_t>((stride + 1) * height)) {
        error = path + " PNG pixel data is short";
        return false;
    }

    std::vector<std::uint8_t> recon(static_cast<std::size_t>(stride * height));
    for (int y = 0; y < height; ++y) {
        const std::uint8_t* src = raw.data() + static_cast<std::size_t>(y * (stride + 1));
        const int filter = src[0];
        std::uint8_t* dst = recon.data() + static_cast<std::size_t>(y * stride);
        const std::uint8_t* prev = y == 0 ? nullptr : dst - stride;
        for (int i = 0; i < stride; ++i) {
            const int x = src[1 + i];
            const int a = i >= channels ? dst[i - channels] : 0;
            const int b = prev ? prev[i] : 0;
            const int c = (prev && i >= channels) ? prev[i - channels] : 0;
            int value = x;
            if (filter == 1) {
                value = x + a;
            } else if (filter == 2) {
                value = x + b;
            } else if (filter == 3) {
                value = x + (a + b) / 2;
            } else if (filter == 4) {
                value = x + paeth(a, b, c);
            } else if (filter != 0) {
                error = path + " uses an unknown PNG filter";
                return false;
            }
            dst[i] = static_cast<std::uint8_t>(value & 255);
        }
    }

    out.width = width;
    out.height = height;
    out.rgba.resize(static_cast<std::size_t>(width * height * 4));
    for (int i = 0; i < width * height; ++i) {
        std::uint8_t r = 0;
        std::uint8_t g = 0;
        std::uint8_t b = 0;
        std::uint8_t a = 255;
        if (color == 2) {
            r = recon[static_cast<std::size_t>(i * 3)];
            g = recon[static_cast<std::size_t>(i * 3 + 1)];
            b = recon[static_cast<std::size_t>(i * 3 + 2)];
        } else if (color == 6) {
            r = recon[static_cast<std::size_t>(i * 4)];
            g = recon[static_cast<std::size_t>(i * 4 + 1)];
            b = recon[static_cast<std::size_t>(i * 4 + 2)];
            a = recon[static_cast<std::size_t>(i * 4 + 3)];
        } else {
            const int index = recon[static_cast<std::size_t>(i)];
            if (static_cast<std::size_t>(index * 3 + 2) >= palette.size()) {
                error = path + " PNG palette index is out of range";
                return false;
            }
            r = palette[static_cast<std::size_t>(index * 3)];
            g = palette[static_cast<std::size_t>(index * 3 + 1)];
            b = palette[static_cast<std::size_t>(index * 3 + 2)];
            if (static_cast<std::size_t>(index) < trns.size()) {
                a = trns[static_cast<std::size_t>(index)];
            }
        }
        out.rgba[static_cast<std::size_t>(i * 4)] = r;
        out.rgba[static_cast<std::size_t>(i * 4 + 1)] = g;
        out.rgba[static_cast<std::size_t>(i * 4 + 2)] = b;
        out.rgba[static_cast<std::size_t>(i * 4 + 3)] = a;
    }
    error.clear();
    return true;
}

}  // namespace nhl94_world
