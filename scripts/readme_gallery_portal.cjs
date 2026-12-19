// Captures the simulator's web portal for the README gallery (scripts/readme_gallery.py).
// Usage: node scripts/readme_gallery_portal.cjs <portal base URL> <output PNG>
// Opens the portal's Overview page and saves it.
const { chromium } = require('playwright');

(async () => {
  const [base, out] = process.argv.slice(2);
  if (!base || !out) {
    console.error('usage: readme_gallery_portal.cjs <portal URL> <output.png>');
    process.exit(2);
  }
  const browser = await chromium.launch();
  try {
    const page = await browser.newPage({ viewport: { width: 1100, height: 900 }, deviceScaleFactor: 1 });
    await page.goto(`${base}/`, { waitUntil: 'networkidle' });
    await page.waitForTimeout(500);
    await page.screenshot({ path: out, fullPage: true });
  } finally {
    await browser.close();
  }
})();
