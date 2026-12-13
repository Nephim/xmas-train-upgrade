import { defineConfig } from "@playwright/test";
export default defineConfig({
  webServer: [
    {
      command: "npm run dev -- --host 127.0.0.1 --port 5187 --strictPort",
      url: "http://127.0.0.1:5187",
    },
    {
      command: "npx vite preview --host 127.0.0.1 --port 5188 --strictPort",
      url: "http://127.0.0.1:5188",
    },
  ],
  use: {
    baseURL: "http://127.0.0.1:5187",
    channel: "chrome",
    launchOptions: { args: ["--enable-unsafe-swiftshader"] },
  },
});
