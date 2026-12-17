#include "Compat.hpp"
#include "Format.hpp"

using namespace geode::prelude;
using namespace bridge;

static file::FilePickOptions importPickOptions() {
    file::FilePickOptions options;
    options.filters = {
        { "GD level files (.gdlvl, .gmd)", { "*.gdlvl", "*.gmd", "*.lvl" } },
    };
    return options;
}

#if BRIDGE_GD_2091
// ---------------------------------------------------------------------------
// 2.2091: the game imports .gdlvl itself. Every file the player picks ends up in
// LocalLevelManager::filesPicked, so any .gmd that arrives there is rewritten as
// a temporary .gdlvl and the game imports that instead.
// ---------------------------------------------------------------------------
#include <Geode/modify/LocalLevelManager.hpp>
#include <asp/fs/fs.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>

static std::string convertForVanilla(std::string const& path, Path const& outDir, size_t index) {
    auto read = file::readString(path);
    if (!read) {
        log::warn("Couldn't read {}: {}", path, read.unwrapErr());
        return path;
    }
    auto data = std::move(read).unwrap();
    auto source = pathFromString(path);
    auto format = detect(data, extensionOf(source));
    if (format == Format::Gdlvl || format == Format::Unknown) {
        return path; // already native (or not ours), leave it alone
    }

    auto plist = toPlist(data, format);
    if (!plist) {
        log::warn("Couldn't convert {}: {}", path, plist.unwrapErr());
        return path;
    }

    auto target = outDir / fmt::format("{}_{}.gdlvl", index, stemOf(source));
    if (auto res = file::writeString(target, plistToGdlvl(plist.unwrap())); !res) {
        log::warn("Couldn't write {}: {}", target.string(), res.unwrapErr());
        return path;
    }
    log::info("Converted {} ({}) to {}", path, formatName(format), target.string());
    return target.string();
}

class $modify(BridgeLocalLevelManager, LocalLevelManager) {
    $override
    void filesPicked(std::vector<std::string> const& paths) {
        auto outDir = Mod::get()->getSaveDir() / "converted";
        // clear out files from the previous import; the game is done with them by now
        (void)asp::fs::removeDirAll(outDir, false);
        if (auto res = file::createDirectoryAll(outDir); !res) {
            log::error("Couldn't create {}: {}", outDir.string(), res.unwrapErr());
            return LocalLevelManager::filesPicked(paths);
        }

        std::vector<std::string> converted;
        converted.reserve(paths.size());
        for (size_t i = 0; i < paths.size(); i++) {
            converted.push_back(convertForVanilla(paths[i], outDir, i));
        }
        LocalLevelManager::filesPicked(converted);
    }
};

// The game's own file picker may only show .gdlvl files, so swap in one that shows
// .gmd as well. The picked paths go through the same filesPicked as above.
class $modify(BridgeLevelBrowserLayer, LevelBrowserLayer) {
    struct Fields {
        async::TaskHolder<file::PickManyResult> pick;
    };

    $override
    void onImportLevels(CCObject* sender) {
        if (!Mod::get()->getSettingValue<bool>("custom-import-picker")) {
            return LevelBrowserLayer::onImportLevels(sender);
        }
        m_fields->pick.spawn(file::pickMany(importPickOptions()), [](file::PickManyResult result) {
            if (!result) {
                FLAlertLayer::create("Import failed", result.unwrapErr(), "OK")->show();
                return;
            }
            auto picked = std::move(result).unwrap();
            if (picked.empty()) return;

            std::vector<std::string> paths;
            paths.reserve(picked.size());
            for (auto const& p : picked) paths.push_back(pathToString(p));
            LocalLevelManager::get()->filesPicked(paths);
        });
    }
};

#else
// ---------------------------------------------------------------------------
// 2.2081: the game has no importer (GDShare adds one for .gmd), so this adds an
// import button to My Levels that reads .gdlvl and .gmd and builds the level.
// It works with or without GDShare installed.
// ---------------------------------------------------------------------------
#include <Geode/modify/LevelBrowserLayer.hpp>

// Same steps GDShare/GMD-API use to turn a plist into a level
static Result<GJGameLevel*> levelFromPlist(std::string plist) {
    for (auto& c : plist) {
        if (c == '\0') c = ' ';
    }
    // DS_Dictionary won't load a plist without gjver
    auto pos = plist.substr(0, 100).find("<plist version=\"1.0\">");
    if (pos != std::string::npos) {
        plist.replace(pos, 21, "<plist version=\"1.0\" gjver=\"2.0\">");
    }

    auto dict = std::make_unique<DS_Dictionary>();
    if (!dict->loadRootSubDictFromString(plist)) {
        return Err("Couldn't parse the level data");
    }
    dict->stepIntoSubDictWithKey("root");

    if (dict->getIntegerForKey("kCEK") != 4) {
        // the root isn't a level; a multi-level export would look like this
        return Err("This file doesn't contain a single level (it may hold several, which isn't supported yet)");
    }

    auto level = GJGameLevel::create();
    level->dataLoaded(dict.get());

    level->m_isEditable = true;
    level->m_levelType = GJLevelType::Editor;
    level->m_stars = 0;
    level->m_demon = 0;
    level->m_dailyID = 0;
    level->m_gauntletLevel = false;
    level->m_gauntletLevel2 = false;

    if (std::string(level->m_levelString).empty()) {
        level->m_levelString = dict->getStringForKey("k4");
    }
    return Ok(level);
}

static Result<std::string> importFile(Path const& path) {
    auto read = file::readString(path);
    if (!read) return Err(fmt::format("Couldn't read the file: {}", read.unwrapErr()));
    auto data = std::move(read).unwrap();

    auto format = detect(data, extensionOf(path));
    GEODE_UNWRAP_INTO(auto plist, toPlist(data, format));
    GEODE_UNWRAP_INTO(auto level, levelFromPlist(std::move(plist)));

    LocalLevelManager::get()->m_localLevels->insertObject(level, 0);
    return Ok(std::string(level->m_levelName));
}

class $modify(BridgeLevelBrowserLayer, LevelBrowserLayer) {
    struct Fields {
        async::TaskHolder<file::PickManyResult> pick;
    };

    $override
    bool init(GJSearchObject* search) {
        if (!LevelBrowserLayer::init(search)) return false;

        if (search->m_searchType == SearchType::MyLevels && !search->m_searchIsOverlay) {
            if (auto menu = this->getChildByID("new-level-menu")) {
                auto label = CCLabelBMFont::create(".gdlvl", "bigFont.fnt");
                auto sprite = CircleButtonSprite::create(label, CircleBaseColor::Pink, CircleBaseSize::Big);
                auto button = CCMenuItemSpriteExtra::create(
                    sprite, this, menu_selector(BridgeLevelBrowserLayer::onBridgeImport)
                );
                button->setID("import-gdlvl-button"_spr);
                menu->addChild(button);
                menu->updateLayout();
            }
        }
        return true;
    }

    void onBridgeImport(CCObject*) {
        m_fields->pick.spawn(file::pickMany(importPickOptions()), [](file::PickManyResult result) {
            if (!result) {
                FLAlertLayer::create("Import failed", result.unwrapErr(), "OK")->show();
                return;
            }
            auto paths = std::move(result).unwrap();
            if (paths.empty()) return;

            std::vector<std::string> errors;
            size_t imported = 0;
            for (auto const& path : paths) {
                auto res = importFile(path);
                if (res) {
                    imported++;
                }
                else {
                    errors.push_back(fmt::format("<cy>{}</c>: {}", pathToString(path.filename()), res.unwrapErr()));
                }
            }

            if (errors.empty()) {
                return reloadMyLevels();
            }
            // show what went wrong, then reload once the player closes the popup
            createQuickPopup(
                "Import problems",
                fmt::format("Imported {} of {}.\n{}", imported, paths.size(), fmt::join(errors, "\n")),
                "OK", nullptr,
                [imported](auto, bool) {
                    if (imported > 0) reloadMyLevels();
                }
            );
        });
    }

    // reload My Levels so the new levels show up
    static void reloadMyLevels() {
        auto scene = CCScene::create();
        scene->addChild(LevelBrowserLayer::create(GJSearchObject::create(SearchType::MyLevels)));
        CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(.5f, scene));
    }
};
#endif
