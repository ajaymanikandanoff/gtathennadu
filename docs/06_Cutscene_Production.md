# 06 – Cutscene Production (v0.1)
Pipeline: Sequencer + Control Rig + Level Sequence per cutscene; Tamil audio with English subtitles; MetaHuman facial animation (audio-driven) cleaned by hand; Movie Render Queue for any pre-rendered cinematics (opening/endings), real-time Sequencer for the rest.

## Per-cutscene spec (every cutscene has all ten)
1 Description · 2 Shot list · 3 Camera angles · 4 Character positions · 5 Facial expressions · 6 Animation · 7 Dialogue (Tamil + subtitle) · 8 Music · 9 SFX · 10 Transition.

## Vertical-slice cutscene: C01 "Oru Nalla Kaalai" (≈90 s)
1. **Description:** Morning in the safehouse. ASVI wakes AJAY with a teasing prank; he stumbles to the balcony; Tenkasi hills in morning light.
2. **Shots:** (a) Exterior dawn wide, Western Ghats, birds · (b) AJAY's room door, ASVI peeks in · (c) Medium two-shot, ASVI teasing · (d) Close-up AJAY's sleepy reaction · (e) Over-shoulder to balcony · (f) Wide balcony, street comes alive · (g) Title card GTA THENNADU.
3. **Cameras:** (a) crane-down 35 mm · (b,c) handheld 35 mm, f/2.8 · (d) 85 mm shallow DOF · (e,f) slow dolly.
4. **Positions:** AJAY in bed → standing at balcony right; ASVI door left → bedside → balcony left. Eye lines kept consistent; 180° rule.
5. **Faces:** ASVI – smirk, raised brow; AJAY – squint, embarrassed grin, subtle shy glance when she laughs.
6. **Animation:** wake stretch, playful pillow tap, walk-to-balcony, lean on railing (mocap-free: Blender/retargeted library + hand tweaks).
7. **Dialogue (draft, final Tamil to be reviewed by a native speaker):**
   - ASVI: "Dei Ajay, ezhundhiru! Suriyan un mela vandhu ukkaandhutaan." — *Ajay, wake up! The sun is sitting on you.*
   - AJAY: "அஞ்சு நிமிஷம்…" — *Five minutes…*
   - ASVI: "Rendu mani neram munnadiye sonna nee." — *You said that two hours ago.*
8. **Music:** gentle original Tamil acoustic/veena + light percussion, warm theme (friendship motif).
9. **SFX:** birds, ceiling fan, bed rustle, distant temple bell, scooters.
10. **Transition:** match-cut balcony wide → gameplay camera, HUD fades in.

## Planned major cutscenes
Opening cinematic, character intros (AJAY, ASVI, AFI, Sheru Bhai, Thaluk Mama), chapter cards ×8, shared-ride scenes, Swapn Point evening, betrayal reveal (Ch6), sunrise/sunset Kanyakumari, 6 ending cinematics. Each specced to the ten-point format before production.

## Honesty note
Until built in Sequencer and played in-engine, a cutscene is only a *script*, and will be reported as such.
