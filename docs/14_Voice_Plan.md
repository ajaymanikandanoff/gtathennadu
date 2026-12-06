# 14 - Voice plan

Status (2026-12-06): the playback side is BUILT and tested; there are NO recordings yet. Every line is still a Tamil subtitle with an English subtitle under it. Nothing has been downloaded, installed or paid for, and no AI voice has been generated.

What exists in the game now:
- `UTMVoiceSubsystem` plays `/Game/Audio/Voice/<chapter file>/<line ID>` when a scene line starts; the subtitle waits for the recording if it is longer than 5.2 s; skipping a scene stops the voice; a missing recording is silently a normal subtitle.
- Phone > Settings has "Voices: ON/OFF" and "Voice volume" (100/75/50/25%). These settings are not saved between runs (same as the subtitle switches).
- `tools/import_voice.py` turns a folder `<folder>/<chapter file>/<line ID>.wav` (or .ogg/.flac) into sound assets. Same file name again = replaces the earlier take (how a temporary AI voice is swapped for an actor).
- The headless test checks the line IDs, playing, stopping, voices-off, the 9.6 s subtitle wait (with a 1.2 s test tone registered as a pretend 9 s recording) and the coverage count (`CountVoicedLines`: 1 voiced of all lines, that one being a test registration).
- NOT tested: how it sounds (the headless test runs without sound), loudness, real Tamil recordings, lip sync.

## 1. How much voice is there? (measured from the game data)
`python tools/voice_script_export.py` reads all dialogue scenes (Chapters 1 to 9):

- 622 spoken lines, of which **530 are different takes** (the rest repeat a line used in another scene).
- About **45 minutes of speech**. This is an ESTIMATE (13 Tamil characters per second), not a measurement; real acting is usually slower, so expect 55 to 70 minutes.
- **32 speaker names**. The biggest parts: AJAY (112 takes, about 8 min), Narrator (64), ASVI (54, plus 11 phone lines), Modi (43), Sheru Bhai (35), then 22 small parts with 1 to 22 takes each.
- The choice screens (the answers you click) are not voiced.
- The full script, grouped by speaker with stable file names (for example `VO_chapter7_Varman_Meet_00`), is `docs/voice/Voice_Script.csv`. The file names do not change when the Tamil is corrected.

## 2. Do this first: the Tamil review
Do not record anything until a native speaker has corrected the Tamil (`docs/review/`). Recording wrong or unnatural Tamil costs money to redo, and AI voices read the text exactly as written. This is the real first step of the voice work.

## 3. The four ways to get voices
| Option | Good | Risk or cost | My view |
|---|---|---|---|
| **A. Human voice actors** | Best quality, natural southern accent and emotion, can direct tone | Real money and time; needs casting, studio or a good home mic, and a written agreement that says what the game may do with the recordings | Best for the final game |
| **B. Commercial AI voices (cloud text-to-speech)** | Fast and cheap; easy to redo a line after a script change | Tamil quality varies. A 2026 research preprint found commercial systems still mishandle some Tamil sounds (the "zha" letter), so every line needs a native listener. Licences differ: some plans only allow "videos", not shipped games. I could not confirm the Tamil voices or game terms for Azure, Google or ElevenLabs from my search | Good as temporary voices |
| **C. Open-source model on your PC (for example AI4Bharat Indic Parler-TTS, which lists Tamil)** | Free to run, no per-line cost, private | The licence is shown differently on different pages (Apache 2.0 on Hugging Face, MIT on another site, a "gated" claim on a third); it needs a large download (I must ask you first) and a strong graphics card, and the quality for emotional acting is unproven | Worth a short test, not a final voice |
| **D. Cloning a real person's voice** | - | Only with that person's written consent. I will not clone anyone's voice from a clip without it. | Only if you have such consent |

## 4. What I recommend (a hybrid, in this order)
1. **Tamil review** by a native speaker (already prepared).
2. **Temporary AI voices** for all 530 takes, after the review, so we can test timing, loudness and the whole flow in the game. Marked "temporary" in the file names. Before choosing a service we check its current Tamil voices and its licence for a shipped game, in writing.
3. **Human recording** of the final voices, starting with the main parts (AJAY, ASVI, Narrator, Modi, Sheru), then Mookaiyan, Doom, Balan and Kaviya. The 22 small parts can be shared: about 6 to 8 actors can cover everyone (see section 6).
4. Swap the temporary files for the final files one by one. No code changes needed, because the file names stay the same.

If there is no budget for actors, the temporary AI voices can ship, but only if the licence allows it and a native speaker approves each line. Tell me which way you want to go; it is your decision.

## 5. What was planned for the game (items 1 to 4 are built, see the status above; 5 and 6 are not)
1. **Playback:** when a dialogue line starts, play `Content/Audio/Voice/<chapter>/<line id>`; the subtitle waits for the audio length if it is longer than the usual 5 seconds. Skipping a line (Enter) stops its audio.
2. **Importing:** a script (`tools/import_voice.py`, run in the editor) that turns a folder of WAV files into game sound assets by the line ID. WAV, OGG, FLAC and MP3 can all be imported by Unreal ([Epic: importing audio](https://dev.epicgames.com/documentation/unreal-engine/importing-audio-files?lang=ja)).
3. **Settings:** a "Voice volume" and a "Voices on/off" entry in the phone's Settings app, next to the subtitle switches that already exist. Subtitles stay on by default, because the audio is Tamil and the English line helps non-Tamil players.
4. **Tests:** the headless test reports how many lines have audio ("412 of 530 voiced"), checks every file exists and is not silent, and checks that skipping stops the sound. Missing audio never blocks the game; the line is shown as a subtitle as today.
5. **Mixing:** a voice sound class so music and traffic dip while someone speaks (there is no music in the game yet).
6. **Lip sync (later, with the MetaHuman characters):** the characters are mannequins now, with no mouths, so there is nothing to sync. When the faces exist, Epic's audio-driven facial animation can drive a MetaHuman from a sound file ([Epic docs: audio driven animation](https://dev.epicgames.com/documentation/en-us/metahuman/audio-driven-animation)); the docs say it needs Unreal Engine 5.6 or later (this project is on 5.8) and I would verify it on our project before promising it.

## 6. Suggested casting (so you do not need 32 actors)
| Role group | Parts | Why |
|---|---|---|
| 1 | AJAY | lead, about 8 min |
| 2 | ASVI (also the phone voice) | lead |
| 3 | Narrator | calm storyteller; could also be a small role |
| 4 | Modi, Nurse Raakamma, Sister Mahi | warm adult women |
| 5 | Kaviya | young, quick-speaking woman |
| 6 | Sheru Bhai | friendly, humorous |
| 7 | Mookaiyan | polished, persuasive |
| 8 | Doom | cold, calm and low; a different actor from Mookaiyan |
| 9 | Clerk Balan, Clerk Munisaami, Shyam, Manager Vishwa | nervous office men |
| 10 | Dhoni, Prabakar, Dr. Diwakar, Arunachalam, Aadithya | friendly working men |
| 11 | Mama, Prof. Gold King, Akilesh | older men |
| 12 | Jill, Jung, Jak, Billa Ram, Juvan, Aandi Karuppan, the minor men | rough voices; Billa Ram ends with "Namma dhaan!" |

That is about 12 voices (some actors can double). The number is my planning guess.

## 7. Things I cannot decide or promise
- **Budget and rights:** who is paid, and what the recordings may be used for (this game only, other products, adverts). This needs a written agreement; I am not a lawyer.
- **Which voices sound right:** only a Tamil speaker can judge. I cannot hear or judge Tamil audio quality.
- **Prices:** I have not checked any current prices.
- **Time:** 530 takes with direction and retakes is a real production job for human actors, usually weeks, not days.

## 8. Decisions needed from you
1. Human actors, temporary AI voices first then actors (my recommendation), or AI voices only?
2. Is there a budget, and do you know Tamil voice actors or a recording studio?
3. May I look up and compare the current Tamil voices and licence terms of two or three cloud services (reading only, no accounts, no money)?
4. Should the narrator be voiced, or should the narration stay as text only?
