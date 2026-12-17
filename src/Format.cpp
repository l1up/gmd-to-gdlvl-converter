#include "Format.hpp"
#include <Geode/utils/base64.hpp>
#include <cctype>
#include <cstdlib>

using namespace geode::prelude;

namespace bridge {
    static std::string_view skipLeadingWhitespace(std::string_view s) {
        if (s.starts_with("\xEF\xBB\xBF")) s.remove_prefix(3); // UTF-8 BOM
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
        return s;
    }

    Format detect(std::string_view data, std::string_view extension) {
        auto start = skipLeadingWhitespace(data);
        if (start.starts_with("<?xml") || start.starts_with("<plist")) return Format::Gmd;
        if (start.starts_with("H4sI")) return Format::Gdlvl; // base64 of the gzip magic bytes
        if (data.size() >= 2 && static_cast<unsigned char>(data[0]) == 0x1f && static_cast<unsigned char>(data[1]) == 0x8b) {
            return Format::Lvl;
        }

        if (extension == "gmd") return Format::Gmd;
        if (extension == "gdlvl") return Format::Gdlvl;
        if (extension == "lvl") return Format::Lvl;
        return Format::Unknown;
    }

    static Result<std::string> inflate(unsigned char const* data, size_t size) {
        unsigned char* out = nullptr;
        auto count = ZipUtils::ccInflateMemory(
            const_cast<unsigned char*>(data), static_cast<unsigned int>(size), &out
        );
        if (count <= 0 || !out) {
            if (out) std::free(out);
            return Err("Couldn't decompress the level data");
        }
        std::string result(reinterpret_cast<char const*>(out), static_cast<size_t>(count));
        std::free(out);
        return Ok(std::move(result));
    }

    Result<std::string> toPlist(std::string_view data, Format format) {
        std::string plist;
        switch (format) {
            case Format::Gmd: {
                plist = std::string(data);
            } break;

            case Format::Gdlvl: {
                std::string clean;
                clean.reserve(data.size());
                for (char c : data) {
                    if (!std::isspace(static_cast<unsigned char>(c))) clean.push_back(c);
                }
                auto bytes = base64::decode(clean, base64::Base64Variant::Url);
                if (!bytes) {
                    return Err("The .gdlvl file isn't valid base64");
                }
                auto vec = std::move(bytes).unwrap();
                GEODE_UNWRAP_INTO(plist, inflate(vec.data(), vec.size()));
            } break;

            case Format::Lvl: {
                GEODE_UNWRAP_INTO(plist, inflate(reinterpret_cast<unsigned char const*>(data.data()), data.size()));
            } break;

            default: return Err("This isn't a .gmd or .gdlvl level file");
        }

        if (plist.find("<plist") == std::string::npos) {
            return Err("The file doesn't contain level data");
        }
        return Ok(std::move(plist));
    }

    std::string plistToGdlvl(std::string const& plist) {
        // Same gzip + URL-safe base64 that GD uses for level strings.
        // Geode v6 (2.2091) added a compression level argument; -1 is zlib's default.
#if BRIDGE_GD_2091
        return ZipUtils::compressString(plist, false, -1, 0);
#else
        return std::string(ZipUtils::compressString(gd::string(plist), false, 0));
#endif
    }

    char const* formatName(Format format) {
        switch (format) {
            case Format::Gmd:   return ".gmd";
            case Format::Gdlvl: return ".gdlvl";
            case Format::Lvl:   return ".lvl";
            default:            return "unknown";
        }
    }
}
