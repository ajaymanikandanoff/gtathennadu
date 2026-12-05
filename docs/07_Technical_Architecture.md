# 07 – Technical Architecture (v0.1)
Engine: Unreal Engine 5.x (version chosen at install – latest stable supported by the installed VS 2022). Project root: `D:\projects\ThenMann\Game\ThenMann`.

## Hardware-driven settings (6 GB VRAM, 16 GB RAM)
- Default editor scalability: Medium. Lumen GI: optional (Medium); Virtual Shadow Maps off during dev; Nanite for static meshes only where it saves cost. DLSS/TSR upscaling. Shader cache + DDC on D:.
- World Partition + data layers per region; HLOD; streaming distances tuned; NPC/traffic budgets per scalability level.

## Code layout (C++ module `ThenMann`)
`Source/ThenMann/` → Characters (ATMCharacter, AjayCharacter, AsviCharacter, NPC base), Gameplay (interaction, time-of-day, weather), Vehicles (Chaos Vehicle subclasses, garage), Missions (UTMMissionSubsystem + MissionDataAsset), Dialogue (DialogueDataAsset, subtitle manager, localization), Relationships (URelationshipSubsystem), UI (UMG base classes, phone, wardrobe, map, HUD), SaveSystem (UTMSaveGame, slots), Hangout (destination data + travel controller).
Blueprints for tuning, level scripting, widgets; C++ for subsystems, save, relationships, missions, vehicles.

## Content layout
As in the brief (`Content/Characters, Environments, Vehicles, Animations, Audio, Cinematics, Missions, Dialogue, UI, Materials, Textures, Props, Maps, SaveSystem`).

## Key systems
- **Input:** Enhanced Input with remappable mapping contexts (KB/M + Xbox).
- **Character:** modular skeletal meshes (head/body/hair/top/bottom/shoes/accessory) on shared skeleton; `FOutfit` struct saved by ID.
- **Phones:** two UMG widget trees (Pixel-style, Realme-style) over a shared `UPhoneSubsystem` (contacts, messages, gallery via render target screenshots, calendar, map).
- **Save:** `UTMSaveGame` with versioning; multi-slot; stores story flags, mission states, outfits, ownership, vehicles, money, relationships, collectibles, time/weather, safehouse state.
- **Localization:** String Tables, Tamil + English; Noto Sans Tamil font for Tamil rendering.
- **Endings:** `UEndingResolver` reads score/flag set.

## Naming guard (compulsory)
Script `tools/check_names.ps1` greps source, content text exports, localization, docs for the forbidden old spellings defined at the top of the script (case-insensitive). Run before every delivery and commit. Binary Blueprints are checked via exported text/localization and an editor commandlet later.

## Version control
Git + Git LFS (uasset, umap, png, wav, fbx, blend…); `.gitignore` for Binaries/Intermediate/Saved/DerivedDataCache. Create repo only in `ThenMann\Game`; existing `asvi-game` folder untouched.

## Assets & licensing
Original Blender modelling; Fab/Quixel only with licence checked and recorded in `docs/ASSET_LICENSES.md`. AI-generated images are concept/reference only until converted to real assets. Antigravity is an IDE/agent tool; it can't produce UE assets directly.
