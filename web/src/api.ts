export interface Submission {
  name: string;
  status: "ok" | "empty" | "not_text" | "too_large";
  tokens: number;
}
export interface PairSummary {
  rank: number;
  a: number;
  b: number;
  score: number;
  matched: number;
}
export interface Analysis {
  id: number;
  name: string;
  possible_pairs: number;
  compared_pairs: number;
  scored_pairs: number;
  elapsed_ms: number;
  groups: number[][];
  submissions: Submission[];
  pairs: PairSummary[];
}
export interface Block {
  a_start: number;
  a_end: number;
  b_start: number;
  b_end: number;
  tokens: number;
}
export interface Side {
  name: string;
  source: string;
}
export interface PairDetail {
  rank: number;
  score: number;
  matched: number;
  a: Side;
  b: Side;
  blocks: Block[];
}
export interface RecentAnalysis {
  id: number;
  name: string;
  created_at: string;
  files: number;
}

async function request<T>(path: string, init?: RequestInit): Promise<T> {
  let response: Response;
  try {
    response = await fetch(path, init);
  } catch {
    throw new Error("Cannot reach the server. Check that it is running, then try again.");
  }
  if (!response.ok) {
    const body: unknown = await response.json().catch(() => null);
    const detail = (body as { detail?: unknown } | null)?.detail;
    throw new Error(typeof detail === "string" ? detail : `The server returned an error (${response.status}).`);
  }
  return (response.status === 204 ? undefined : await response.json()) as T;
}

export const api = {
  recent: () => request<RecentAnalysis[]>("/api/analyses"),
  analysis: (id: number) => request<Analysis>(`/api/analyses/${id}`),
  pair: (id: number, rank: number) => request<PairDetail>(`/api/analyses/${id}/pairs/${rank}`),
  create: (form: FormData) => request<{ id: number }>("/api/analyses", { method: "POST", body: form }),
  // An empty body still sends Content-Length, which the server requires.
  sample: () => request<{ id: number }>("/api/sample", { method: "POST", body: "" }),
  remove: (id: number) => request<void>(`/api/analyses/${id}`, { method: "DELETE" }),
};
