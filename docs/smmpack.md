# .smmpack format

A `.smmpack` is a normal zip. This is the layout for WEBFISHING (GDWeave). Unity packs work the same way but use `BepInEx/...` (or `Mods/`, `UserData/`, `Plugins/`, `MelonLoader/` for MelonLoader) in place of `GDWeave/...`.

## Files in the zip

| Path in the zip | Needed | What it is |
|---|---|---|
| `smmpack.json` | yes | info about the pack, see below |
| `GDWeave/mods/<mod id>/...` | yes | one folder per mod, exactly how it sits in the game folder. `<mod id>` has to match the `Id` in that folder's `manifest.json` |
| `GDWeave/configs/<file>` | no | GDWeave mod configs (usually `<mod id>.json`) |
| `gdweave_mods.json` | no | the install list, so the app knows which Thunderstore package owns each folder and can update them. Without it the mods still work, they just show up by folder name and can't be updated |

Anything under `GDWeave/core/` and `GDWeave/GDWeave.log` is skipped on apply. The app installs GDWeave itself (pinned 2.0.14, checked against its SHA-256), so a pack never has to ship it. Paths can't be absolute, can't have a drive letter and can't use `..`. Entries like that are skipped.

## smmpack.json

```json
{
  "Name": "Server Pack",
  "Author": "sev",
  "GameSlug": "webfishing",
  "CreatedUtc": "2026-12-21T00:00:00Z",
  "Mods": ["PuppyGirl-TackleBox", "Teemaw-Calico"],
  "LoaderKind": 2
}
```

- `GameSlug` must be `webfishing`. The app warns you if the pack is for a different game.
- `LoaderKind`: 0 = BepInEx, 1 = MelonLoader, 2 = GDWeave.
- `Mods` is only for showing the list. Use the Thunderstore full names (`Owner-Name`), or the folder name for mods that aren't from Thunderstore.

## gdweave_mods.json

```json
{
  "Packages": [
    {
      "FullName": "PuppyGirl-TackleBox",
      "Version": "0.5.2",
      "Sha256": "<sha256 of the downloaded thunderstore zip, can be empty>",
      "Size": 31455,
      "InstalledUtc": "2026-12-21T00:00:00Z",
      "Folders": ["TackleBox"],
      "Configs": []
    }
  ]
}
```

`Folders` are the folder names under `GDWeave/mods`. On apply this file replaces `Several Bees/settings/gdweave_mods.json` in the game folder. If a folder it lists isn't there, that entry gets dropped the next time the Installed list loads.

## What apply does

1. Downloads and checks GDWeave, then puts `winmm.dll` and `GDWeave/core` in place.
2. Deletes `GDWeave/mods` and `GDWeave/configs`.
3. Unpacks everything under `GDWeave/` from the pack, except `core/`.
4. Restores `gdweave_mods.json`, or deletes the old one if the pack doesn't have it.

The easiest way to make a pack is to set the mods up in the app, then go to Modpacks and press Save. You can also build one by hand with the layout above and zip it.
