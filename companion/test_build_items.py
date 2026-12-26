import json
from pathlib import Path
import tempfile
import unittest

from build_items import generate


class BuildItemsTests(unittest.TestCase):
    def test_only_documented_sources_and_deterministic_escaping(self):
        with tempfile.TemporaryDirectory() as folder:
            source, out = Path(folder) / "fixture.json", Path(folder) / "items.h"
            source.write_text(json.dumps({"items": [
                {"id": 2, "name": 'Quote " Π', "availability": {"status": "unknown", "text": "never guess"}},
                {"id": 1, "name": "Fixture", "availability": {"status": "source-known", "text": "Fixture quest"}},
            ]}))
            generate(source, out)
            first = out.read_bytes()
            generate(source, out)
            self.assertEqual(first, out.read_bytes())
            text = first.decode("ascii")
            self.assertLess(text.index("{1,"), text.index("{2,"))
            self.assertIn('"' + ''.join('\\%03o' % b for b in b"Fixture quest") + '"', text)
            origins = Path(folder) / "item-sources.json"
            origins.write_text(json.dumps({"2": "Drops from: Fixture boss"}))
            generate(source, out)
            self.assertIn(''.join('\\%03o' % b for b in b"Drops from: Fixture boss"), out.read_text())
            self.assertNotIn(''.join('\\%03o' % b for b in b"never guess"), text)


if __name__ == "__main__":
    unittest.main()
