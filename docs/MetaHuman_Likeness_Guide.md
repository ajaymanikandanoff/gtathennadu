# MetaHuman likeness guide – AJAY, ASVI, AFI

Status: plan only. No MetaHuman has been created yet. Written 2026-12-04 from Epic's current docs.

## What is and is not possible
- MetaHuman Creator (built into Unreal Engine since 5.6, plugin `MetaHumanCharacter`) makes a realistic, rigged, animation-ready character. Its slider database alone cannot target a specific real person's likeness (Epic's own explainer says so).
- For a real likeness Epic's documented routes are: (1) a **MetaHuman Identity from video footage** (the person filmed turning their head; frames are tracked and solved), or (2) **Mesh to MetaHuman** from a 3D head mesh (a scan, or a mesh made some other way). In 5.8 Mesh to MetaHuman also accepts full-body meshes.
- **No photo-only path is documented by Epic.** A third-party Blender add-on, KeenTools FaceBuilder, builds a head mesh from photos and is reported by community posts to work with Mesh to MetaHuman. It is separate paid software (a free trial exists); it is not verified here.
- Result quality: a close resemblance, not a guaranteed exact match. Hair and clothing are separate steps.

## What it needs
- Epic Games account signed in inside the editor (done by you, never by Claude). MetaHuman Creator uses Epic's cloud for auto-rigging and texture synthesis, so **face data is uploaded to Epic's servers**.
- MetaHuman Core Data additional content, downloaded through the editor or launcher (several GB; D: has ~190 GB free).
- Hardware reality check (this laptop: RTX 4050 6 GB, 16 GB RAM, often under 5 GB free): MetaHumans are heavy. Plan: use full-quality MetaHumans for cutscenes and close-ups, and lower LODs / fewer on screen in open-world play. Close other apps before using the creator.

## Consent
ASVI (and anyone else) should agree before her face is scanned, uploaded to Epic's cloud, or used in a game. The reference photos stay private in `references/` and must not be committed to a public repository.

## Decision needed from you (pick one path per character)
| Path | You provide | Cost | Likeness |
|---|---|---|---|
| A. Video Identity | A short capture of each person per Epic's take guidelines. **Needs depth data: an iPhone 12 or newer running Epic's free Live Link Face app (TrueDepth camera), or a calibrated stereo head-mounted camera.** Ordinary phone/webcam video is NOT listed by Epic for identity creation; Android is listed for performance capture only, not confirmed for identity. | Free (needs the iPhone) | Best official route |
| B. Photos -> mesh | Several photos per person from different angles (not just one), plus FaceBuilder (paid beyond trial) | Paid | Good if photos are good |
| C. Manual match | Nothing new; sliders in MetaHuman Creator matched by eye to the photos you gave | Free | Approximate resemblance only |

## If you have an iPhone 12 or newer: how to capture (path A, from Epic's guidelines)
Per person, in the Live Link Face app, same iPhone for both people if possible:
1. Even, soft, frontal light on the face; no strong shadows, no backlight. Plain background that contrasts with the face and clothing.
2. Phone on a tripod or stable stand, slightly below the face and angled up a little, face fills the frame, only one person in frame.
3. No glasses, hat, mask or hair covering the face; light stubble at most; no heavy makeup; no piercings in the face.
4. Takes: (a) **Neutral** - relaxed, lips closed, teeth touching but not clenched, eyes open and forward; (b) **Left** and (c) **Right** view - turn the head about 30 degrees each way, both eyes still visible; (d) **Teeth** (optional but recommended) - normal bite, lips slightly parted to show teeth, rest of face neutral.
5. Epic gives no take length; short takes are fine (iPhone default is roughly 170 MB per minute).
6. Copy the takes to this PC. Claude can then set up the Unreal side (Live Link Hub ingest, MetaHuman Identity asset). You sign in to Epic, because the Identity Solve and Auto-Rig steps run in Epic's cloud.

## Hardware warning from Epic's MetaHuman Animator requirements
Epic recommends 16 physical CPU cores, 32 GB RAM and an RTX 3070-class GPU with 8 GB VRAM. This laptop has 10 cores, 16 GB RAM and 6 GB VRAM, so expect slow or failing local steps; close all other apps first. The solve and auto-rig run in Epic's cloud, which helps, but this is not guaranteed to be smooth.

## Steps once a path is chosen (Claude can prepare the project; you do the sign-in and approvals)
1. Open the project in Unreal Editor (plugins `MetaHumanCharacter` and `MetaHuman` are already enabled for the editor).
2. Sign in to your Epic account when asked. Accept the MetaHuman terms yourself.
3. Install MetaHuman Core Data when prompted.
4. Create a MetaHuman Character asset; for paths A/B use Conform from Identity / Mesh to MetaHuman; for path C adjust by hand.
5. Download the finished character through Quixel Bridge/Fab into the project; Claude then wires it to `ATMCharacter` (replacing the mannequin) and adds clothing meshes so the wardrobe changes what is drawn.

## Sources
- Epic: creating a character, prerequisites - https://dev.epicgames.com/documentation/en-us/metahuman/creating-a-character
- Epic: MetaHuman 5.8 release notes - https://dev.epicgames.com/documentation/metahuman/metahuman-5-8-release-notes-in-unreal-engine
- Epic: Identity from video footage - https://dev.epicgames.com/documentation/metahuman/from-video-footage
- Epic: Identity take guidelines - https://dev.epicgames.com/documentation/metahuman/metahuman-animator-identity-take-guidelines-in-unreal-engine
- Epic explainer on digital humans - https://www.unrealengine.com/explainers/digital-humans/how-do-you-create-a-digital-human
- Community post, FaceBuilder + Mesh to MetaHuman - https://forums.unrealengine.com/t/creating-metahumans-from-photos-with-facebuilder/621603
