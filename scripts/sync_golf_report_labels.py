"""Keep the self-contained scanned report's labels identical to the device export."""
import json
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent
source = (root / 'src/golf/GolfExportStrings.cpp').read_text()
english = {}
for line in (root / 'lib/I18n/translations/english.yaml').read_text().splitlines():
    if line.startswith('STR_GOLF_EXPORT_'):
        key, value = line.split(':', 1)
        english[key] = json.loads(value.strip())
labels = {name: english[key] for name, key in re.findall(
    r'case GolfExportLabel::(\w+):\s*return tr\((STR_\w+)\);', source)}
block = '// BEGIN DEVICE EXPORT LABELS\n  const L = ' + json.dumps(labels, ensure_ascii=False, indent=2) + ';\n  // END DEVICE EXPORT LABELS'
path = root / 'site/r/index.html'
page = path.read_text()
updated = re.sub(r'// BEGIN DEVICE EXPORT LABELS[\s\S]*?// END DEVICE EXPORT LABELS', lambda _: block, page)
if updated == page:
    pass
elif '--check' in sys.argv:
    raise SystemExit('Scanned report labels differ from GolfExportStrings/english.yaml; run scripts/sync_golf_report_labels.py')
else:
    path.write_text(updated)
if '// BEGIN DEVICE EXPORT LABELS' not in page:
    raise SystemExit('Missing inline label marker')
