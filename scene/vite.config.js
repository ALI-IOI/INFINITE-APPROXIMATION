// Builds src/main.js and three.js into one ES module, ../web/serpent.js, which web/app.js imports when the page can show 3D.
import { defineConfig } from "vite";
export default defineConfig({
  build: {
    outDir: "../web", emptyOutDir: false, target: "es2022",
    lib: { entry: "src/main.js", formats: ["es"], fileName: () => "serpent.js" },
    rolldownOptions: { output: { minify: true, postBanner: "/* Built from scene/ (npm run build). Includes three.js 0.188.0, @license MIT, Copyright 2010-2026 three.js authors */" } },
  },
});
