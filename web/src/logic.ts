import type { Block } from "./api";

export const CUTOFF = 0.34; // same value the engine uses to form copying groups

export const percent = (score: number) => `${Math.round(score * 100)}%`;

/** Blocks past the sixth reuse the colours but keep their own numbers. */
export const tone = (index: number) => `tone-${(index % 6) + 1}`;

/** For each line of one side, the index of the first block covering it, or -1. */
export function lineBlocks(lineCount: number, blocks: Block[], side: "a" | "b"): number[] {
  const owner = new Array<number>(lineCount).fill(-1);
  blocks.forEach((block, index) => {
    const start = side === "a" ? block.a_start : block.b_start;
    const end = side === "a" ? block.a_end : block.b_end;
    for (let line = start; line <= Math.min(end, lineCount); line++) {
      if (owner[line - 1] === -1) owner[line - 1] = index;
    }
  });
  return owner;
}

export type Route = { view: "home" } | { view: "results"; id: number } | { view: "pair"; id: number; rank: number };

export function parseRoute(hash: string): Route {
  const match = /^#\/r\/(\d+)(?:\/p\/(\d+))?$/.exec(hash);
  if (!match) return { view: "home" };
  const id = Number(match[1]);
  return match[2] ? { view: "pair", id, rank: Number(match[2]) } : { view: "results", id };
}
