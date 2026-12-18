#pragma once

#include "Compat.hpp"

namespace bridge {
    // Circle button with the mod's icon (src/icon.png, packaged as a sprite through
    // "resources" in each mod.json). Falls back to a text label if the sprite is missing,
    // so a packaging mistake can't crash the game.
    inline geode::CircleButtonSprite* makeIconButton(
        char const* fallbackText, geode::CircleBaseColor color, geode::CircleBaseSize size
    ) {
        using namespace geode::prelude;
        if (auto sprite = CircleButtonSprite::createWithSprite("icon.png"_spr, 1.f, color, size)) {
            return sprite;
        }
        return CircleButtonSprite::create(CCLabelBMFont::create(fallbackText, "bigFont.fnt"), color, size);
    }
}
