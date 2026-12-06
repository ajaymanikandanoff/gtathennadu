# Tamil review guide (for a fluent Tamil speaker)

All the Tamil in the game was written by an AI assistant, not by a Tamil speaker. It has never been checked. This guide explains how to check it.

## What to do
1. Open `Tamil_Review.csv` in Excel or Google Sheets (import it as UTF-8).
2. Read the English column, then the "Tamil (current)" column. It has 707 rows, but only 614 different Tamil texts; rows marked "same Tamil as ..." in the last column repeat a line you already saw, so judge them once.
3. If a Tamil line is wrong or unnatural, write the better line in "Corrected Tamil". Leave the cell empty if the line is fine. Use "Comment" for anything you want to tell the developer (for example "too formal for a tea-stall owner").
4. Send the file back. The developer runs `tools/tamil_review_import.py` to put your corrections into the game. The tool refuses to overwrite a line that has changed since the sheet was made.

Do not change the ID, File, Where, Speaker, English or "Tamil (current)" columns. Please keep one line per cell and no line breaks.

## What to look for
- **Meaning:** does the Tamil say what the English subtitle says?
- **Natural spoken Tamil:** the game uses colloquial spoken Tamil (for example "பண்றேன்", "வராங்க", "-ல" for "-இல்"). It is a story about people in southern Tamil Nadu (Tenkasi, Madurai, Tirunelveli, Kanyakumari). Does it sound like a real person from there? Is the regional flavour acceptable?
- **Politeness (நீ / நீங்க):** is each speaker's way of addressing AJAY correct for their age and relationship? The assistant may have been inconsistent.
- **Spelling and grammar,** including the endings added to the new names (for example "விஷ்வாவுக்கு", "மூக்கையனோட", "டாக்டர் திவாகருக்கு").
- **Names:** see the table below. Tell the developer if you prefer another spelling.
- **Length:** subtitles are shown on two lines; lines flagged "long line" in the sheet may need shortening.
- **Tone:** Doom should sound cold and calm, Sheru Bhai friendly, Modi warm and no-nonsense, Mookaiyan polished.

## Names and their Tamil spelling (also in `docs/13_Character_Names.md`)
| English | Tamil used |
|---|---|
| AJAY / ASVI | அஜய் / ஆஸ்வி |
| AFI (girl, tailor, supporting character, new 2026-12-06) | அஃபி (my draft spelling; please confirm) |
| AC (boy, survey-office assistant, new 2026-12-06) | ஏசி (my draft spelling; please confirm) |
| Sheru Bhai | ஷேரு |
| Thaluk Pulak Thallaki Mama | மாமா |
| Modi | மோடி |
| Captain Dhoni | (the dialogue says கேப்டன்) |
| Clerk Munisaami | முனிசாமி |
| Aadithya | ஆதித்யா |
| Kaviya | காவியா |
| Manager Vishwa | விஷ்வா |
| Clerk Balan | பாலன் |
| Prabakar | பிரபாகர் |
| Shyam | ஷ்யாம் |
| Nurse Raakamma | ராகம்மா |
| Akilesh | அகிலேஷ் |
| Prof. Gold King | கோல்ட் கிங் |
| Billa Ram | பில்லா ராம் ("நம்ம தான்!" is his closing line) |
| Aandi Karuppan | ஆண்டி கருப்பன் |
| Sister Mahi | மகி |
| Dr. Diwakar | டாக்டர் திவாகர் |
| Arunachalam | அருணாசலம் |
| Mookaiyan | மூக்கையன் |
| Jill / Jung / Jak | ஜில் / ஜங் / ஜாக் |
| Doom | டூம் |
| Rocky (the German Shepherd) | ராக்கி |
| Veerankulam / Kadalpuram | வீராங்குளம் / கடற்புரம் (fictional places) |

## What this review does not cover
The menus, the phone and the HUD are in English, except one Tamil word in the program code: "விளையாடு" under PLAY on the title screen (`Source/ThenMann/UI/TMStartScreenWidget.cpp`). Please check that word too. There is no voice acting yet. The English subtitles are written by the assistant too, and are welcome to be corrected in the same sheet's "Comment" column.
