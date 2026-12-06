# 03 – Character Bible (v0.1)
Names are compulsory: AJAY, ASVI, AFI. Everyone else below is **fictional** unless the user supplies real-person details. Items marked ❓ need user input.

## Main
**AJAY** – Playable lead. Funny, curious, brave, impulsive, loves vehicles. Light crush on ASVI (shy reactions, teasing). Pixel-style phone. Default: casual shirt + jeans. Face/hair from reference photo ❓(photo needed).
**ASVI** – Independent, sharp, caring, teases AJAY. Own ambition and storyline (research/journalism-minded). Realme-style phone. Default: casual top + jeans. Face from reference photo ❓.
**AFI** – OWNER DECISION (2026-12-06): a girl, a supporting story character like Sheru Bhai, NOT playable. Built as: AJAY's and ASVI's close friend in Tenkasi who runs her late father's tailoring shop ("Afi Tailors", near the tea stall) on a plot Sri Vengai Developers wants to buy; Nurse Raakamma is her cousin. The tailoring-shop idea, her sharp teasing humour and the cousin link are MY story choices (the owner gave only "girl, support, story character"); tell me to change them. Photo/look still needed (last phase).
**AC** – OWNER DECISION (2026-12-06): a boy, a friendly ally, a story character with the name "AC" (what AC stands for is not decided). Built as: a shy drawing assistant at the Tenkasi survey office beside the Old Bus Stand, the only honest face there; he proves the survey stone SV-114 is not in the register. The job, the personality and the plot role are MY choices, to be changed on request.
**Sheru Bhai** – ❓ role needed. Placeholder: street-smart garage/vehicle mentor with a big heart; recurring in vehicle missions.
**Thaluk Pulak Thallaki Mama** – ❓ role needed. Placeholder: comic village elder whose field is the first land-grab target; loved by everyone; full name always used.

## Original supporting cast (14)
| # | Name | Role | Voice/personality | Link |
|---|---|---|---|---|
| 1 | Dhoni | Childhood friend, mechanic's apprentice | jokey, loyal | AJAY |
| 2 | Meenakshi "Meenu" | College friend, photography club | cheerful, nosy | ASVI |
| 3 | Arunachalam | Neighbour, church choir, taxi driver | gentle, wise-cracking | all |
| 4 | Modi | Tea-shop owner, Tenkasi | warm, no-nonsense | AFI |
| 5 | Prof. Gold King | Kalasalingam professor | strict, secretly kind | ASVI |
| 6 | Dinesh | Comic college senior, "fan club president" | loud, dramatic | AJAY |
| 7 | Prabakar | Auto-rickshaw driver, Tirunelveli | talkative, knows every road | AJAY |
| 8 | Sister Mahi | Coastal school teacher, Kanyakumari | calm, determined | ASVI |
| 9 | Velusamy | Vellimalai farmer/panchayat head | proud, stubborn | Thaluk Mama |
| 10 | Kaviya | Madurai journalist (ally) | fast, sceptical | ASVI |
| 11 | Munisaami | Records-office clerk (nervous informant) | anxious, funny | AJAY |
| 12 | Mookaiyan | Developer front man (antagonist) | polished, persuasive | all |
| 13 | K. Akilesh | Corrupt deputy collector | smooth, threatening | story |
| 14 | Raakamma | Hospital nurse, Tirunelveli, AFI's cousin | steady, caring | AFI |

## Mookaiyan's crew and the pet (added on the user's request, 2026-12-05)
| Name | Role | Where it exists in the game now |
|---|---|---|
| Jill | Mookaiyan's henchman, the talker | NPC at Sunrise Point (Ch. 7) and the Tenkasi festival (Ch. 8), one short line each |
| Jung | Mookaiyan's henchman, counts the money | same |
| Jak | Mookaiyan's henchman, the muscle | same |
| Doom | Mookaiyan's MAIN boss; Mookaiyan answers to him | only mentioned by name (Jak at Sunrise Point, Jung and Jak at the festival). Never appears. His look, role and the ending link are not designed yet |
| Rocky | The pet German Shepherd | only mentioned (festival arrival, True Friendship ending). No dog model, animation or companion behaviour exists yet |

Billa Ram (the Veerankulam lorry driver) ends his lines with his signature "Namma dhaan!" (நம்ம தான்!). That is my reading of the request "namma dhaan dialogue at the last"; tell me if you meant a different line.

Each gets: face design, outfits, voice profile, relationship values, 1 side-mission arc, progression stages (strangers → friend → confidant).

## Relationship database fields
`FriendshipScore, TrustScore, Familiarity, StoryHistory[], SharedMissions[], KeyConversations[], Choices[]` stored per character pair (AJAY↔X, ASVI↔X, AFI↔X) and saved.

## Identity pipeline (honest note)
A photo does not become a 3D face automatically. Plan: MetaHuman Creator mesh-from-photo / Mesh-to-MetaHuman, hand-tuned in Blender, texture reference via Krita; verified side-by-side against photos. Concept images are not counted as implemented characters.
