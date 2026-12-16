import { useEffect, useRef, useState, useSyncExternalStore } from "react";
import { api, type PairDetail, type Side } from "./api";
import { lineBlocks, percent, tone } from "./logic";
import { useLoad } from "./useLoad";
import { useTitle } from "./useTitle";

const WIDE = "(min-width: 900px)";

function useWide() {
  return useSyncExternalStore(
    (notify) => {
      const query = matchMedia(WIDE);
      query.addEventListener("change", notify);
      return () => query.removeEventListener("change", notify);
    },
    () => matchMedia(WIDE).matches,
  );
}

export function PairView({ id, rank }: { id: number; rank: number }) {
  const { data, error } = useLoad(() => api.pair(id, rank));
  useTitle(data && `${data.a.name} and ${data.b.name}`);
  return (
    <>
      <p>
        <a className="back" href={`#/r/${id}`}>
          Back to results
        </a>
      </p>
      {error && <p className="error">{error}</p>}
      {!data && !error && <p className="quiet">Loading the two files</p>}
      {data && <Comparison pair={data} />}
    </>
  );
}

function Comparison({ pair }: { pair: PairDetail }) {
  const wide = useWide();
  const [current, setCurrent] = useState(0);
  const [mode, setMode] = useState<"match" | "a" | "b">("match");
  const block = pair.blocks[current]!;
  const count = pair.blocks.length;

  function pane(side: "a" | "b", excerpt: boolean) {
    const range = side === "a" ? [block.a_start, block.a_end] : [block.b_start, block.b_end];
    return (
      <Code
        key={side} // each file gets its own pane, so switching scrolls to the block
        side={side}
        file={pair[side]}
        pair={pair}
        current={current}
        onSelect={setCurrent}
        from={excerpt ? Math.max(1, range[0]! - 2) : 1}
        to={excerpt ? range[1]! + 2 : Infinity}
      />
    );
  }

  return (
    <>
      <h1 className="pair-title">
        {pair.a.name} and {pair.b.name}
      </h1>
      <p className="quiet">
        {percent(pair.score)} similar. {count} matching {count === 1 ? "block" : "blocks"}, each numbered the same on both
        sides.
      </p>

      {wide ? (
        <>
          <nav className="blocks" aria-label="Matching blocks">
            {pair.blocks.map((b, i) => (
              <button
                key={i}
                type="button"
                className={`chip ${tone(i)}`}
                aria-pressed={i === current}
                onClick={() => setCurrent(i)}
              >
                <span className="badge">{i + 1}</span>
                lines {b.a_start}-{b.a_end} and {b.b_start}-{b.b_end}
              </button>
            ))}
          </nav>
          <div className="panes">
            {pane("a", false)}
            {pane("b", false)}
          </div>
        </>
      ) : (
        <>
          <div className="segments" role="group" aria-label="What to show">
            {(["match", "a", "b"] as const).map((value) => (
              <button key={value} type="button" aria-pressed={mode === value} onClick={() => setMode(value)}>
                {value === "match" ? "Matches" : `File ${value.toUpperCase()}`}
              </button>
            ))}
          </div>
          {mode === "match" ? (
            <>
              {pane("a", true)}
              {pane("b", true)}
            </>
          ) : (
            pane(mode, false)
          )}
          <nav className="stepper" aria-label="Matching blocks">
            <button type="button" onClick={() => setCurrent((current + count - 1) % count)} disabled={count < 2}>
              Previous
            </button>
            <span aria-live="polite">
              Block {current + 1} of {count}
            </span>
            <button type="button" onClick={() => setCurrent((current + 1) % count)} disabled={count < 2}>
              Next
            </button>
          </nav>
        </>
      )}
    </>
  );
}

interface CodeProps {
  side: "a" | "b";
  file: Side;
  pair: PairDetail;
  current: number;
  onSelect: (index: number) => void;
  from: number;
  to: number;
}

function Code({ side, file, pair, current, onSelect, from, to }: CodeProps) {
  const lines = file.source.split("\n");
  const owner = lineBlocks(lines.length, pair.blocks, side);
  const scroller = useRef<HTMLDivElement>(null);

  // Bring the selected block into view inside this pane without moving the page.
  useEffect(() => {
    const box = scroller.current;
    const line = box?.querySelector<HTMLElement>(`[data-block="${current}"]`);
    if (!box || !line) return;
    const top = line.getBoundingClientRect().top - box.getBoundingClientRect().top + box.scrollTop - 48;
    const calm = matchMedia("(prefers-reduced-motion: reduce)").matches;
    box.scrollTo({ top, behavior: calm ? "auto" : "smooth" });
  }, [current, from, to]);

  return (
    <section className="code" aria-label={file.name}>
      <h2>
        <span className="badge plain">{side.toUpperCase()}</span>
        {file.name}
      </h2>
      <div className="scroll" ref={scroller} tabIndex={0}>
        {lines.slice(from - 1, to).map((text, offset) => {
          const index = from - 1 + offset;
          const block = owner[index]!;
          const starts = block >= 0 && owner[index - 1] !== block;
          return (
            <div
              key={index}
              className={block < 0 ? "line" : `line marked ${tone(block)}${block === current ? " current" : ""}`}
              data-block={starts ? block : undefined}
            >
              <span className="number">{index + 1}</span>
              <span className="mark">
                {starts && (
                  <button
                    type="button"
                    className="badge"
                    aria-label={`Matching block ${block + 1}`}
                    onClick={() => onSelect(block)}
                  >
                    {block + 1}
                  </button>
                )}
              </span>
              <code>{text.replace(/\r$/, "") || " "}</code>
            </div>
          );
        })}
      </div>
    </section>
  );
}
