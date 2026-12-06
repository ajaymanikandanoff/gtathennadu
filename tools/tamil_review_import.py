"""Applies a native speaker's corrections from the review CSV back into the game's JSON files.

Usage:
  python -I -X utf8 tools/tamil_review_import.py docs/review/Tamil_Review.csv            (dry run: reports only)
  python -I -X utf8 tools/tamil_review_import.py docs/review/Tamil_Review.csv --apply     (writes the files)
  add  --root <folder>  to work on another copy of the project.
  add  --propagate      to give every identical Tamil string in the game the same correction (a line repeated in several scenes
                        only needs to be corrected once in the sheet).

Only rows whose "Corrected Tamil" is filled in are touched. A row is skipped (and reported) when its "Tamil (current)" no longer
equals the text in the file, so an outdated sheet cannot overwrite newer lines. Files are edited as text, so their layout does not
change; every file is checked to still be valid JSON with the same number of Tamil strings before it is written.
"""
import csv, glob, json, os, re, sys

STR = r'"((?:[^"\\]|\\.)*)"'
TOK = re.compile(r'("(?:tamil|promptTamil)"\s*:\s*)' + STR)


def main():
    a = sys.argv[1:]
    if not a:
        print(__doc__); return 1
    csv_path = a[0]
    apply = '--apply' in a
    propagate = '--propagate' in a
    root = a[a.index('--root') + 1] if '--root' in a else r'D:\projects\ThenMann\Game'
    changes = {}   # file -> {n: new}
    skipped = []
    with open(csv_path, encoding='utf-8-sig', newline='') as fh:
        for r in csv.DictReader(fh):
            new = (r.get('Corrected Tamil') or '').strip()
            if not new:
                continue
            rel, n = r['ID'].rsplit('#', 1)
            changes.setdefault(rel, {})[int(n)] = (new, r['Tamil (current)'])
    if propagate:   # old text -> new text, then every file is scanned for the same old text
        mapping = {old: new for e in changes.values() for (new, old) in e.values()}
        for f in sorted(glob.glob(os.path.join(root, 'Content', '**', '*.json'), recursive=True)):
            relf = os.path.relpath(f, os.path.join(root, 'Content')).replace(os.sep, '/')
            for n, m in enumerate(TOK.finditer(open(f, encoding='utf-8', newline='').read())):
                cur = json.loads('"' + m.group(2) + '"')
                if cur in mapping and n not in changes.get(relf, {}):
                    changes.setdefault(relf, {})[n] = (mapping[cur], cur)
    total = 0
    for rel, edits in sorted(changes.items()):
        p = os.path.join(root, 'Content', rel)
        raw = open(p, encoding='utf-8', newline='').read()
        matches = list(TOK.finditer(raw))
        pieces, last, done = [], 0, 0
        for n, m in enumerate(matches):
            if n not in edits:
                continue
            new, expected = edits[n]
            cur = json.loads('"' + m.group(2) + '"')
            if cur != expected:
                skipped.append('%s#%d: the file text is not what the sheet says (sheet is out of date); left unchanged' % (rel, n))
                continue
            pieces.append(raw[last:m.start(2) - 1])
            pieces.append(json.dumps(new, ensure_ascii=False))
            last = m.end(2) + 1
            done += 1
        missing = [n for n in edits if n >= len(matches)]
        for n in missing:
            skipped.append('%s#%d: there is no such Tamil string in the file' % (rel, n))
        if not done:
            continue
        out = ''.join(pieces) + raw[last:]
        json.loads(out)   # must still be valid JSON
        assert len(list(TOK.finditer(out))) == len(matches), rel
        total += done
        print('%s: %d correction(s)' % (rel, done))
        if apply:
            open(p, 'w', encoding='utf-8', newline='').write(out)
    for s in skipped:
        print('SKIPPED', s)
    print(('APPLIED %d correction(s).' if apply else 'DRY RUN: %d correction(s) would be applied (add --apply to write).') % total)
    return 0


if __name__ == '__main__':
    sys.exit(main())
