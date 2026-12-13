import { test, expect } from "@playwright/test";
test("installed shell and locomotive launch offline", async ({
  page,
  context,
}) => {
  await page.goto("http://127.0.0.1:5188/");
  await page.evaluate(async () => {
    await navigator.serviceWorker.ready;
  });
  await context.setOffline(true);
  await page.reload();
  await expect(page.getByText("Connect", { exact: true })).toBeVisible();
  await expect
    .poll(() => page.locator("canvas").evaluate((el: any) => el.width))
    .toBeGreaterThan(300);
  await expect(page.getByRole("slider", { name: "Throttle" })).toBeDisabled();
});
