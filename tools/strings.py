"""Lists every translatable English string in src/, and with a catalog
argument, the ones that catalog is missing. Used to keep src/i18n complete."""
import json, re, sys, pathlib
root = pathlib.Path(__file__).resolve().parent.parent / "src"
patterns = [r'qsTr\("((?:[^"\\]|\\.)*)"', r'\btr\("((?:[^"\\]|\\.)*)"',
            r'translate\("\w+",\s*"((?:[^"\\]|\\.)*)"', r'QT_TRANSLATE_NOOP\("\w+",\s*"((?:[^"\\]|\\.)*)"',
            r'\bU\(\d,\s*"((?:[^"\\]|\\.)*)"', r'\bE\("((?:[^"\\]|\\.)*)"']
found = set()
for f in list(root.glob("*.cpp")) + list(root.glob("*.qml")):
    text = f.read_text()
    for p in patterns:
        for m in re.findall(p, text):
            found.add(m.encode().decode("unicode_escape") if "\\" in m else m)
found.discard("%1 years ago %2")
if len(sys.argv) > 1:
    catalog = json.load(open(sys.argv[1]))
    missing = sorted(found - set(catalog))
    extra = sorted(set(catalog) - found)
    print("missing:", json.dumps(missing, indent=1, ensure_ascii=False))
    print("unused:", json.dumps(extra, indent=1, ensure_ascii=False))
    sys.exit(1 if missing else 0)
print(json.dumps(sorted(found), indent=1, ensure_ascii=False))
