// From web/, run node print-wiring.mjs after editing the installation sheets.
import { chromium } from "@playwright/test";
import { readFileSync } from "node:fs";

const sheets = ["mod", "complete", "install"].map((file) =>
  readFileSync(`../docs/${file}.svg`, "utf8"),
);
const browser = await chromium.launch({ channel: "chrome" });
try {
  const page = await browser.newPage({ viewport: { width: 1440, height: 990 } });
  if (process.argv.includes("--preview")) {
    for (const [i, svg] of sheets.entries()) {
      await page.setContent('<style>body{margin:0}</style>' + svg);
      await page.screenshot({path: `../.local/sheet-${i}.png`});
    }
  }
  await page.setContent(`<!doctype html><meta charset="utf-8"><style>
    @page {size:A4 landscape;margin:7mm}
    body {margin:0}
    svg {display:block;width:100%;height:auto;break-inside:avoid}
    svg + svg {break-before:page}
  </style>${sheets.join("")}`);
  const pdf = await page.pdf({
    path: "../docs/bench-sheet.pdf",
    preferCSSPageSize: true,
    printBackground: true,
  });
  const pages = pdf.toString("latin1").match(/\/Type \/Page\b/g);
  if (pages?.length !== sheets.length) throw Error("Expected one A4 page per sheet");
} finally {
  await browser.close();
}
