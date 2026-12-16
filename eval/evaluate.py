"""Measure accuracy and speed. Writes eval/results.json and eval/RESULTS.md.

    python engine/build.py
    python eval/evaluate.py

Needs the two datasets under data/ (see README). Settings are chosen on the
odd-numbered ConPlag problems only and reported on the even-numbered ones.
"""
import csv
import itertools
import json
import platform
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENGINE = ROOT / "engine" / "build" / ("engine.exe" if sys.platform == "win32" else "engine")
CONPLAG = ROOT / "data" / "conplag" / "versions"
IRPLAG = ROOT / "data" / "irplag" / "IR-Plag-Dataset"
OUT = ROOT / "eval"

GRID = {
    "k": [5, 7, 9, 12],
    "w": [4, 8],
    "min-match": [12, 16, 24, 32],
}
# Settings that only decide which pairs get skipped. Chosen for speed.
SKIP_GRID = {"common-share": [0.3, 0.5, 0.8], "min-shared": [0.0, 0.02, 0.05, 0.1, 0.15, 0.2]}


def run_engine(paths, options, pairs=None):
    with tempfile.TemporaryDirectory() as tmp:
        listing = Path(tmp) / "files.txt"
        listing.write_text("".join(f"{p}\n" for p in paths), encoding="utf-8")
        command = [str(ENGINE), str(listing)]
        for name, value in options.items():
            command += [f"--{name}", str(value)]
        if pairs is not None:
            wanted = Path(tmp) / "pairs.txt"
            wanted.write_text("".join(f"{a} {b}\n" for a, b in pairs), encoding="utf-8")
            command += ["--pairs", str(wanted)]
        done = subprocess.run(command, capture_output=True, text=True, check=True)
    return json.loads(done.stdout)


def load_conplag(version):
    """Return {problem: (paths, [(i, j, label)])}."""
    problems = {}
    with open(CONPLAG / "labels.csv", newline="") as handle:
        for row in csv.DictReader(handle):
            paths, index, labelled = problems.setdefault(int(row["problem"]), ([], {}, []))
            folder = CONPLAG / version / f"{row['sub1']}_{row['sub2']}"
            if not folder.is_dir():
                folder = CONPLAG / version / f"{row['sub2']}_{row['sub1']}"
            ends = []
            for name in (row["sub1"], row["sub2"]):
                if name not in index:
                    index[name] = len(paths)
                    paths.append(folder / f"{name}.java")
                ends.append(index[name])
            labelled.append((ends[0], ends[1], int(row["verdict"])))
    return {p: (paths, labelled) for p, (paths, _, labelled) in problems.items()}


def engine_scores(problems, chosen, options):
    """[(score, label)] for every labelled pair of the chosen problems."""
    def one(problem):
        paths, labelled = problems[problem]
        result = run_engine(paths, options, [(a, b) for a, b, _ in labelled])
        found = {(p["a"], p["b"]): p["score"] for p in result["pairs"]}
        return [(found.get((min(a, b), max(a, b)), 0.0), label) for a, b, label in labelled]

    with ThreadPoolExecutor(max_workers=6) as pool:
        return [item for chunk in pool.map(one, chosen) for item in chunk]


def plain_lines(path):
    return [line.strip() for line in path.read_text(encoding="utf-8", errors="replace").splitlines() if line.strip()]


def plain_similarity(a, b):
    """Baseline: longest common subsequence of lines, 2 * LCS / (len a + len b)."""
    row = [0] * (len(b) + 1)
    for line in a:
        diagonal = 0
        for j, other in enumerate(b, 1):
            above = row[j]
            row[j] = diagonal + 1 if line == other else max(above, row[j - 1])
            diagonal = above
    total = len(a) + len(b)
    return 2 * row[-1] / total if total else 0.0


def baseline_scores(problems, chosen):
    out = []
    for problem in chosen:
        paths, labelled = problems[problem]
        lines = [plain_lines(p) for p in paths]
        out += [(plain_similarity(lines[a], lines[b]), label) for a, b, label in labelled]
    return out


def metrics(scored, cutoff):
    tp = sum(1 for s, y in scored if s >= cutoff and y)
    fp = sum(1 for s, y in scored if s >= cutoff and not y)
    fn = sum(1 for s, y in scored if s < cutoff and y)
    precision = tp / (tp + fp) if tp + fp else 0.0
    recall = tp / (tp + fn) if tp + fn else 0.0
    f1 = 2 * precision * recall / (precision + recall) if precision + recall else 0.0
    return {"precision": precision, "recall": recall, "f1": f1, "tp": tp, "fp": fp, "fn": fn, "pairs": len(scored)}


def best_cutoff(scored):
    steps = [i / 100 for i in range(1, 100)]
    return max(steps, key=lambda c: metrics(scored, c)["f1"])


def average_precision(scored):
    """How well the ranking puts copied pairs first; needs no cutoff."""
    ranked = sorted(scored, key=lambda item: (-item[0], item[1]))  # ties: copied last
    hits, total = 0, 0.0
    for position, (_, label) in enumerate(ranked, 1):
        if label:
            hits += 1
            total += hits / position
    return total / hits if hits else 0.0


def tune(problems, chosen):
    """Best F1 on the choosing problems, ties broken by average precision."""
    best = None
    for values in itertools.product(*GRID.values()):
        options = {**dict(zip(GRID, values, strict=True)), "common-share": 1.0, "min-shared": 0.0}
        scored = engine_scores(problems, chosen, options)
        cutoff = best_cutoff(scored)
        key = (round(metrics(scored, cutoff)["f1"], 4), average_precision(scored))
        if best is None or key > best[0]:
            best = (key, options, cutoff)
            print(f"  F1 {key[0]} AP {key[1]:.4f} cutoff {cutoff} {options}", flush=True)
    return best[1], best[2]


def full_classes(problems, chosen, options):
    """Share of pairs skipped when every submission of each problem is compared."""
    possible = compared = 0
    for problem in chosen:
        result = run_engine(problems[problem][0], {**options, "max-tokens": 20000})
        possible += result["possible_pairs"]
        compared += result["compared_pairs"]
    return 1 - compared / possible


def tune_skipping(problems, chosen, options, cutoff):
    """Skip as many pairs as possible without losing accuracy on the choosing problems."""
    before = engine_scores(problems, chosen, options)
    floor = (metrics(before, cutoff)["f1"], average_precision(before) - 0.005)
    best = (full_classes(problems, chosen, options), options)
    for values in itertools.product(*SKIP_GRID.values()):
        trial = {**options, **dict(zip(SKIP_GRID, values, strict=True))}
        scored = engine_scores(problems, chosen, trial)
        if metrics(scored, cutoff)["f1"] >= floor[0] and average_precision(scored) >= floor[1]:
            skipped = full_classes(problems, chosen, trial)
            if skipped > best[0]:
                best = (skipped, trial)
                print(f"  skips {skipped:.1%} with {trial}", flush=True)
    return best[1]


def irplag(options, cutoff, base_cutoff):
    """One original against every other file of its task."""
    rows = {}  # group -> {"engine": [...], "plain": [...]}
    wins = {"engine": [], "plain": []}
    options = {**options, "common-share": 1.0}  # one original copied many times
    for task in sorted(IRPLAG.glob("case-*")):
        original = next((task / "original").rglob("*.java"))
        others = [("independent", p) for p in sorted((task / "non-plagiarized").rglob("*.java"))]
        for level in range(1, 7):
            others += [(f"L{level}", p) for p in sorted((task / "plagiarized" / f"L{level}").rglob("*.java"))]
        paths = [original] + [p for _, p in others]
        result = run_engine(paths, options, [(0, i) for i in range(1, len(paths))])
        found = {p["b"]: p["score"] for p in result["pairs"]}
        source = plain_lines(original)
        task_scores = {"engine": ([], []), "plain": ([], [])}
        for i, (group, path) in enumerate(others, 1):
            label = 0 if group == "independent" else 1
            row = rows.setdefault(group, {"engine": [], "plain": []})
            row["engine"].append((found.get(i, 0.0), label))
            row["plain"].append((plain_similarity(source, plain_lines(path)), label))
            task_scores["engine"][1 - label].append(row["engine"][-1][0])
            task_scores["plain"][1 - label].append(row["plain"][-1][0])
        for method in wins:
            wins[method].append(task_scores[method])
    # AUC: how often a copy outranks an independent file of the same task.
    ranking = {}
    for method in ("engine", "plain"):
        per_task = []
        for copied, independent in wins[method]:
            score = sum((c > i) + 0.5 * (c == i) for c in copied for i in independent)
            per_task.append(score / (len(copied) * len(independent)))
        ranking[method] = sum(per_task) / len(per_task)
    table = {}
    for group in sorted(rows):
        flagged = {
            "engine": sum(s >= cutoff for s, _ in rows[group]["engine"]),
            "plain": sum(s >= base_cutoff for s, _ in rows[group]["plain"]),
        }
        table[group] = {"files": len(rows[group]["engine"]), **flagged}
    return table, ranking


def timing(problems, options):
    """Full run on the biggest class: every pair, no labelled-pair shortcut."""
    problem = max(problems, key=lambda p: len(problems[p][0]))
    paths = problems[problem][0]
    seconds = []
    for _ in range(3):
        start = time.perf_counter()
        result = run_engine(paths, options)
        seconds.append(time.perf_counter() - start)
    return {
        "files": len(paths),
        "median_seconds": sorted(seconds)[1],
        "possible_pairs": result["possible_pairs"],
        "compared_pairs": result["compared_pairs"],
        "skipped_share": 1 - result["compared_pairs"] / result["possible_pairs"],
    }


def main():
    raw = load_conplag("version_1")
    free = load_conplag("version_2")
    odd = sorted(p for p in raw if p % 2)
    even = sorted(p for p in raw if not p % 2)

    print("Choosing settings on odd problems (raw code)...", flush=True)
    options, cutoff = tune(raw, odd)
    options = tune_skipping(raw, odd, options, cutoff)
    base_cutoff = best_cutoff(baseline_scores(raw, odd))

    results = {"settings": {**options, "cutoff": cutoff, "baseline_cutoff": base_cutoff}}
    for name, data in (("raw", raw), ("template_free", free)):
        ours = engine_scores(data, even, options)
        plain = baseline_scores(data, even)
        results[name] = {
            "engine": {**metrics(ours, cutoff), "average_precision": average_precision(ours)},
            "plain": {**metrics(plain, base_cutoff), "average_precision": average_precision(plain)},
        }
    results["tuning_raw_odd"] = metrics(engine_scores(raw, odd, options), cutoff)
    results["irplag"], results["irplag_auc"] = irplag(options, cutoff, base_cutoff)
    results["timing"] = timing(raw, {**options, "cutoff": cutoff})
    results["machine"] = f"{platform.system()} build {platform.version()}, {platform.processor()}"

    (OUT / "results.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    (OUT / "RESULTS.md").write_text(report(results), encoding="utf-8")
    print(report(results))


def report(r):
    s = r["settings"]
    lines = [
        "# Results",
        "",
        "Generated by `python eval/evaluate.py`. Do not edit by hand.",
        "",
        f"Settings chosen on the odd-numbered ConPlag problems: k = {s['k']}, w = {s['w']}, "
        f"minimum block = {s['min-match']} tokens, "
        f"cutoff = {s['cutoff']} (plain-text baseline cutoff = {s['baseline_cutoff']}). "
        f"A pair is compared only if it shares {s['min-shared']:.0%} of the smaller file's fingerprints, "
        f"ignoring fingerprints in more than {s['common-share']:.0%} of a class and more than 8 files, or if 80% of "
        "all their fingerprints agree. Those last two numbers (8 and 80%) were set by hand, not searched for.",
        "",
        "## ConPlag, even-numbered problems (not used for choosing)",
        "",
        "| Code | Method | Precision | Recall | F1 | Average precision | Pairs |",
        "|---|---|---|---|---|---|---|",
    ]
    for key, title in (("raw", "Raw"), ("template_free", "Template removed")):
        for method, label in (("engine", "This engine"), ("plain", "Plain line comparison")):
            m = r[key][method]
            lines.append(
                f"| {title} | {label} | {m['precision']:.3f} | {m['recall']:.3f} | {m['f1']:.3f} "
                f"| {m['average_precision']:.3f} | {m['pairs']} |"
            )
    lines += [
        "",
        "## IR-Plag: files flagged against the original, by disguise level",
        "",
        "`independent` files were written separately, so flags there are false alarms. "
        "L1 to L6 are copies with increasingly heavy disguise (Faidhi and Robinson levels). Each file is "
        "compared with the original on its own, as in a two-file upload, so the class-wide common-code "
        "filter plays no part. Uploading a task as one class would give different flags.",
        "",
        "| Group | Files | This engine | Plain line comparison |",
        "|---|---|---|---|",
    ]
    for group, row in r["irplag"].items():
        lines.append(f"| {group} | {row['files']} | {row['engine']} | {row['plain']} |")
    auc = r["irplag_auc"]
    lines += [
        "",
        f"Ranking a copy above an independent file of the same task (AUC, no cutoff needed): this engine "
        f"{auc['engine']:.3f}, plain line comparison {auc['plain']:.3f}.",
    ]
    t = r["timing"]
    lines += [
        "",
        "## Speed",
        "",
        f"{t['files']} submissions to one problem: {t['median_seconds']:.2f} s (median of 3, including file reads). "
        f"The fingerprint index left {t['compared_pairs']:,} of {t['possible_pairs']:,} pairs to compare "
        f"({t['skipped_share']:.1%} skipped). Machine: {r['machine']}.",
        "",
        "## Read the numbers with these limits",
        "",
        "- The even-problem numbers were seen during development: two filtering mistakes were found "
        "and fixed after the first run. Settings were never chosen on the even problems.",
        "- When more than 30% of a class (and more than 8 files) share code, only near-identical pairs "
        "among them are still compared, so a large ring that disguises its copies can be missed.",
        "- ConPlag is competitive-programming code labelled by hand, not homework.",
        "- ConPlag pairs were pre-filtered by other tools, which removed obvious non-copies.",
        "- IR-Plag files are small (median 27 lines) and each task has a single original.",
        "",
    ]
    return "\n".join(lines)


if __name__ == "__main__":
    main()
