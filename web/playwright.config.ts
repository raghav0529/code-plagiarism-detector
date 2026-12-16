import { tmpdir } from "node:os";
import { join } from "node:path";
import { defineConfig } from "@playwright/test";

// Serves the built site through FastAPI, on its own port and a throwaway database.
// Build first: npm run build. Uses the Chrome already installed, no browser download.
const python = process.platform === "win32" ? "backend\\.venv\\Scripts\\python.exe" : "backend/.venv/bin/python";

export default defineConfig({
  testDir: "e2e",
  use: { baseURL: "http://127.0.0.1:8011", channel: "chrome" },
  projects: [
    { name: "laptop", use: { viewport: { width: 1366, height: 800 } } },
    { name: "phone", use: { viewport: { width: 402, height: 874 }, hasTouch: true, isMobile: true } },
  ],
  workers: 1,
  webServer: {
    command: `${python} -m uvicorn app.main:app --app-dir backend --host 127.0.0.1 --port 8011`,
    cwd: "..",
    url: "http://127.0.0.1:8011/api/limits",
    env: { CPD_DB: join(tmpdir(), `cpd-e2e-${Date.now()}.db`) },
    reuseExistingServer: false,
  },
});
