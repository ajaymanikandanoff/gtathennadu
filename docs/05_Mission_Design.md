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

## Chapter 2 "Namma Ooru" (2026-12-05)
Seven missions are built (data: `Content/Missions/chapter2.json`, `Content/Dialogue/chapter2.json`; chapter 1's last mission now leads into it):
1. **M2_01 Festival Ready** - Rahmath briefs you, collect the festival lights at the Old Bus Stand, hang them at the Temple Gate (Rs. 100).
2. **M2_02 Cricket at Dusk** - walk to the cricket ground (a real farm outline west of town), talk to Captain Karthik, then DECIDE: play fair (Community +1, Truth +1) or have Sheru Bhai "have a word" with the umpire (Loyalty +1, Profit +1). The match itself is only told, not played (Rs. 150).
3. **M2_03 Dry Taps** - the pump house by the river north of town; Clerk Selvam says the valve is locked on a Sri Vengai "company order"; DECIDE: rally the neighbours (Community +2), photograph the order (Truth +2) or slip him money (Profit +1, Law -1) (Rs. 150).
4. **M2_04 The Notice** - read the fresh notice at the Old Bus Stand (Survey 214/B, Mama's field; the date and seal look wrong), photograph it with the phone, show Rahmath (flag Clue_ForgedNotice) (Rs. 200).
5. **M2_05 Mama Knows** - ASVI texts you; go home, drive her to Mama's field again (the mission clears the old `Hangout_MamaField` flag so the ride really has to be repeated), ask Mama about the notice that never reached him, read his old patta laid out near the hut (a stand-in box, tag `OldPapers`) and photograph it (flag Clue_OldPapers, shared mission with ASVI, Rs. 150).
6. **M2_06 The Town Remembers** - the world reacts to your earlier decisions: Captain Karthik talks differently after Cricket_Fair or Cricket_Rigged, Clerk Selvam after Water_Rallied, Water_OrderPhotographed or Water_Bribed (talk lines gated by `requiresFlag`). Short, no new decision (Rs. 100).
7. **M2_07 Namma Ooru** - festival night at the Temple Gate; Murugesan (Sri Vengai's agent, fictional) offers an envelope; DECIDE: confront him publicly (Community +2, Truth +1), record him quietly (Law +2, Truth +1) or take the envelope (Profit +2, Loyalty -1). Autosaves to slot 0, sets Chapter2_Complete (Rs. 300).

Decisions are a new step type (`choice` in the mission JSON, up to 4 answers, buttons or keys 1-4, `UTMChoiceWidget`). Each answer sets its own story flag and scores; the step's flag marks "decided". The mission waits for the answer's scene to finish before moving on. Scores feed the ending resolver (Community, Law, Profit, Truth, Loyalty).

NOT done / honest limits: the plan said ~9 missions, 7 are built; only the two M2_06 reactions (Karthik, Selvam) read earlier decisions, the other decisions (including the Murugesan outcome) still change nothing in the world; the cricket match and the pump-house confrontation are scenes, not gameplay; the cricket captain, Clerk Selvam, Murugesan and the shopkeeper are fictional stand-ins (AFI is NOT used in this chapter because her role is still waiting for the owner); all Tamil text is an AI draft that needs a fluent speaker's review; no voice acting; ASVI is only in the scene text (she is not walked to the festival); the places are simple boxes on real map positions (the pump house sits on open ground 29 m west of the real river, heights and layout are guesses).

## Chapter 3 "Madurai Nights" - vertical slice (2026-12-05)
Five missions (data: `Content/Missions/chapter3.json`, `Content/Dialogue/chapter3.json`; Chapter 2's finale now leads into it). Everything happens in Madurai, 55 km from Tenkasi at the map's scale, reached by a night bus:
1. **M3_01 The Night Bus** - ASVI texts you; step on the Old Bus Stand pad and a `teleportTo` step carries you to Periyar Bus Stand in Madurai (a deliberate short cut: the highway to Madurai has never been driven end to end); talk to journalist Priya Dharshini (Rs. 100).
2. **M3_02 Sri Vengai Motors** - walk to the showroom, talk to Manager Raghavan, then DECIDE how to get at the dispatch ledger: pretend to be a buyer (Profit +1, Truth -1), ask straight (Truth +1, Community +1) or sneak a look (Truth +2, Law -1); read the ledger ("Pazhani, Madurai" bought Mama's field) and photograph it (Rs. 200).
3. **M3_03 Interval at the Theatre** - Clerk Balan (records clerk, nervous ally) opens differently depending on how you got the ledger (`requiresFlag` talk lines) and gives you the registry copy (Rs. 150).
4. **M3_04 Market Run** - the first chase: Pazhani's two men start 19 m behind you at the night market and run after you at 4.8 m/s (walking 2.5, sprinting 5.5); reach the safehouse 160 m down a straight real road. If they catch you (within 1.4 m) you go back to the start and "ChaseCaught" is counted (Rs. 200). They wait while a conversation is on screen.
5. **M3_05 The Morning Edition** - talk to Priya, DECIDE what she prints: everything with names (Truth +2, Community +1), hold the names until the Tirunelveli records are checked (Law +2) or protect Balan first (Loyalty +2); morning bus home (another `teleportTo`, to the tea shop); Rahmath reacts to your choice. Autosaves to slot 0, sets Chapter3_Complete (Rs. 300).

New mission-step features: `teleportTo` (a marker id), `chase {pursuers, spawn, speed}`. Pursuers are simple characters that walk straight at the player (no path-finding; they slide along obstacles). All sites are on REAL Madurai road points (chosen from the map data and checked against the satellite building footprints); the showroom, theatre, night market, Raghavan, Balan, Pazhani and Priya are FICTIONAL stand-ins (boxes, mannequin bodies), not real businesses or people.

Seen in screenshots (`-TMTour -TMTourFrom=60`, stops 61-69): arrival at Periyar Bus Stand with Priya, the showroom and theatre with their signs and the clerk in front, the dispatch ledger with its prompt, the decision screen with Tamil and English, the market stalls, and the two pursuers running up the road. The showroom and theatre are blank boxes (no door, windows or interior). Tour lesson: the tour camera is a third-person camera and closes in when a wall is right behind the player.

NOT done / honest limits: the car route to Madurai is never required (use the bus); pursuers are mannequins with the player's body, they cannot drive, climb or go round buildings; ASVI does not come to Madurai (she only talks on the phone); the chase was tested by calling the chase update directly, nobody has played it by hand; Tamil text is an AI draft that needs a fluent speaker; no voice, no day/night (it is "night" only in the text); the Madurai places are plain boxes; the bus is a teleport without a fade; Pazhani himself never appears yet; the plan's "market" and "theatre" missions are one scene each.

## Chapter 4 "Nellai Chronicles" - vertical slice (2026-12-05)
Five missions (data: `Content/Missions/chapter4.json`, `Content/Dialogue/chapter4.json`; Chapter 3's finale now leads into it). Everything happens in Tirunelveli, reached by a morning bus (same `teleportTo` step as the Madurai bus):
1. **M4_01 Nellai Junction** - catch the bus at the Old Bus Stand pad; talk to auto driver Abdul Kareem (his greeting reads what Priya printed: Priya_Print / Priya_Hold / Priya_Protect) (Rs. 100).
2. **M4_02 The Registry** - walk to the (fictional) Sub-Registrar office, talk to Record-keeper Gopal, then DECIDE how to see the old register: slip him a fee (Profit +1, Law -1), apply properly (Law +2) or mention that Priya's paper is waiting (Truth +1, Community +1); read the register (Survey 214/B was sold on a power of attorney with no signature from Mama; plot 87/A of "Hameed" shows only a thumbprint) and photograph it (Rs. 200).
3. **M4_03 The Ward Register** - Nurse Fathima (Hameed's niece) reacts to how you got the register (three `requiresFlag` talk lines); read and photograph the hospital admission register (Hameed was in the ICU the day his "thumbprint" was put on the deed); DECIDE what to do with her evidence: ask her to testify (Truth +2, Law +1), keep her name out (Loyalty +2) or tell the family first (Community +2) (Rs. 150).
4. **M4_04 The Collectorate** - talk to Deputy Collector Subbiah, read and photograph the visitors' register (Rajendra Varman and Pazhani visited him before the forged notice), then DECIDE: confront him before the whole office (Community +2, Truth +1), record him on the phone (Law +2, Truth +1) or take his envelope (Profit +2, Loyalty -1). This step carries a `teleportTo` that puts you on the chase road (Rs. 250).
5. **M4_05 The Last Bus** - Subbiah's three men chase you (spawn 30 m behind, 4.8 m/s, you sprint 5.5); reach Kareem's auto 140 m down a straight real road; Kareem and then Rahmath (after the bus home to the tea shop) react to how you handled Subbiah. Autosaves to slot 0, sets Chapter4_Complete (Rs. 300).

No new engine features were needed (teleportTo, chase, choice and requiresFlag from Chapters 2-3 were enough). All sites are on REAL Tirunelveli road points checked against the building footprints; the Sub-Registrar office, hospital, Collectorate, Kareem, Gopal, Fathima, Subbiah and "Hameed" are FICTIONAL stand-ins (boxes, mannequin bodies).

NOT done / honest limits: same as Chapter 3 - mannequins and blank boxes, no door or interior, chase pursuers have no path-finding, nobody has hand-played it (the mission suite calls the functions directly), ASVI is only on the phone, Tamil text is an AI draft that needs a fluent speaker, no voice, the bus is a teleport without a fade, the highway to Tirunelveli was never driven end to end. Decisions are recorded and some NPC lines react to them, but the world does not change. The plan's ~9 missions are 5 here.

## Chapter 5 "Nambikkai" - vertical slice (2026-12-05)
Five missions (data: `Content/Missions/chapter5.json`, `Content/Dialogue/chapter5.json`; Chapter 4's finale now leads into it). The Story Bible calls it the "breathing chapter": no villain, ASVI's own storyline, a friendship test. It happens at Kalasalingam University (Krishnankoil), reached by a bus (same `teleportTo` step):
1. **M5_01 A Good Piece of News** - ASVI tells you at home that Prof. Lakshmi Narayanan invited her to present her groundwater study; take the bus to the university gate; meet ASVI there (Rs. 100).
2. **M5_02 Campus Memories** (shared with ASVI) - walk to the canteen, talk, read and photograph the old exam-week bench (Rs. 150).
3. **M5_03 The Presentation** (shared) - the strict professor, then ASVI after her talk: she is recommended for a two-year fellowship in another city. DECIDE: tell her to go (Loyalty +2), ask her to stay until the land fight is won (Community +1, Loyalty -1) or say it is her choice (Truth +1, Loyalty +1) (Rs. 150).
4. **M5_04 The Lawn at Dusk** (shared) - the friendship test: ASVI's opening line depends on your earlier choices (took Subbiah's envelope in Chapter 4 / asked her to stay / told her to go / left it to her); DECIDE how to mend it: apologise honestly (Loyalty +2), explain yourself (Truth +1, Loyalty +1) or give her space (Loyalty -1) (Rs. 150).
5. **M5_05 Nambikkai** (shared) - last bus home (`teleportTo` the tea shop); Sheru Bhai reacts to what happened with ASVI. Autosaves to slot 0, sets Chapter5_Complete (Rs. 300).

Engine/world notes: no new mission-step features. Characters that look like ASVI but have an `NpcId` (the campus ASVIs) are no longer treated as the hangout companion (`IsHangoutPartner`, the tea shop's "treat ASVI", mission target "Asvi") - a bug the tea-shop test caught when the campus ASVIs were added. Sites sit on REAL Kalasalingam road points (the data has very few building footprints there, so the campus is mostly open grass); the gate arch, canteen, lawn, ASVI at four places, Prof. Lakshmi Narayanan and every conversation are FICTIONAL stand-ins; the auditorium is the existing real-position stand-in block.

NOT done / honest limits: **Swapn Point evenings (named in the Story Bible) are NOT built - its location is still unknown to me and I will not invent it**; AFI is NOT used (her role is still unknown); the "research" is only talked about (no puzzle or gameplay); ASVI is a mannequin standing still; same limits as Chapter 4 (nobody hand-played it, Tamil is an AI draft, no voice, bus is a teleport, blank boxes). Kalasalingam University is a real institution; only its exteriors are stand-ins and the professor and all scenes are made up.

## Chapter 6 "The Hidden Network" - vertical slice (2026-12-05)
Five missions (data: `Content/Missions/chapter6.json`, `Content/Dialogue/chapter6.json`; Chapter 5's finale now leads into it). The Story Bible's Chapter 6 is warehouses, ledgers, a forest-road pursuit and the betrayal by an ally. **Veerankulam is fictional** (the Story Bible's industrial town); it is built on one 906 m road of the real Virudhunagar map data. **Theni is not in the map and is not used.**
1. **M6_01 Trucks at Night** - Sheru Bhai tells you about night lorries (a different line if you told ASVI to go); night bus (`teleportTo`) to Veerankulam; talk to lorry driver Mani (Rs. 100).
2. **M6_02 The Warehouse** - watchman Durai; DECIDE how to reach the account book: bribe (Profit +1, Law -1), pose as a labour inspector (Truth -1, Profit +1) or ask honestly for the workers' sake (Community +1, Truth +1); read the book (copies of the deeds, payments every month-end to "B." at the Madurai records office) and photograph it (Rs. 200).
3. **M6_03 The Dispatch Yard** - dispatcher Raja; the lorry log says "Madurai friend (B.) confirms the journalist and the boy will come"; read and photograph it (Rs. 150).
4. **M6_04 The Night Road** - the third chase: 4 men start 30 m behind you and say a "Madurai friend" told them where you would be; sprint 150 m to the lit house (Rs. 250).
5. **M6_05 The Betrayal** - Balan (the Chapter 3 records clerk) is the "B.": he took money for his daughter's surgery, then they held his family. DECIDE what to do about Balan (forgive and rescue his family: Loyalty +2, Community +1; make everything public, name included: Truth +2, Loyalty -2 - changed in the balance pass, see Chapter 8; take him to a lawyer: Law +2), then the hard decision about the evidence (release it tonight: Truth +2, Community +1; hold it until his family is safe: Loyalty +2; hand it to a lawyer: Law +2); midnight bus home; Rahmath reacts to what you did with Balan. Autosaves to slot 0, sets Chapter6_Complete (Rs. 300).

No new engine features were needed. **The betrayer is my draft choice** (the Story Bible only says "an ally, decided in Ch. 6"); it is easy to change by editing the dialogue and mission JSON. The names Mani, Durai, Raja and all lines are fictional.

NOT done / honest limits: no forest or ghat terrain (the "forest road" is an empty road between real-data buildings; the tour shows plain boxes around it), no warehouse interior or stealth, no lorries that move, pursuers are mannequins without path-finding, nobody hand-played it, the Tamil is an AI draft, no voice, the bus is a teleport. Balan's Chapter 3 lines now hint at the betrayal (he asks where you are going next, mentions his daughter's hospital bills, and Priya notes only you, she and Balan knew about the market) - written once, not hand-played. The betrayal reveal cutscene named in the cutscene plan is not made.

## Chapter 7 "Kadalpuram" - vertical slice (2026-12-05)
Five missions (data: `Content/Missions/chapter7.json`, `Content/Dialogue/chapter7.json`; Chapter 6's finale now leads into it). The Story Bible's Chapter 7 is the harbour deal, the fishing community, sunrise and sunset, and consequences of your earlier choices. **Kadalpuram is fictional** (the Story Bible's coastal harbour); it is built beside real Kanyakumari road points (Kanniyakumari bus stand road, Sunrise Point and the sunset viewpoint at their real landmark positions). Sister Mary Clara and Joseph Anthony come from the Character Bible; Yesudas (fisher leader) is new and fictional. Rajendra Varman appears in person for the first time.
1. **M7_01 The Coast** - Rahmath tells you Varman is buying the harbour (she asks after Balan's family if you forgave him); morning bus (`teleportTo`) to Kanyakumari; reach the harbour school; talk to Sister Mary Clara (Rs. 100).
2. **M7_02 The Harbour** - fisher leader Yesudas; DECIDE how to rally the fishermen: gather every boat owner (Community +2), talk quietly to Varman's agent (Profit +1, Loyalty -1) or take it to Priya's newspaper (Truth +2); read the harbour lease (99 years, signed by Subbiah the day after the forged Nellai notice) and photograph it (Rs. 200).
3. **M7_03 Sunrise Point** - Varman's first line depends on your Chapter 6 evidence decision (published / held back / lawyer); DECIDE: refuse (Community +2, Truth +1), take his two crore (Profit +3, Loyalty -2) or demand half the harbour for the fishermen's co-op (Community +1, Profit +1, Law +1) (Rs. 250).
4. **M7_04 Sunset** - Joseph Anthony's taxi (`teleportTo`) to the sunset viewpoint; ASVI is there in person and her first line reads your Chapter 5 decision (go / stay / choose); DECIDE what to tell her: I will wait (Loyalty +2), come to you in a year (Loyalty +1, Community +1) or joke about sending Sheru (Community +1) (Rs. 150).
5. **M7_05 Kadalpuram** - taxi back; Yesudas, Sister Clara and (after the night bus home) Rahmath each react to your answer to Varman; autosaves to slot 0, sets Chapter7_Complete (Rs. 300); Chapter 7 now leads into Chapter 8.

No new engine features were needed. NOT done / honest limits: no sea, beach or terrain (the "coast" is only suggested by the layout, boats are three plain boxes), no Vivekananda Rock or other landmark gameplay, no day/night (sunrise/sunset exist only in the text and the 08:00 clock), pursuers/chase not used here, nobody hand-played it, the Tamil is an AI draft, no voice, the bus and taxi are teleports without a fade. The six endings are not decided yet: the Varman, Evidence, Betrayal and Sunset flags are recorded for Chapter 8.

## Chapter 8 "Then Mann" - vertical slice and the six endings (2026-12-05)
Five missions (data: `Content/Missions/chapter8.json`, `Content/Dialogue/chapter8.json`, 56 scenes). Everyone returns to Tenkasi for the festival; the stage is at the real temple gate of the Tenkasi map and the guests (Priya, Yesudas, Balan, ASVI, Mama, Varman) are fictional stand-ins on open ground outside it (checked against the building footprints). AFI is not used (role unknown).
1. **M8_01 Festival Eve** - Sheru Bhai (his first line reads your answer to Varman) and Rahmath; walk to the temple gate (Rs. 100).
2. **M8_02 Everyone Comes Home** - talk to Priya (reads the Chapter 6 evidence decision), Yesudas (reads Varman answer), Balan (reads the betrayal decision), Murugesan and Mama (Rs. 200).
3. **M8_03 The Town Remembers** - the cricket ground (Karthik reads the match decision) and the pump house (Selvam reads the water decision), then back to the gate (Rs. 150).
4. **M8_04 The Festival Stage** - Varman's last offer (his first line reads your Kadalpuram answer); the FINAL DECISION with 4 answers: read the evidence aloud (Community +2, Truth +1), hand it to the court (Law +2), sign Varman's settlement (Profit +2), walk away with ASVI and Sheru (Loyalty +2); Varman answers according to what you chose (Rs. 250).
5. **M8_05 Then Mann** - talk to ASVI (reads your sunset promise), walk back to the tea stall, sit down with Sheru Bhai. This last step has the new field `resolveEnding`: it works out the ending from the whole campaign, sets flag `Ending_<Key>`, plays scene `Ending_<Key>` and writes the ending's name into the final objective (`%ENDING%`). Autosaves to slot 0, sets Chapter8_Complete (Rs. 500).

**How the ending is decided** (`UTMEndingResolver`, never one answer alone): the festival answer is turned into the flags the existing resolver reads (`DeriveCampaignFlags`): Festival_Public -> EvidencePublic; Festival_Court -> EvidenceToCourt; Festival_Deal -> AcceptedPayoff, and also TookOverCompany if you hold the fishermen's co-op stake (Varman_Counter from Chapter 7); Festival_Friends -> ChoseFriendshipOverVictory; AlliesKept = you did not expose Balan and did not take Varman's money. Then the resolver's priority order applies: True Friendship (deep AJAY-ASVI bond: friendship >= 90, trust >= 80, 5 shared missions, Loyalty >= 8, plus walking away) > New Owner > The Deal (Profit >= 10) > The Law (Law >= 10) > People's Victory (Community >= 10, allies kept) > Lost Opportunity (everything else, including a decision whose score threshold was not reached).

Tested: the full Chapter 8 path (ending reached: The New Owner) and every other ending through the real finale step from prepared states (People's Victory, The Deal, The Law, Lost Opportunity twice - low score and exposed Balan, New Owner, True Friendship, and walking away without the bond falling back to Lost Opportunity). 345 mission checks; all 8 suites PASS.

NOT done / honest limits: the endings are 3-4 line scenes shown as subtitles on the tea-stall road - no ending cinematic, no credits, no world-state change after the ending; True Friendship needs a bond that only hangouts and shared missions can build, and I have not measured how long a real player needs for it; the score thresholds (10) were taken from the existing resolver and not balanced by playing; no crowd at the festival (a few mannequins); nobody hand-played the chapter; Tamil is an AI draft; no voice. Mama's field is not a place in this chapter, Mama comes to the gate.

### Ending balance pass (2026-12-05)
I counted every possible combination of the 17 story decisions before the finale (28.7 million paths) and then simulated players who lean towards one style (they pick their style's best answer with probability p, otherwise at random). Findings and fixes:
- **A trap in People's Victory:** the best-looking answer for a community-minded player at the Balan decision was "make everything public" (Community +1), and that answer loses AlliesKept, so the more a player aimed at Community the LESS often they got The People's Victory (28% at p=0.5, 6% at p=0.9). Fixed: forgiving Balan now gives Community +1 and exposing him no longer does (it keeps Truth +2, Loyalty -2). Result: 69% at p=0.5, 93% at p=0.9.
- **Resulting curve (thresholds unchanged at 10 / 10 / 10 / Loyalty 8):** a player who leans moderately (p=0.5) reaches their style's ending 69% (People's Victory), 68% (The Law), 67% (The Deal); strong leaning (p=0.9) 93-100%; a player choosing completely at random gets People's Victory 25%, The Law 6.5%, The Deal 12% (plus New Owner 33% if they signed with Varman while holding the co-op stake), True Friendship 0 without the bond. Everything else is The Lost Opportunity, so mixed play ends there, as designed.
- **Truth is never read by an ending** (up to 22 points). Left as it is on purpose: a player who exposes Balan to get the truth out loses an ally, so the trade-off between truth and loyalty is the design. Changing it would need an owner decision.
- **The friendship bond was nearly unreachable:** it needs friendship >= 90 and trust >= 80, but the start is 60/50 and only car rides (+5/+3) raised it, i.e. about 10 rides. Now: each mission done with ASVI gives +2 friendship and +2 trust, and the answers about her matter (answer fields `bond`): ASVI go +3/+5, stay +1/-4, choose +3/+6; apologise +5/+5, explain +3/+3, give space -3/-3; sunset wait +3/+3, come in a year +4/+5, joke +4/+2. In the tests' path (which asked her to stay) the bond ended at friendship 87, trust 71 with 7 shared missions; the kindest answers reach about 89/81, so one car ride completes it. Without any story answers it takes about 4 to 6 rides.
Not done: no real player has played these numbers; the simulation assumes the 17 decisions are independent and equally weighted; hangouts, the wardrobe and the side missions are not counted.
