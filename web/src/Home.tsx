import { useState, type FormEvent } from "react";
import { api, type RecentAnalysis } from "./api";
import { useLoad } from "./useLoad";

export function Home() {
  const [files, setFiles] = useState<File[]>([]);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");

  async function open(start: () => Promise<{ id: number }>) {
    setBusy(true);
    setError("");
    try {
      const { id } = await start();
      location.hash = `#/r/${id}`;
    } catch (problem) {
      setError((problem as Error).message);
      setBusy(false);
    }
  }

  function submit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();
    const form = new FormData(event.currentTarget);
    form.delete("files");
    files.forEach((file) => form.append("files", file));
    void open(() => api.create(form));
  }

  return (
    <>
      <h1>Find copied programming assignments</h1>
      <p className="lead">
        Upload a class&rsquo;s Java files. It compares the structure of the code, so it looks past renamed variables and
        moved methods. Your code is read as text and never run.
      </p>

      <form onSubmit={submit} className="upload">
        <label className="drop">
          <span className="drop-title">
            {files.length === 0 ? "Choose .java files or a .zip" : `${files.length} selected`}
          </span>
          <span className="quiet">
            {files.length === 0
              ? "Or drop them here. Up to 100 files, 1 MB in total."
              : files.map((f) => f.name).join(", ")}
          </span>
          <input
            type="file"
            name="files"
            multiple
            accept=".java,.zip"
            onChange={(e) => setFiles(Array.from(e.target.files ?? []))}
          />
        </label>

        <label className="field">
          <span>Assignment name</span>
          <input type="text" name="name" maxLength={80} placeholder="Lab 3: linked lists" autoComplete="off" />
        </label>
        <label className="field">
          <span>
            Starter code <span className="quiet">(optional, ignored when comparing)</span>
          </span>
          <input type="file" name="starter" accept=".java" />
        </label>

        {error && (
          <p role="alert" className="error">
            {error}
          </p>
        )}
        <div className="actions">
          <button type="submit" className="primary" disabled={busy || files.length === 0}>
            {busy ? "Comparing" : "Compare files"}
          </button>
          <button type="button" disabled={busy} onClick={() => void open(api.sample)}>
            Try a sample class
          </button>
        </div>
      </form>

      <Recent />
    </>
  );
}

function Recent() {
  const { data, error } = useLoad(api.recent);
  const [removed, setRemoved] = useState<number[]>([]);
  const [confirming, setConfirming] = useState<number>();
  const [failure, setFailure] = useState("");
  const items = data?.filter((item) => !removed.includes(item.id)) ?? [];

  async function remove(item: RecentAnalysis) {
    if (confirming !== item.id) {
      setConfirming(item.id);
      return;
    }
    try {
      await api.remove(item.id);
      setRemoved((ids) => [...ids, item.id]);
    } catch (problem) {
      setFailure((problem as Error).message);
    }
  }

  if (error) return <p className="error">{error}</p>;
  if (items.length === 0) return null;
  return (
    <section>
      <h2>Earlier results</h2>
      {failure && <p className="error">{failure}</p>}
      <ul className="rows">
        {items.map((item) => (
          <li key={item.id} className="recent">
            <a href={`#/r/${item.id}`}>
              <span>{item.name}</span>
              <span className="quiet">
                {item.files} files, {new Date(item.created_at).toLocaleDateString()}
              </span>
            </a>
            {/* Safari on iPhone does not focus tapped buttons, so blur cannot undo the first tap. */}
            {confirming === item.id && (
              <button type="button" onClick={() => setConfirming(undefined)}>
                Cancel
              </button>
            )}
            <button type="button" onClick={() => void remove(item)}>
              {confirming === item.id ? "Delete for good" : "Delete"}
            </button>
          </li>
        ))}
      </ul>
    </section>
  );
}
