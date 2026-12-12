// Run from web/ after changes to the pin map or wiring blocks.
import { chromium } from "@playwright/test";
import { readFileSync } from "node:fs";
const svg = readFileSync("../docs/pin-map.svg", "utf8");
const guide = readFileSync("../docs/WIRING.md", "utf8");
const blocks = Array.from(
  guide.matchAll(/\x60{3}text\r?\n([\s\S]*?)\x60{3}/g),
  (m) => m[1],
);
if (blocks.length !== 2) throw Error("Expected two wiring diagrams");
const browser = await chromium.launch({ channel: "chrome" });
const page = await browser.newPage({ viewport: { width: 794, height: 1123 } });
await page.setContent(`<!doctype html><meta charset="utf-8"><style>
@page{size:A4;margin:0}body{margin:0;color:#14323b;font:16px/1.45 Arial}
section{padding:10mm;break-after:page}section:last-child{break-after:auto}
svg{width:100%;height:auto}h1{font-size:28px;margin:0 0 16px}
h2{font-size:20px;color:#086655;margin-top:24px}
pre{font:15px/1.6 Consolas,monospace;background:#eff5f3;padding:16px;border-radius:10px}
aside{background:#ffefd7;border-left:5px solid #bc5230;padding:12px}
footer{font-size:13px;border-top:1px solid #acc;padding-top:10px;margin-top:20px}
</style><section>
<h1>Christmas train · Bench sheet &nbsp; / &nbsp; 1</h1>
${svg}
<aside>Remove USB and unplug the battery before wiring. Compare the labels on the actual module. Leave all NC holes empty. Keep the motor and speaker disconnected for first power checks.</aside>
<h2>Before switching on</h2>
<p>□ Check JST polarity with a meter. &nbsp; □ Check that VM and 3V3 are separate.<br>
□ Fit 10 kΩ from STBY to GND. &nbsp; □ Fit 10 kΩ from D10 to GND.<br>
□ Fit 100 µF (positive to VM) and 100 nF across VM and GND.<br>
□ Attach antenna. &nbsp; □ Keep the battery clear of sharp metal and heat.</p>
<footer>Nephim / xmas-train-upgrade &nbsp; · &nbsp; Read docs/WIRING.md before applying power.</footer></section>
<section><h1>Power and loads &nbsp; / &nbsp; 2</h1>
<h2>DPST switch · two isolated poles</h2>
<pre>${blocks[0]}</pre>
<p>OFF leaves the pack connected to the XIAO for USB-C charging. Look for its red charge LED. Disconnect USB before RUN. Unplug JST for storage.</p>
<h2>Voltage sense, lamp, motor and sound</h2>
<pre>${blocks[1]}</pre>
<aside>Never ground either motor or speaker lead. The pack limit is 1.2 A for the whole train. Check startup current and temperature with wheels lifted.</aside>
<h2>Meter readings &nbsp; / &nbsp; RUN</h2>
<p>Pack ______ V &nbsp; VM ______ V (pack) &nbsp; D0 ______ V (half VM) &nbsp; D10 ______ V (3.3)<br>
BLE ______ mV &nbsp; Motor startup ______ A &nbsp; Total running ______ A</p>
<footer>https://github.com/Nephim/xmas-train-upgrade/blob/main/docs/WIRING.md</footer></section>`);
await page.pdf({
  path: "../docs/bench-sheet.pdf",
  preferCSSPageSize: true,
  scale: 0.92,
  printBackground: true,
});
await browser.close();
const pages=readFileSync("../docs/bench-sheet.pdf","latin1").match(/\/Type \/Page\b/g);
if (pages?.length!==2) throw Error("Expected two A4 sheets");
