#include "Format.hpp"
#include <Geode/utils/base64.hpp>
#include <cctype>
#include <cstdlib>
#include <optional>

using namespace geode::prelude;

namespace bridge {
    static std::string_view skipLeadingWhitespace(std::string_view s) {
        if (s.starts_with("\xEF\xBB\xBF")) s.remove_prefix(3); // UTF-8 BOM
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
        return s;
    }

    Format detect(std::string_view data, std::string_view extension) {
        auto start = skipLeadingWhitespace(data);
        auto head = start.substr(0, 300);
        if (head.find("<plist") != std::string_view::npos) return Format::Gmd;
        if (start.starts_with("<d>") || (start.starts_with("<?xml") && head.find("<d>") != std::string_view::npos)) {
            return Format::Gmd19;
        }
        if (start.starts_with("<?xml")) return Format::Gmd;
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

    // ---- 1.9 -> 2.2 ----

    // Strict check: Geode's decoder skips whitespace, so plain text could pass as base64
    static bool looksLikeBase64(std::string_view s) {
        if (s.empty() || s.size() % 4 != 0) return false;
        size_t pad = 0;
        for (char c : s) {
            if (c == '=') { pad++; continue; }
            if (pad) return false;
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '/' && c != '-' && c != '_') return false;
        }
        return pad <= 2;
    }

    static bool isReadableText(std::string_view s) {
        size_t i = 0;
        while (i < s.size()) {
            auto c = static_cast<unsigned char>(s[i]);
            if (c < 0x80) {
                if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') return false;
                i++;
                continue;
            }
            size_t len = (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xe ? 3 : (c >> 3) == 0x1e ? 4 : 0;
            if (len == 0 || i + len > s.size()) return false;
            for (size_t j = 1; j < len; j++) {
                if ((static_cast<unsigned char>(s[i + j]) & 0xc0) != 0x80) return false;
            }
            i += len;
        }
        return true;
    }

    static std::optional<std::string> textFromBase64(std::string_view s) {
        std::string url(s);
        for (auto& c : url) {
            if (c == '+') c = '-';
            else if (c == '/') c = '_';
        }
        auto res = base64::decodeString(url, base64::Base64Variant::Url);
        if (!res) return std::nullopt;
        auto text = std::move(res).unwrap();
        if (!isReadableText(text)) return std::nullopt;
        return text;
    }

    // 2.2 stores the description base64-encoded once; 1.9 exports can have it encoded
    // twice or as plain text, so bring it to one encoding
    static std::string fixDescription(std::string const& value) {
        if (looksLikeBase64(value)) {
            auto once = textFromBase64(value);
            if (once && looksLikeBase64(*once) && textFromBase64(*once)) return *once; // encoded twice
            return value;                                                          // already right
        }
        return base64::encode(value, base64::Base64Variant::UrlWithPad);           // plain text
    }

    // Finds the <s> value of a key, as [start, end) offsets into the string
    static std::optional<std::pair<size_t, size_t>> findStringValue(std::string const& xml, std::string_view key) {
        auto tag = fmt::format("<k>{}</k><s>", key);
        auto pos = xml.find(tag);
        if (pos == std::string::npos) return std::nullopt;
        auto start = pos + tag.size();
        auto end = xml.find("</s>", start);
        if (end == std::string::npos) return std::nullopt;
        return std::make_pair(start, end);
    }

    static Result<std::string> upgrade19(std::string_view data) {
        auto view = skipLeadingWhitespace(data);
        if (view.starts_with("<?xml")) {
            auto close = view.find("?>");
            if (close == std::string_view::npos) return Err("Not a 1.9 level file");
            view = skipLeadingWhitespace(view.substr(close + 2));
        }
        while (!view.empty() && std::isspace(static_cast<unsigned char>(view.back()))) view.remove_suffix(1);
        if (!view.starts_with("<d>") || !view.ends_with("</d>")) {
            return Err("Not a 1.9 level file");
        }
        std::string xml(view);

        // the level string is followed by a null byte and junk in 1.9 exports; cut it off there
        if (auto k4 = findStringValue(xml, "k4")) {
            auto nul = xml.find('\0', k4->first);
            if (nul != std::string::npos && nul < k4->second) {
                xml.erase(nul, k4->second - nul);
            }
        }
        std::erase(xml, '\0');

        if (auto k3 = findStringValue(xml, "k3")) {
            auto fixed = fixDescription(xml.substr(k3->first, k3->second - k3->first));
            xml.replace(k3->first, k3->second - k3->first, fixed);
        }

        // swap the bare <d> root for the 2.2 plist wrapper
        return Ok(
            "<?xml version=\"1.0\"?><plist version=\"1.0\" gjver=\"2.0\"><dict>"
            + xml.substr(3, xml.size() - 7)
            + "</dict></plist>"
        );
    }

    Result<std::string> toPlist(std::string_view data, Format format) {
        std::string plist;
        switch (format) {
            case Format::Gmd: {
                plist = std::string(data);
            } break;

            case Format::Gmd19: {
                GEODE_UNWRAP_INTO(plist, upgrade19(data));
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
            case Format::Gmd19: return ".gmd (1.9)";
            case Format::Gdlvl: return ".gdlvl";
            case Format::Lvl:   return ".lvl";
            default:            return "unknown";
        }
    }
}
