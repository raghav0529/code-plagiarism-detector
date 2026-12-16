import { expect, test } from "@playwright/test";

const CODE = `class Main {
  static int sumEven(int[] values) {
    int total = 0;
    for (int i = 0; i < values.length; i++) {
      if (values[i] % 2 == 0) { total += values[i]; }
    }
    return total;
  }
}
`;

const file = (name: string, text: string) => ({ name, mimeType: "text/plain", buffer: Buffer.from(text) });

test("sample class: ranked pairs, groups and matching blocks", async ({ page }, info) => {
  const errors: string[] = [];
  page.on("pageerror", (error) => errors.push(error.message));
  page.on("console", (message) => message.type() === "error" && errors.push(message.text()));

  await page.goto("/");
  await page.getByRole("button", { name: "Try a sample class" }).click();
  await expect(page.getByRole("heading", { name: "Copying groups" })).toBeVisible();
  await expect(page.getByText("3 students")).toBeVisible();

  await page.locator("a.pair").first().click();
  await expect(page.getByRole("button", { name: "Matching block 1" }).first()).toBeVisible();
  if (info.project.name === "phone") {
    await expect(page.getByText(/Block 1 of \d+/)).toBeVisible();
    await page.getByRole("button", { name: "File B" }).click();
    await expect(page.locator("section.code")).toHaveCount(1);
  } else {
    await expect(page.locator("section.code")).toHaveCount(2);
  }
  await expect(page).toHaveTitle(/student\d+\.java and student\d+\.java/);
  // Nothing may scroll sideways.
  expect(await page.evaluate(() => document.documentElement.scrollWidth - window.innerWidth)).toBeLessThanOrEqual(0);
  expect(errors).toEqual([]);
});

test("upload two files, then a bad upload shows why", async ({ page }) => {
  await page.goto("/");
  await page.locator('input[name="files"]').setInputFiles([file("a.java", CODE), file("b.java", CODE)]);
  await page.getByRole("button", { name: "Compare files" }).click();
  await expect(page.getByText("100%")).toBeVisible();

  await page.goto("/");
  await page.locator('input[name="files"]').setInputFiles([file("only.java", CODE)]);
  await page.getByRole("button", { name: "Compare files" }).click();
  await expect(page.getByRole("alert")).toContainText("at least two");
});

test("phone: switching files scrolls to the block, and delete can be cancelled", async ({ page }, info) => {
  await page.goto("/");
  await page.getByRole("button", { name: "Try a sample class" }).click();
  await page.locator("a.pair").nth(2).click();
  if (info.project.name === "phone") {
    for (const name of ["File A", "File B", "File A"]) {
      await page.getByRole("button", { name }).click();
      await expect(page.locator(".scroll .line.current").first()).toBeInViewport();
    }
  }
  await page.goto("/");
  await page.getByRole("button", { name: "Delete", exact: true }).first().click();
  await expect(page.getByRole("button", { name: "Delete for good" })).toBeVisible();
  await page.getByRole("button", { name: "Cancel" }).click();
  await expect(page.getByRole("button", { name: "Delete for good" })).toHaveCount(0);
});
