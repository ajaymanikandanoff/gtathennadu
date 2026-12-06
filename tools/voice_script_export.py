"""Exports the voice-recording script: every spoken dialogue line with a stable file name, grouped by speaker.

Usage:  python -I -X utf8 tools/voice_script_export.py [--root D:/projects/ThenMann/Game] [--out docs/voice/Voice_Script.csv]

Line ID  = VO_<chapter file>_<scene>_<line number>  (for example VO_chapter7_Varman_Meet_00). The ID depends only on the scene name and the
position of the line, so it does not change when the Tamil text is corrected after the native-speaker review. Record AFTER that review.
Identical Tamil text used in several scenes is listed once per scene (the "Same take as" column names the first one, so one recording can
be reused). Decision answers (the choice screens) are not voiced; only the lines in the "scenes" tables are.
The seconds are an ESTIMATE (about 13 Tamil characters per second), not a measurement.
"""
import csv, glob, json, os, sys

CHARS_PER_SEC = 13.0


def main():
    a = sys.argv[1:]
    root = a[a.index('--root') + 1] if '--root' in a else r'D:\projects\ThenMann\Game'
    out = a[a.index('--out') + 1] if '--out' in a else os.path.join(root, 'docs', 'voice', 'Voice_Script.csv')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    rows, first = [], {}
    for f in sorted(glob.glob(os.path.join(root, 'Content', 'Dialogue', '*.json'))):
        name = os.path.splitext(os.path.basename(f))[0]
        d = json.load(open(f, encoding='utf-8'))
        for scene, sc in d.get('scenes', {}).items():
            for i, ln in enumerate(sc.get('lines', [])):
                ta = ln.get('tamil', '')
                lid = 'VO_%s_%s_%02d' % (name, scene, i)
                same = first.get(ta, '')
                first.setdefault(ta, lid)
                rows.append([lid, ln.get('speaker', '') or '(none)', name, scene, ta, ln.get('english', ''), len(ta), round(len(ta) / CHARS_PER_SEC, 1), same, ''])
    rows.sort(key=lambda r: (r[1] != 'AJAY', r[1], r[2], r[3], r[0]))
    with open(out, 'w', encoding='utf-8-sig', newline='') as fh:
        w = csv.writer(fh)
        w.writerow(['Line ID', 'Speaker', 'File', 'Scene', 'Tamil', 'English', 'Chars', 'Est. seconds', 'Same take as', 'Direction (tone, emotion)'])
        w.writerows(rows)
    uniq = [r for r in rows if not r[8]]
    per = {}
    for r in uniq:
        per.setdefault(r[1], [0, 0.0]); per[r[1]][0] += 1; per[r[1]][1] += r[7]
    print('%d lines, %d different takes, about %.0f minutes (estimate), %d speakers -> %s' % (len(rows), len(uniq), sum(r[7] for r in uniq) / 60.0, len(per), out))
    for s, (n, sec) in sorted(per.items(), key=lambda x: -x[1][1]):
        print('  %-28s %4d takes  %5.1f min' % (s, n, sec / 60.0))


if __name__ == '__main__':
    main()
