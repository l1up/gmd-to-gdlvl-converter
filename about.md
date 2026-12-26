# GMD-GDLVL Bridge

A compatibility layer between the two Geometry Dash level file formats:

- **`.gmd`**: made by the GDShare mod on **2.2081**. It's the level's plist XML as plain text.
- **`.gdlvl`**: made by the built-in level exporter in **2.2091**. It's the same plist, gzipped and URL-safe base64 encoded.
- **`.gmd` from 1.9**: an older layout with no XML/plist wrapper. These only convert upwards: both 2.2 versions can import them, but nothing exports back to 1.9.

The level data is identical in both, so the mod only adds or removes that wrapper and doesn't change the level.

## What it does

**On 2.2091**
- The game's own **Import** button in My Levels also accepts `.gmd` files, from 2.2 or 1.9. The mod converts them to `.gdlvl` behind the scenes and the game imports them as usual.
- A **button on a created level's page** exports the level as `.gmd`, for players on 2.2081.

**On 2.2081**
- A **button in My Levels** imports `.gdlvl` files from 2.2091 (and `.gmd` files from 2.2 or 1.9, and `.lvl` files).
- A **button on a created level's page** exports the level as `.gdlvl`, for players on 2.2091.
- Not compatible with GDShare. This mod covers importing `.gmd` files itself.

There's also a standalone drag-and-drop converter page in `web/` that converts files in the browser without the game.

## Credits

- **[HJfod](https://github.com/HJfod)**, creator of [GDShare](https://github.com/HJfod/gdshare) and [GMD-API](https://github.com/HJfod/gmd-api).
  The 2.2081 importer follows GMD-API's steps for turning a `.gmd` plist into a level: fixing null bytes and a missing `gjver`, loading it through `DS_Dictionary`, and resetting the online fields so the level is editable. The exporter uses the same `encodeWithCoder` approach as GMD-API.
