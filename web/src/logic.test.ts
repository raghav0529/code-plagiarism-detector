import { describe, expect, it } from "vitest";
import { lineBlocks, parseRoute, percent, tone } from "./logic";

describe("lineBlocks", () => {
  const blocks = [
    { a_start: 2, a_end: 3, b_start: 5, b_end: 6, tokens: 30 },
    { a_start: 3, a_end: 9, b_start: 1, b_end: 1, tokens: 24 },
  ];
  it("marks covered lines, first block wins, and stops at the last line", () => {
    expect(lineBlocks(4, blocks, "a")).toEqual([-1, 0, 0, 1]);
    expect(lineBlocks(6, blocks, "b")).toEqual([1, -1, -1, -1, 0, 0]);
  });
});

describe("parseRoute", () => {
  it("reads the three views and rejects anything else", () => {
    expect(parseRoute("")).toEqual({ view: "home" });
    expect(parseRoute("#/r/4")).toEqual({ view: "results", id: 4 });
    expect(parseRoute("#/r/4/p/2")).toEqual({ view: "pair", id: 4, rank: 2 });
    expect(parseRoute("#/r/x")).toEqual({ view: "home" });
  });
});

describe("display", () => {
  it("formats scores and cycles six tones", () => {
    expect(percent(0.986)).toBe("99%");
    expect(tone(0)).toBe("tone-1");
    expect(tone(6)).toBe("tone-1");
  });
});
