"""SQLite storage for uploaded submissions and their results."""
import json
import os
import sqlite3
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path
from typing import Any

SCHEMA = """
CREATE TABLE IF NOT EXISTS analyses (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL,
    created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),
    files INTEGER NOT NULL,
    possible_pairs INTEGER NOT NULL,
    compared_pairs INTEGER NOT NULL,
    scored_pairs INTEGER NOT NULL,
    elapsed_ms INTEGER NOT NULL,
    groups_json TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS submissions (
    analysis_id INTEGER NOT NULL REFERENCES analyses(id) ON DELETE CASCADE,
    idx INTEGER NOT NULL,
    name TEXT NOT NULL,
    status TEXT NOT NULL,
    tokens INTEGER NOT NULL,
    source TEXT NOT NULL,
    PRIMARY KEY (analysis_id, idx)
);
CREATE TABLE IF NOT EXISTS pairs (
    analysis_id INTEGER NOT NULL REFERENCES analyses(id) ON DELETE CASCADE,
    rank INTEGER NOT NULL,
    a INTEGER NOT NULL,
    b INTEGER NOT NULL,
    score REAL NOT NULL,
    matched INTEGER NOT NULL,
    blocks_json TEXT NOT NULL,
    PRIMARY KEY (analysis_id, rank)
);
"""


def path() -> Path:
    return Path(os.environ.get("CPD_DB", Path(__file__).resolve().parents[1] / "detector.db"))


@contextmanager
def connect() -> Iterator[sqlite3.Connection]:
    connection = sqlite3.connect(path())
    connection.row_factory = sqlite3.Row
    try:
        connection.execute("PRAGMA foreign_keys = ON")
        connection.executescript(SCHEMA)
        with connection:  # commit on success, roll back on an exception
            yield connection
    finally:
        connection.close()


def save(name: str, names: list[str], sources: list[str], result: dict[str, Any], elapsed_ms: int) -> int:
    with connect() as db:
        cursor = db.execute(
            "INSERT INTO analyses (name, files, possible_pairs, compared_pairs, scored_pairs, elapsed_ms, "
            "groups_json) VALUES (?, ?, ?, ?, ?, ?, ?)",
            (name, len(names), result["possible_pairs"], result["compared_pairs"], result["scored_pairs"],
             elapsed_ms, json.dumps(result["groups"])),
        )
        analysis_id = cursor.lastrowid
        assert analysis_id is not None
        db.executemany(
            "INSERT INTO submissions VALUES (?, ?, ?, ?, ?, ?)",
            [(analysis_id, i, names[i], f["status"], f["tokens"], sources[i])
             for i, f in enumerate(result["files"])],
        )
        db.executemany(
            "INSERT INTO pairs VALUES (?, ?, ?, ?, ?, ?, ?)",
            [(analysis_id, rank, p["a"], p["b"], p["score"], p["matched"], json.dumps(p["blocks"]))
             for rank, p in enumerate(result["pairs"], 1)],
        )
    return analysis_id


def recent(limit: int = 20) -> list[dict[str, Any]]:
    with connect() as db:
        rows = db.execute(
            "SELECT id, name, created_at, files FROM analyses ORDER BY id DESC LIMIT ?", (limit,)
        ).fetchall()
    return [dict(row) for row in rows]


def analysis(analysis_id: int) -> dict[str, Any] | None:
    with connect() as db:
        row = db.execute("SELECT * FROM analyses WHERE id = ?", (analysis_id,)).fetchone()
        if row is None:
            return None
        submissions = db.execute(
            "SELECT name, status, tokens FROM submissions WHERE analysis_id = ? ORDER BY idx", (analysis_id,)
        ).fetchall()
        pairs = db.execute(
            "SELECT rank, a, b, score, matched FROM pairs WHERE analysis_id = ? ORDER BY rank", (analysis_id,)
        ).fetchall()
    out = dict(row)
    out["groups"] = json.loads(out.pop("groups_json"))
    out["submissions"] = [dict(s) for s in submissions]
    out["pairs"] = [dict(p) for p in pairs]
    return out


def pair(analysis_id: int, rank: int) -> dict[str, Any] | None:
    with connect() as db:
        row = db.execute(
            "SELECT * FROM pairs WHERE analysis_id = ? AND rank = ?", (analysis_id, rank)
        ).fetchone()
        if row is None:
            return None
        sides = {}
        for side in ("a", "b"):
            found = db.execute(
                "SELECT name, source FROM submissions WHERE analysis_id = ? AND idx = ?",
                (analysis_id, row[side]),
            ).fetchone()
            sides[side] = dict(found)
    blocks = [
        {"a_start": b[0], "a_end": b[1], "b_start": b[2], "b_end": b[3], "tokens": b[4]}
        for b in json.loads(row["blocks_json"])
    ]
    return {"rank": row["rank"], "score": row["score"], "matched": row["matched"], "blocks": blocks, **sides}


def delete(analysis_id: int) -> bool:
    with connect() as db:
        return db.execute("DELETE FROM analyses WHERE id = ?", (analysis_id,)).rowcount > 0
