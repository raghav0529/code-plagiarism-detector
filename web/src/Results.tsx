import { api, type Analysis, type PairSummary, type Submission } from "./api";
import { CUTOFF, percent } from "./logic";
import { useLoad } from "./useLoad";
import { useTitle } from "./useTitle";

const PROBLEM: Record<Exclude<Submission["status"], "ok">, string> = {
  empty: "has no code",
  not_text: "is not a text file",
  too_large: "is too long to compare",
};

export function Results({ id }: { id: number }) {
  const { data, error } = useLoad(() => api.analysis(id));
  useTitle(data?.name);
  if (error) return <p className="error">{error}</p>;
  if (!data) return <p className="quiet">Loading results</p>;

  const names = data.submissions.map((s) => s.name);
  const likely = data.pairs.filter((p) => p.score >= CUTOFF);
  const rest = data.pairs.filter((p) => p.score < CUTOFF);
  const skipped = data.submissions.filter((s) => s.status !== "ok");

  return (
    <>
      <h1>{data.name}</h1>
      <p className="quiet">
        {names.length} files. {data.compared_pairs.toLocaleString("en-US")} of{" "}
        {data.possible_pairs.toLocaleString("en-US")} pairs needed a full comparison. {data.elapsed_ms} ms.
      </p>

      {skipped.length > 0 && (
        <ul className="notice">
          {skipped.map((s) => (
            <li key={s.name}>
              {s.name} {PROBLEM[s.status as keyof typeof PROBLEM]}, so it was not compared.
            </li>
          ))}
        </ul>
      )}

      {data.groups.length > 0 && (
        <section>
          <h2>Copying groups</h2>
          <ul className="rows">
            {data.groups.map((group) => (
              <li key={group[0]} className="group">
                <strong>{group.length} students</strong>
                <span>{group.map((i) => names[i]).join(", ")}</span>
              </li>
            ))}
          </ul>
        </section>
      )}

      <section>
        <h2>Pairs to check</h2>
        {data.scored_pairs > data.pairs.length && (
          <p className="notice">
            Showing the {data.pairs.length} closest of {data.scored_pairs.toLocaleString("en-US")} matching pairs.
          </p>
        )}
        {likely.length === 0 ? (
          <p>No pair reaches {percent(CUTOFF)} similarity.</p>
        ) : (
          <PairRows data={data} pairs={likely} />
        )}
        <p className="quiet">
          A score shows how much code two files share. It is not proof. Short or tightly specified tasks make honest
          solutions look alike, so read the matching blocks before deciding.
        </p>
      </section>

      {rest.length > 0 && (
        <details>
          <summary>
            {rest.length} weaker {rest.length === 1 ? "match" : "matches"} below {percent(CUTOFF)}
          </summary>
          <PairRows data={data} pairs={rest} />
        </details>
      )}
    </>
  );
}

function PairRows({ data, pairs }: { data: Analysis; pairs: PairSummary[] }) {
  return (
    <ol className="rows">
      {pairs.map((pair) => (
        <li key={pair.rank}>
          <a className="pair" href={`#/r/${data.id}/p/${pair.rank}`}>
            <span className="names">
              <span>{data.submissions[pair.a]?.name}</span>
              <span>{data.submissions[pair.b]?.name}</span>
            </span>
            <span className="score">{percent(pair.score)}</span>
          </a>
        </li>
      ))}
    </ol>
  );
}
