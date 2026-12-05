# 05 – Mission Design (v0.1)
Targets: 70–85 main, 40+ side. Quality over filler; counts are goals. Mission data lives in Data Assets (objectives, dialogue refs, rewards, flags), not hard-coded.

## Mission template
ID · Title · Chapter · Region · Giver · Objectives · Fail conditions · Dialogue set · Cutscenes · Choice flags set · Relationship deltas · Rewards · Unlocks.

## Vertical slice – Chapter 1 intro mission set
| ID | Title | Summary |
|---|---|---|
| M1.01 | Oru Nalla Kaalai | Wake in AJAY's room, ASVI teases; tutorial: move, phone, wardrobe change (cutscene C01) |
| M1.02 | Tea Time | Walk to the Tenkasi tea shop; meet Rahmath Begum, Sheru Bhai |
| M1.03 | Oru Ride | AJAY rides the bike with ASVI to Thaluk Pulak Thallaki Mama's field (first shared ride) |
| M1.04 | The Stake | Find the survey stake; first clue; phone photo mission |
| M1.05 | Garage Day | Sheru Bhai unlocks the car; first drive; save game |
| H1 | Hang out with ASVI | Call → pick destination → ride → dialogue → optional activity |

### Implemented status (2026-12-05) - playable greybox, headless-tested
Built and tested in `Missions/TMMissionSubsystem` with data in `Content/Missions/chapter1.json` and `Content/Dialogue/chapter1.json`:
| Mission | Steps as built | Differences from the outline above |
|---|---|---|
| M1_01 Oru Nalla Kaalai | read phone messages (P) -> change clothes at the wardrobe -> find ASVI downstairs (her morning scene) | no cutscene C01 (a 3-line subtitle scene instead); game starts in AJAY's room |
| M1_02 Tea Time | walk to the Tea Shop on Main Road -> talk to Rahmath Begum -> talk to Sheru Bhai | AFI is not in the scene; Sheru Bhai sets up the next mission instead of unlocking the car |
| M1_03 Oru Ride | go home, ask ASVI to come (E) -> drive ASVI to Thaluk Mama's field | **by car, not bike** (no bike exists yet); uses the hangout ride; the field destination appears in the menu only during this mission |
| M1_04 The Stake | talk to Thaluk Pulak Thallaki Mama -> examine the survey stake -> photograph it with the phone camera (near the stake) | clue: Sri Vengai Developers, Survey No. 214/B |
| M1_05 Garage Day | drive the car back and park it in the garage -> autosave to slot 0 | the car is already usable; this step ends the chapter instead |
Mission data model: a mission has steps; a step completes on a story flag or on reaching a destination marker (cars must be slow); steps can play a dialogue scene, set a flag, show a hint and point the HUD waypoint at a marker, NPC, tagged actor or ASVI. Rewards: money (50/100/150/200/250). Progress (mission states, flags, step index) is saved with the game.
Not built: choices and fail conditions in Chapter 1, the C01 cutscene, tutorial popups beyond a one-line hint, voice, Chapters 2-8.

## Chapter outline (main)
Ch1 ≈ 8 missions, Ch2 ≈ 9, Ch3 ≈ 10, Ch4 ≈ 10, Ch5 ≈ 10, Ch6 ≈ 10, Ch7 ≈ 9, Ch8 ≈ 6–8 + endings.

## Shared journeys (from brief)
Oru Ride, Swapn Point Memories, Courtallam Journey, Midnight City Drive, College Memories, Tirunelveli Shopping, Kanyakumari Sunset, The Unexpected Journey, Rainy Day Drive, The Long Road Home. Each has weather/time variants of dialogue.

## Side mission categories
Races, car challenges, village cricket, college sports, photography, delivery, taxi, fishing, food trail, festivals, collectibles, character arcs (each of the 14+ supporting characters and AFI/Sheru Bhai/Thaluk Mama), vehicle customization, friendship activities, optional mysteries.

## Tribute missions (original)
"Mass Entry" theatre night, fan-club poster hunt, movie-night with friends – original posters, music, scenes; no real likeness or copyrighted material.

## Choice tracking
Flags + scores: Community, Law, Profit, Truth, Loyalty, and per-character trust. Ending resolver reads all of them plus 3 key-mission outcomes (never a single final choice).
