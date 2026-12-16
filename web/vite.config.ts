import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";

export default defineConfig({
  plugins: [react()],
  server: {
    port: 5173,
    strictPort: true,
    // Keep the original Host header: the API only accepts requests from its own site.
    proxy: { "/api": { target: "http://127.0.0.1:8001", changeOrigin: false } },
  },
});
