# 01 – Game Design Document: GTA THENNADU
(Title changed by the owner from "THEN MANN" on 2026-12-04. Internal code name stays `ThenMann` until a full rename. Tamil title: to be decided.)
Tagline: "YOUR WORLD. YOUR CHOICES. YOUR STORY."
Status: DRAFT v0.1 for approval.

## 1. Pillars
1. **Friendship first** – AJAY and ASVI's bond is the emotional core; romance is only a light, optional undertone.
2. **A living Southern Tamil Nadu** – believable geography, culture, food, festivals, religious harmony.
3. **Freedom** – drive, explore, hang out, change outfits, choose.
4. **Cinematic Tamil storytelling** – in-engine cutscenes, Tamil audio, English subtitles.
5. **Stability over scope** – a polished vertical slice before expansion.

## 2. Platform & tech
Windows PC, Unreal Engine 5 (C++ + Blueprints), third-person, single-player, KB/mouse + Xbox controller, remappable keys, Tamil + English UI, Low/Medium/High/Epic scalability.

## 3. Core systems
- **Player characters:** AJAY (default playable), ASVI (companion; switchable in selected missions). Shared Tenkasi safehouse, separate bedrooms.
- **Phones:** AJAY – Pixel-inspired UI; ASVI – Realme-inspired UI (original artwork). Apps: contacts, calls, messages, camera, gallery, map, music, calendar, notifications, settings.
- **Wardrobe:** separate per character; modular meshes; ownership/unlocks; saved outfits; persists in save.
- **Vehicles:** bikes, scooters, cars, jeeps, auto-rickshaws, buses, trucks; enter/exit, driving, headlights, garage, customization, passenger seats.
- **Hangout with ASVI:** phone call → destination UI → shared travel → location dialogue → optional activity.
- **Relationship DB:** per character: friendship, trust, familiarity, shared missions, key conversations, choices. Drives dialogue and story branches.
- **Choices tracking:** global flag/score set (Community, Law, Profit, Loyalty, Truth) feeds the 6 endings.
- **Living world:** NPC schedules, density by region type, weather/time-of-day reactions.
- **Save:** multiple slots; story, missions, choices, outfits, vehicles, money, relationships, collectibles.

## 4. Progression & economy
Money from missions/deliveries/taxi/side jobs; unlocks clothing, vehicles, customization, hangout spots. Friendship levels unlock dialogue and mini-scenes.

## 5. Activities
Bike races, car challenges, village cricket, college sports, photography, delivery/taxi, fishing, food visits, festivals, collectibles, optional mysteries – each with objectives, dialogue, rewards.

## 6. Cultural/respect rules
Hindu, Muslim, Christian communities shown with respect and cooperation; conflicts come from corruption and individual choices, never a religion. Vijay-inspired cinema tribute is **original** (no real likeness, footage, songs, dialogue).

## 7. Naming rule (compulsory)
Display names: **AJAY, ASVI, AFI**, Sheru Bhai, Thaluk Pulak Thallaki Mama. The two earlier spellings of ASVI's and AFI's names (listed only inside `tools/check_names.ps1`) must never appear. A guard script will grep the whole project before every delivery (see doc 07).

## 8. Scope ladder
Vertical slice (Tenkasi) → Kalasalingam + Swapn Point → hangout system → other regions → full story → endings → polish. Content counts (70–85 main missions, 40+ side, 6 endings) are **targets**, not guaranteed.
