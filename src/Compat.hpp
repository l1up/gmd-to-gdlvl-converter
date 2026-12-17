#pragma once

// Smooths over the differences between Geode v5 (GD 2.2081) and Geode v6 (GD 2.2091).

#include <Geode/Geode.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include <string>
#include <string_view>

#if GEODE_COMP_GD_VERSION >= 22091
    #define BRIDGE_GD_2091 1
#else
    #define BRIDGE_GD_2091 0
#endif

namespace bridge {
    // The extension this game version uses natively, and the one we add support for.
#if BRIDGE_GD_2091
    inline constexpr std::string_view NATIVE_EXT  = "gdlvl";
    inline constexpr std::string_view FOREIGN_EXT = "gmd";
#else
    inline constexpr std::string_view NATIVE_EXT  = "gmd";
    inline constexpr std::string_view FOREIGN_EXT = "gdlvl";
#endif

    // Path type returned by Geode's file pickers
#if BRIDGE_GD_2091
    using Path = asp::fs::Path;

    inline std::string pathToString(Path const& p) { return p.string(); }
    inline Path pathFromString(std::string const& s) { return Path(s); }
    // lowercase extension without the dot
    inline std::string extensionOf(Path const& p) {
        auto ext = p.extension();
        return geode::utils::string::toLower(ext ? std::string(*ext) : std::string());
    }
    inline std::string stemOf(Path const& p) {
        auto s = p.stem();
        return s ? std::string(*s) : std::string("level");
    }
#else
    using Path = std::filesystem::path;

    inline std::string pathToString(Path const& p) { return geode::utils::string::pathToString(p); }
    inline Path pathFromString(std::string const& s) {
        // treat the string as UTF-8 (std::filesystem would use the ANSI codepage on Windows)
        return Path(std::u8string(s.begin(), s.end()));
    }
    inline std::string extensionOf(Path const& p) {
        auto ext = pathToString(p.extension());
        if (!ext.empty() && ext.front() == '.') ext.erase(0, 1);
        return geode::utils::string::toLower(ext);
    }
    inline std::string stemOf(Path const& p) {
        auto s = pathToString(p.stem());
        return s.empty() ? std::string("level") : s;
    }
#endif

    // Make sure a path picked in a save dialog ends with the right extension
    inline Path withExtension(Path const& p, std::string_view ext) {
        if (extensionOf(p) == ext) return p;
        return pathFromString(pathToString(p) + "." + std::string(ext));
    }

    // Turn a level name into something safe to use as a file name
    inline std::string safeFileName(std::string name) {
        for (auto& c : name) {
            if (std::string_view("\\/:*?\"<>|").find(c) != std::string_view::npos || static_cast<unsigned char>(c) < 32) {
                c = '_';
            }
        }
        if (name.empty()) name = "level";
        return name;
    }
}
