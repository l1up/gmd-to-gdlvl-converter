#include "Compat.hpp"
#include "Format.hpp"
#include <Geode/modify/EditLevelLayer.hpp>

using namespace geode::prelude;
using namespace bridge;

// Adds a button to a created level's page that exports it in the *other* version's format:
//   2.2081 -> .gdlvl (for players on 2.2091)
//   2.2091 -> .gmd   (for players on 2.2081 with GDShare)

static Result<> exportLevel(GJGameLevel* level, Path const& path) {
    // same encoding GDShare uses for .gmd, and that the game uses for .gdlvl
    auto dict = std::make_unique<DS_Dictionary>();
    level->encodeWithCoder(dict.get());
    std::string plist = dict->saveRootSubDictToString();
    if (plist.find("<plist") == std::string::npos) {
        return Err("Couldn't encode the level");
    }

#if BRIDGE_GD_2091
    std::string const& data = plist;                  // .gmd is the plain plist
#else
    std::string data = plistToGdlvl(plist);           // .gdlvl is gzip + base64
#endif

    auto res = file::writeString(path, data);
    if (!res) return Err(fmt::format("Couldn't write the file: {}", res.unwrapErr()));
    return Ok();
}

class $modify(BridgeEditLevelLayer, EditLevelLayer) {
    struct Fields {
        async::TaskHolder<file::PickResult> pick;
    };

    $override
    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;

        if (auto menu = this->getChildByID("level-actions-menu")) {
            auto label = CCLabelBMFont::create(fmt::format(".{}", FOREIGN_EXT).c_str(), "bigFont.fnt");
            auto sprite = CircleButtonSprite::create(label, CircleBaseColor::Cyan, CircleBaseSize::MediumAlt);
            auto button = CCMenuItemSpriteExtra::create(
                sprite, this, menu_selector(BridgeEditLevelLayer::onBridgeExport)
            );
            button->setID("export-foreign-button"_spr);
            menu->addChild(button);
            menu->updateLayout();
        }
        return true;
    }

    void onBridgeExport(CCObject*) {
        auto ext = std::string(FOREIGN_EXT);

        file::FilePickOptions options;
        options.defaultPath = pathFromString(safeFileName(std::string(m_level->m_levelName)) + "." + ext);
        options.filters = {
            { fmt::format("GD level file (.{})", ext), { "*." + ext } },
        };

        m_fields->pick.spawn(
            file::pick(file::PickMode::SaveFile, options),
            [level = Ref<GJGameLevel>(m_level), ext](file::PickResult result) {
                if (!result) {
                    FLAlertLayer::create("Export failed", result.unwrapErr(), "OK")->show();
                    return;
                }
                auto picked = std::move(result).unwrap();
                if (!picked) return; // cancelled

                auto path = withExtension(*picked, ext);
                if (auto res = exportLevel(level.data(), path); !res) {
                    FLAlertLayer::create("Export failed", res.unwrapErr(), "OK")->show();
                    return;
                }
                createQuickPopup(
                    "Exported",
                    fmt::format("Saved <cy>{}</c>", pathToString(path)),
                    "OK", "Open folder",
                    [path](auto, bool openFolder) {
                        if (openFolder) file::openFolder(path);
                    }
                );
            }
        );
    }
};
