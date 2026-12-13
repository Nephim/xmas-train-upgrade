import { test, expect } from "@playwright/test";
test("cab sends commands, renders only reported drive and clears on disconnect", async ({
  page,
}) => {
  const errors: string[] = [];
  page.on("pageerror", (e) => errors.push(e.message));
  await page.addInitScript(() => {
    const mock = window as any;
    mock.writes = [];
    const d = new EventTarget() as any;
    const chars = ["beb5", "1c95", "d8de", "a898"].map((prefix, i) => {
      const c = new EventTarget() as any;
      c.prefix = prefix;
      c.startNotifications = async () => c;
      c.readValue = async () =>
        new DataView(
          (i === 1
            ? Uint8Array.of(30, 50, 2, 80)
            : Uint8Array.of(0, 75, 160, 15, 0, 0)
          ).buffer,
        );
      c.writeValueWithResponse = async (b: Uint8Array) =>
        mock.writes.push([i, ...b]);
      return c;
    });
    mock.report = (speed: number) => {
      const c = chars[3];
      c.value = new DataView(Uint8Array.of(speed, 75, 160, 15, 255, 2).buffer);
      c.dispatchEvent(new Event("characteristicvaluechanged"));
    };
    d.gatt = {
      connect: async () => ({
        getPrimaryService: async () => ({
          getCharacteristic: async (id: string) =>
            chars.find((c) => id.startsWith(c.prefix)),
        }),
      }),
      disconnect: () => {},
    };
    Object.defineProperty(navigator, "bluetooth", {
      value: { requestDevice: async () => d },
    });
  });
  await page.goto("/");
  const throttle = page.getByRole("slider", { name: "Throttle" });
  await expect(throttle).toBeDisabled();
  await expect
    .poll(() => page.locator("canvas").evaluate((c: any) => c.width))
    .toBeGreaterThan(300);
  await page.screenshot({ path: "test-results/cab.png", fullPage: true });
  await page.setViewportSize({ width: 375, height: 812 });
  expect(
    await page.evaluate(() => document.documentElement.scrollWidth),
  ).toBeLessThanOrEqual(375);
  await page.getByText("Connect", { exact: true }).click();
  await expect(throttle).toBeEnabled();
  await throttle.press("End");
  const writes = () => page.evaluate(() => (window as any).writes);
  await expect.poll(writes).toContainEqual([0, 80, 0]);
  await expect(page.locator("strong")).toHaveText("0%");
  await page.evaluate(() => (window as any).report(-35));
  await expect(page.locator("strong")).toHaveText("-35%");
  await page.getByText("Whistle").click();
  await expect.poll(writes).toContainEqual([2, 1, 1, 70]);
  await page
    .getByRole("button", { name: /■\s*STOP$/ })
    .first()
    .click();
  await expect.poll(writes).toContainEqual([0, 0, 2]);
  await expect(throttle).toHaveValue("0");
  await page.getByText("Disconnect", { exact: true }).click();
  await expect(throttle).toBeDisabled();
  expect(errors).toEqual([]);
});

test("live reconnect, coast, journey settings, queue and emergency priority", async ({
  page,
}) => {
  const errors: string[] = [];
  page.on("pageerror", (e) => errors.push(e.message));
  await page.setViewportSize({ width: 375, height: 812 });
  await page.addInitScript(() => {
    const m = window as any;
    m.writes = [];
    const d = new EventTarget() as any;
    const values = [
      [0, 0],
      [30, 50, 2, 80],
      [],
      [33, 80, 40, 15, 0, 18, 0, 0],
      [18, 45, 0, 0],
      [1, 2, 20, 0, ...Array(16).fill(0)],
      Array(10).fill(0),
      Array(8).fill([55, 0]).flat(),
      [0, 0, 0, 0],
    ];
    const chars = values.map((v, i) => {
      const c = new EventTarget() as any;
      c.readValue = async () => new DataView(Uint8Array.from(v).buffer);
      c.startNotifications = async () => c;
      c.writeValueWithResponse = async (b: Uint8Array) => {
        m.writes.push([i, ...b]);
        if (i === 2 && m.delay) await new Promise((r) => (m.release = r));
      };
      return c;
    });
    m.lose = () => d.dispatchEvent(new Event("gattserverdisconnected"));
    let lastFlags = 18,
      lastSong = 0;
    setInterval(() => m.report(lastFlags, lastSong), 500);
    m.report = (flags: number, song = 0) => {
      lastFlags = flags;
      lastSong = song;
      chars[3].value = new DataView(
        Uint8Array.of(33, 80, 40, 15, 0, flags, song, 0).buffer,
      );
      chars[3].dispatchEvent(new Event("characteristicvaluechanged"));
    };
    d.gatt = {
      connect: async () => ({
        getPrimaryService: async () => ({
          getCharacteristic: async (id: string) => {
            const i = [
              "beb5",
              "1c95",
              "d8de",
              "a898",
              "e9b2a104",
              "e9b2a106",
              "e9b2a107",
              "e9b2a108",
              "e9b2a109",
            ].findIndex((p) => id.startsWith(p));
            return chars[i];
          },
        }),
      }),
      disconnect: () => {},
    };
    Object.defineProperty(navigator, "bluetooth", {
      value: { requestDevice: async () => d },
    });
  });
  await page.goto("/");
  const writes = () => page.evaluate(() => (window as any).writes);
  await page.getByText("Connect", { exact: true }).click();
  await expect(page.getByText("Cruising", { exact: false })).toBeVisible();
  await page.waitForTimeout(330);
  expect(await writes()).toEqual([]);
  await page.getByText("Coast to 0").click();
  await expect.poll(writes).toContainEqual([0, 0, 4]);
  await page.evaluate(() => (window as any).report(2));
  await page.getByText("⚙ Settings").click();
  await page.getByLabel("Timer").selectOption("15");
  await expect.poll(writes).toContainEqual([8, 0, 15, 0, 0]);
  await page.getByText("Done", { exact: true }).click();
  await page.getByText("Queue", { exact: true }).click();
  await page.getByLabel("Add Banjomus").click();
  await page.getByLabel("Add Rudolf").click();
  expect(
    await page.evaluate(() => document.documentElement.scrollWidth),
  ).toBeLessThanOrEqual(375);
  await page.screenshot({ path: "test-results/queue.png", fullPage: true });
  await page.getByText("Play queue").click();
  await expect.poll(writes).toContainEqual([6, 1, 2, 8, 9, 0, 0, 0, 0, 0, 0]);
  await page.evaluate(() => {
    (window as any).report(34, 9);
    (window as any).delay = true;
  });
  await expect(page.getByText("♫ Rudolf")).toBeVisible();
  expect(
    await page.evaluate(() => document.documentElement.scrollWidth),
  ).toBeLessThanOrEqual(375);
  await page.getByText("Whistle", { exact: false }).last().click();
  await expect.poll(writes).toContainEqual([2, 1, 1, 70]);
  await page.getByRole("button", { name: /♢Bell|♢ Bell/ }).click();
  await page
    .getByRole("button", { name: /■\s*STOP$/ })
    .first()
    .click();
  await page.evaluate(() => (window as any).release());
  await expect.poll(writes).toContainEqual([0, 0, 2]);
  expect(await writes()).not.toContainEqual([2, 1, 2, 70]);
  await page.evaluate(() => {
    (window as any).report(18);
    (window as any).lose();
    (window as any).writes = [];
  });
  await expect(
    page.getByText("Connection lost.", { exact: false }),
  ).toBeVisible();
  await expect(page.getByText("Disconnect", { exact: true })).toBeVisible();
  await page.waitForTimeout(300);
  expect(await writes()).toEqual([]);
  await page.getByText("Disconnect", { exact: true }).click();
  await expect(page.getByText("Connect", { exact: true })).toBeVisible();
  expect(errors).toEqual([]);
});
