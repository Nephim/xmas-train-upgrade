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
  await expect.poll(writes).toContainEqual([2, 1, 1, 30]);
  await page.getByText("STOP", { exact: false }).first().click();
  await expect.poll(writes).toContainEqual([0, 0, 2]);
  await expect(throttle).toHaveValue("0");
  await page.getByText("Disconnect").click();
  await expect(throttle).toBeDisabled();
  expect(errors).toEqual([]);
});
