# Modular wardrobe (Phase 1) - 2026-12-05

## What it does now
- Clothing is **not part of the body**. Each character's body (Epic mannequin Manny for AJAY, Quinn for ASVI/AFI) stays as it was; every worn item is its own skeletal mesh (slots: Top, Bottom, Shoes) attached to the body and driven by the body's skeleton (leader pose), so garments animate with walking, running and driving.
- `UTMOutfitComponent` (on every `ATMCharacter`) reads the saved outfit (`UTMGameStateSubsystem::GetCurrentOutfit`) four times a second and swaps garment meshes / colours when it changes. Wardrobe screen, Load look, Load game and New Game therefore all show up on the character with no extra wiring. Story NPCs (anyone with an NpcId) keep their plain look.
- Catalogue: `Content/Wardrobe/clothing.json` (17 items: id -> garment shape, two colours, pattern). Shapes: TShirt, Shirt (long sleeve), Jeans, Trousers, Shorts, Shoes - each exists for the male and the female body (12 meshes in `/Game/Wardrobe/Meshes/Male|Female`).
- Colour: one master material `M_Garment` (two colours, solid / stripes / checks). Each slot also has an independent colour override from a 16-colour palette (wardrobe screen: "Top colour / Bottom colour / Shoes colour" rows; saved per character in the outfit). Equipping a different item resets that slot to its own colour.
- Mix and match: every slot changes alone. New clothes unlock through missions (`unlockClothing` in the mission JSON; M2_01 gives a grey T-shirt, festival shirt, shorts for AJAY and a maroon T-shirt, shorts for ASVI).
- The existing wardrobe system (item ids, slots, saved outfits, the wardrobe screen and its tests) is unchanged; it only gained the colour rows and `Shorts` as a Bottom item.

## How garments are made (repeatable)
1. `tools/wardrobe_export_bodies.py` (Unreal) exports the two body meshes to `SourceArt/Wardrobe/*.fbx` (needs rendering, not -nullrhi).
2. `tools/wardrobe_build_garments.py` (Blender 5.3, headless: `blender -b --python ... -- Manny|Quinn`) cuts each garment out of the body by bone weights and height, pushes it 1-1.7 cm outward along the normals so it never clips the body, keeps the body's skin weights and exports one FBX per garment to `SourceArt/Wardrobe/Garments`.
3. `tools/wardrobe_import_garments.py` (Unreal) builds `M_Garment` and imports the FBXs onto the mannequin skeleton.
To add a garment shape: add an entry to `GARMENTS` in step 2, rerun 2 and 3, add catalogue rows.

## Verified
Headless (REALISM suite): all 12 meshes load; AJAY starts in casual shirt + jeans, no shoes; garment is attached to the body, follows its skeleton (bones coincide to 0.5 cm) and lies within the body's box +5 cm; swapping shirt / shorts / shoes one at a time; colour changes affect only their own slot; colour resets on a new item; save and reload restores items and colours; an item missing from the catalogue draws nothing; ASVI wears the female set and is still shorter; a story NPC has no garments; the wardrobe screen's colour button changes the shirt colour. Screenshots (tour stops 57-60) show AJAY and ASVI in a checked T-shirt, jeans and sneakers, a striped long-sleeve shirt with shorts, a teal top, and a yellow top with denim shorts.

## NOT done (honest limits)
- These garments are **placeholder shells cut from the mannequin body**: tight, no folds, collars, buttons, pockets, cuffs or real fabric; stripes/checks follow the mannequin's UV layout, so they look wavy on curved parts. 15-21k vertices for a shirt (the body mesh is dense) - not yet optimised.
- **No traditional outfits** (saree, chudithar / salwar suit, dhoti, kurta) and no formal shirt shape yet: they are loose, flowing garments that a shell cut from the body cannot make. They need hand-modelled garments (and cloth simulation or careful skinning for the saree and dupatta) - Phase 3.
- **Bodies and faces are still the mannequins.** Likeness of AJAY and ASVI is Phase 2 (MetaHuman route, needs your Epic sign-in, a better set of photos, and consent). When the body changes, the garments must be re-fitted to the new body (the build script is the tool for that).
- Wardrobe screen has no separate 3D preview (the change shows on the character in the world); accessories have no meshes; the colour buttons and keyboard path were not used by a person.
