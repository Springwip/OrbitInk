"""Each entry of the web portal's side menu opens its own page.

The menu once sent Diagnostics to an anchor of the Overview ("/#diagnostics"), so the two
entries showed the same page. This checks the shared template: every menu link names a
distinct path with no anchor, the firmware serves each path, each page marks its own entry
as the current one, and the Overview no longer carries the Diagnostics card.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = (ROOT / "web" / "templates" / "base.html").read_text(encoding="utf-8")
SERVER = (ROOT / "src" / "network" / "CrossPointWebServer.cpp").read_text(encoding="utf-8")
BUILD = (ROOT / "scripts" / "build_web.py").read_text(encoding="utf-8")


def menu_links():
    nav = BASE[BASE.index('<div class="nav-list"'):BASE.index("</nav>")]
    return re.findall(r'<a href="([^"]+)"(\{\{ (cls_\w+) \}\})?', nav)


class PortalMenu(unittest.TestCase):
    def test_each_entry_opens_its_own_page(self):
        links = menu_links()
        self.assertGreaterEqual(len(links), 6)
        paths = [href for href, _, _ in links]
        for href in paths:
            self.assertNotIn("#", href, f"menu entry {href} is an anchor, not a page")
        self.assertEqual(len(paths), len(set(paths)), f"two menu entries open the same page: {paths}")

    def test_firmware_serves_each_entry(self):
        for href, _, _ in menu_links():
            self.assertIn(f'server->on("{href}", HTTP_GET', SERVER, f"no route for menu entry {href}")

    def test_each_entry_can_be_marked_current(self):
        for href, _, marker in menu_links():
            self.assertTrue(marker, f"menu entry {href} is never marked as the current page")
            self.assertIn(f'"{marker}": ""', BUILD, f"build_web.py does not fill {marker}")

    def test_overview_no_longer_holds_diagnostics(self):
        home = (ROOT / "web" / "pages" / "home.html").read_text(encoding="utf-8")
        diagnostics = (ROOT / "web" / "pages" / "diagnostics.html").read_text(encoding="utf-8")
        self.assertNotIn('id="diagnostics"', home)
        self.assertIn('id="diagnostics-rows"', diagnostics)


if __name__ == "__main__":
    unittest.main()
