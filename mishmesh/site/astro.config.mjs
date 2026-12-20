import { defineConfig } from 'astro/config';

// Pages serves the site under the repo name. SITE_BASE=/ builds it for a domain root.
export default defineConfig({
  site: 'https://burakcan.github.io',
  base: process.env.SITE_BASE ?? '/MeshCore-mishmesh',
  build: { format: 'file' },
  devToolbar: { enabled: false },
  // Both are only imported on demand, and finding them late makes the dev server reload the page.
  vite: { optimizeDeps: { include: ['esptool-js', 'fflate'] } },
});
