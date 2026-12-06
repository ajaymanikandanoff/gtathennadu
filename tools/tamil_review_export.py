"""Exports every Tamil string in the game (dialogue lines, decision prompts and answers, tea-shop text) next to its English
into a spreadsheet-friendly CSV for a native Tamil speaker to review.

Usage:  python -I -X utf8 tools/tamil_review_export.py [--root D:/projects/ThenMann/Game] [--out docs/review/Tamil_Review.csv]

The ID of a row is  <file>#<n>  where n is the position of the Tamil string in that file. tamil_review_import.py uses it, and also
refuses to change a row whose "Tamil (current)" no longer matches the file (so an old sheet can never overwrite newer text).
Open the CSV in Excel or Google Sheets (File > Import, UTF-8). Fill in "Corrected Tamil" only where something needs changing.
"""
import csv, glob, json, os, re, sys

TAMIL_KEYS = ('tamil', 'promptTamil')
LATIN = re.compile(r'[A-Za-z]{2,}')
STR = r'"((?:[^"\\]|\\.)*)"'
TOK = re.compile(r'"(?:tamil|promptTamil)"\s*:\s*' + STR)


def walk(o, path, out):
    if isinstance(o, dict):
        for k, v in o.items():
            if k in TAMIL_KEYS and isinstance(v, str):
                eng = o.get('english') or o.get('prompt') or o.get('label') or ''
                out.append((path + [k], v, eng, o.get('speaker', '')))
            else:
                walk(v, path + [k], out)
    elif isinstance(o, list):
        for i, v in enumerate(o):
            walk(v, path + [i], out)


def where(path):
    """A short human label: the scene, or the mission decision, the line sits in."""
    p = [str(x) for x in path]
    if 'scenes' in p:
        return 'scene ' + p[p.index('scenes') + 1]
    if 'missions' in p:
        i = p.index('missions')
        return 'decision in mission #%s (%s)' % (p[i + 1], p[-2] if p[-2] != 'choice' else 'prompt')
    return '/'.join(p[:-1])


def flags(t):
    f = []
    m = LATIN.findall(t)
    if m:
        f.append('English letters: ' + ', '.join(sorted(set(m))))
    if len(t) > 140:
        f.append('long line (%d chars)' % len(t))
    if '  ' in t:
        f.append('double space')
    if t != t.strip():
        f.append('space at the edge')
    return '; '.join(f)


def main():
    root = r'D:\projects\ThenMann\Game'
    out_path = None
    a = sys.argv[1:]
    if '--root' in a: root = a[a.index('--root') + 1]
    out_path = a[a.index('--out') + 1] if '--out' in a else os.path.join(root, 'docs', 'review', 'Tamil_Review.csv')
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    rows = []
    first_seen = {}
    for f in sorted(glob.glob(os.path.join(root, 'Content', '**', '*.json'), recursive=True)):
        raw = open(f, encoding='utf-8', newline='').read()
        found = []
        walk(json.loads(raw), [], found)
        if not found:
            continue
        in_text = [json.loads('"' + m.group(1) + '"') for m in TOK.finditer(raw)]
        assert in_text == [x[1] for x in found], f   # the text order and the JSON order agree (the importer relies on it)
        rel = os.path.relpath(f, os.path.join(root, 'Content')).replace('\\', '/')
        for n, (path, tamil, eng, spk) in enumerate(found):
            fl = flags(tamil)
            if tamil in first_seen:   # the same Tamil text appears again: the reviewer only needs to judge it once
                fl = (fl + '; ' if fl else '') + 'same Tamil as ' + first_seen[tamil]
            else:
                first_seen[tamil] = rel + '#' + str(n)
            rows.append([rel + '#' + str(n), rel, where(path), spk, eng, tamil, '', '', fl])
    with open(out_path, 'w', encoding='utf-8-sig', newline='') as fh:
        w = csv.writer(fh)
        w.writerow(['ID', 'File', 'Where', 'Speaker', 'English (subtitle)', 'Tamil (current)', 'Corrected Tamil', 'Comment', 'Auto flag'])
        w.writerows(rows)
    print('wrote %d rows (%d different Tamil texts) to %s; %d rows have an auto flag' % (len(rows), len(first_seen), out_path, sum(1 for r in rows if r[8])))


if __name__ == '__main__':
    main()
