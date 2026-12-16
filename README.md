# Code plagiarism detector

Upload a class's Java assignments. It finds the files that were copied from each other, even after variables are renamed or methods are moved, and shows the matching parts side by side. No AI or machine learning: it is hashing, dynamic programming, a heap and union-find.

![Two submissions side by side with numbered matching blocks](docs/screenshots/laptop-pair.png)

## How it works

1. **Lex.** Comments, whitespace, `package` and `import` lines are dropped. Every name becomes the same token, so renaming changes nothing.
2. **Fingerprint.** A Rabin-Karp rolling hash (modulo 2^61 - 1) over every 5 tokens, then winnowing keeps the smallest hash in each window of 4.
3. **Remove starter code.** Runs of 12 or more tokens shared with the starter file are not counted.
4. **Index.** A hash map from fingerprint to files picks the pairs worth comparing. Fingerprints held by much of the class do not suggest a pair, unless two files are nearly identical overall.
5. **Match.** One dynamic-programming pass finds every common run of 24 or more tokens. A max-heap hands them out longest first, trimming overlaps, which is why moved methods still match.
6. **Score.** `2 x matched tokens / (tokens in A + tokens in B)`.
7. **Rank and group.** A heap orders the pairs; union-find links pairs scoring 0.34 or more into copying groups.

The hash map, heap and union-find are written for this project. The engine is C++17; FastAPI runs it as a separate program and stores results in SQLite; the website is React and TypeScript. Uploaded code is only read as text, never compiled or run.

## Measured accuracy

On 409 labelled pairs from ConPlag (Java contest solutions). The settings were searched for on other problems, but these results were seen while two filtering mistakes were being fixed, so they are not a fully blind test:

| Code | Method | Precision | Recall | F1 |
|---|---|---|---|---|
| As submitted | This engine | 0.820 | 0.579 | 0.679 |
| As submitted | Plain line comparison | 0.909 | 0.397 | 0.552 |
| Template code removed | This engine | 0.880 | 0.643 | 0.743 |
| Template code removed | Plain line comparison | 1.000 | 0.333 | 0.500 |

It finds more of the copies than comparing lines of text does, at some cost in precision. On the largest problem (112 submissions) the fingerprint index skips 77% of the pairs and the run takes about 0.6 seconds on a laptop.

Full tables, including results by disguise level, are in [eval/RESULTS.md](eval/RESULTS.md).

## Limits

- Java only.
- On very short programs (IR-Plag, median 27 lines) it is no better than plain text at ranking copies above independent work: AUC 0.649 against 0.653. It catches more disguised copies there but also flags 53 of 105 independent files. A score is a reason to look, not a verdict.
- When more than 30% of a class (and more than 8 files) share code, only near-identical pairs among them are compared, so a large group that disguises its copies can be missed.
- Heavy rewrites (changed control flow, split or merged statements) are often missed.
- It has no accounts or access control. It refuses requests made by other websites, but anyone who can reach it can read every result. Run it on your own computer; do not put it on the public internet as it is.
- Up to 100 files, 1 MB in total, 200 kB per file.

## Run it

Needs g++ with C++17, Python 3.10 or newer, and Node 22.13 or newer. Developed and tested on Windows 11; Linux and macOS should work but have not been tried.

```bash
python engine/build.py                      # build the engine and run its tests
python -m venv backend/.venv
backend/.venv/Scripts/python -m pip install -r backend/requirements-dev.txt   # Linux, macOS: backend/.venv/bin/python
cd web && npm ci && npm run build && cd ..
backend/.venv/Scripts/python -m uvicorn app.main:app --app-dir backend --port 8001
```

Open http://127.0.0.1:8001 and press **Try a sample class**. For development, run `npm run dev` in `web/` as well and open port 5173.

## Tests

```bash
python engine/build.py                                # engine unit tests
backend/.venv/Scripts/python -m pytest                # API tests
backend/.venv/Scripts/ruff check . && backend/.venv/Scripts/mypy backend/app
cd web && npm test && npm run typecheck && npm run lint
cd web && npm run build && npm run e2e                # browser flow, needs Chrome
```

## Reproduce the numbers

The datasets are not included. Put them under `data/`:

- [ConPlag](https://zenodo.org/records/7332790) (Slobodkin and Sadovnikov, CC BY 4.0): unzip `conplag.zip` into `data/conplag/`.
- [IR-Plag](https://github.com/oscarkarnalim/sourcecodeplagiarismdataset) (Karnalim and others, Apache 2.0): unzip `IR-Plag-Dataset.zip` into `data/irplag/`.

Then run `python eval/evaluate.py`.
