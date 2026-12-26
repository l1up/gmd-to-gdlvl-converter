#pragma once

#include "Compat.hpp"

// The two formats, as found by comparing the same level exported from both versions:
//
//   .gmd   (GDShare, 2.2081)  the level's plist XML, as plain text:
//                             <?xml version="1.0"?><plist version="1.0" gjver="2.0"><dict><k>kCEK</k><i>4</i>...
//   .gdlvl (vanilla, 2.2091)  that same plist, gzipped and URL-safe base64 encoded
//                             (exactly how GD stores level strings, so it starts with "H4sI")
//
// The level objects inside are identical, so converting just adds or removes the wrapper.
//
//   .gmd   (1.9)              a bare <d>...</d> level dictionary with no XML/plist wrapper,
//                             a double-base64 description and junk after the level string.
//                             Only ever converted upwards: imported, never exported.

namespace bridge {
    enum class Format {
        Unknown,
        Gmd,    // plain plist
        Gmd19,  // 1.9 .gmd: bare <d> dictionary
        Gdlvl,  // base64(gzip(plist))
        Lvl,    // gzip(plist), very old GDShare format; supported because it's free
    };

    // Works out the format from the file's contents, falling back to the extension
    Format detect(std::string_view data, std::string_view extension);

    // Returns the level's plist XML, whichever format the data is in
    geode::Result<std::string> toPlist(std::string_view data, Format format);

    // Wraps a plist into the .gdlvl format
    std::string plistToGdlvl(std::string const& plist);

    char const* formatName(Format format);
}
