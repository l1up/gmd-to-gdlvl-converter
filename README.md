# GMD-GDLVL Bridge

A Geode mod for **Geometry Dash 2.2081** and **2.2091** that lets the two level file formats work in both versions:

| Format | Made by | What's inside |
|---|---|---|
| `.gmd` | GDShare mod, 2.2081 | The level's plist XML, as plain text |
| `.gdlvl` | Built-in exporter, 2.2091 | The same plist, gzipped and URL-safe base64 encoded (like GD level strings) |
| `.gmd` (1.9) | Level exporters for 1.9 | A bare `<d>` level dictionary with no XML/plist wrapper. Import only |

The level data is identical, so converting only adds or removes that wrapper. Nothing about the level changes.

## What it does

**On 2.2091**
- **Import `.gmd`** (2.2 or 1.9): the game's own *Import* button in My Levels now shows `.gmd` files too. They are converted to a temporary `.gdlvl` and the game imports them as usual. (Setting: *Show .gmd files when importing*. If the replacement picker causes trouble, turn it off; `.gmd` files picked in the game's own picker are still converted.)
- **Export `.gmd`**: a blue button on a created level's page.

**On 2.2081**
- **Import `.gdlvl`**: a pink button in My Levels. Accepts `.gdlvl`, `.gmd` (2.2 and 1.9) and old `.lvl` files. Marked incompatible with GDShare.
- **Export `.gdlvl`**: a blue button on a created level's page.

## Building

GD 2.2081 and 2.2091 use different Geode SDKs (v5 and v6), so the same source is built twice. Each GD version has its own folder in `targets/` with its own `mod.json`:

```
src/                 shared code (Compat.hpp handles the v5/v6 differences) and icon.png, the buttons' icon
targets/2.2081/      mod.json + CMakeLists.txt for Geode v5 / GD 2.2081
targets/2.2091/      mod.json + CMakeLists.txt for Geode v6 / GD 2.2091
web/                 the standalone drag-and-drop converter (index.html, script.js, style.css)
```

**GitHub Actions** (easiest): push the repo. `build-2.2081.yml` and `build-2.2091.yml` each build every platform and upload one combined `.geode` file as a run artifact.

**Locally**: point `GEODE_SDK` at the matching SDK version, then build the target folder:

```sh
geode build -p targets/2.2091      # or: cmake -B build -S targets/2.2091 && cmake --build build
```

Before publishing, change `id` and `developer` in **both** `mod.json` files (keep the id the same in both so they're one mod on the index).

## Credits

See [about.md](about.md). The level import/export code follows HJfod's [GMD-API](https://github.com/HJfod/gmd-api), from GDShare.

## Notes and limits

- 1.9 levels only convert **up**. Importing one wraps it in the 2.2 plist, cuts the junk after its level string and fixes its double-encoded description; the objects and old-style colors are left for 2.2 to read, as it does with any old level. Nothing exports to 1.9, and there's no 1.9 version of the mod (1.9 can't load mods).

- Exporting uses the same encoding as GDShare (`GJGameLevel::encodeWithCoder`), so exported files also include online fields like the original level ID. The game ignores them for editor levels.
- A `.gdlvl` holding several levels (if 2.2091 makes those when you export multiple levels at once) isn't supported on 2.2081 yet. The importer says so instead of failing silently.
- Level lists (`.gmdl`) and `.gmd2` packages aren't handled.
