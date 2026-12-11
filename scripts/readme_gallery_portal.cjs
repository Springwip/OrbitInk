// Captures the simulator's web portal for the README gallery (scripts/readme_gallery.py).
// Usage: node scripts/readme_gallery_portal.cjs <portal base URL> <output PNG>
// Opens the Home Screen page, waits for the device-drawn preview, and saves the page.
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
    await page.goto(`${base}/home-pages`, { waitUntil: 'networkidle' });
    // The preview is a BMP the firmware renders on request; wait until it has decoded.
    await page.waitForFunction(
      () => [...document.images].some((img) => img.complete && img.naturalWidth > 200 && img.src.startsWith('blob:')),
      null,
      { timeout: 30000 },
    ).catch(() => console.error('no rendered preview found; capturing the page as it is'));
    await page.waitForTimeout(500);
    await page.screenshot({ path: out, fullPage: true });
  } finally {
    await browser.close();
  }
})();
