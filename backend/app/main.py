"""HTTP API. Also serves the built website when web/dist exists."""
from ipaddress import ip_address
from typing import Annotated, Any
from urllib.parse import urlsplit

from fastapi import FastAPI, File, Form, HTTPException, Path, Request, UploadFile
from fastapi.responses import JSONResponse, Response
from fastapi.staticfiles import StaticFiles

from . import db, engine
from .uploads import MAX_FILE_BYTES, MAX_FILES, MAX_TOTAL_BYTES, Submission, UploadError, collect

# Room for the file limit plus zip and multipart overhead.
MAX_REQUEST_BYTES = 3_000_000
SAMPLE = engine.ROOT / "samples"
WEB = engine.ROOT / "web" / "dist"

app = FastAPI(title="Code plagiarism detector", docs_url="/api/docs", openapi_url="/api/openapi.json")


HEADERS = {
    "X-Content-Type-Options": "nosniff",
    "Referrer-Policy": "no-referrer",
    "Content-Security-Policy": "default-src 'self'; img-src 'self' data:; object-src 'none'; "
                               "base-uri 'none'; form-action 'self'; frame-ancestors 'none'",
}


def is_local(host: str) -> bool:
    """True for localhost or a plain IP address, which is how this site is meant to be opened."""
    try:
        name = urlsplit(f"//{host}").hostname or ""
        return name == "localhost" or bool(ip_address(name))
    except ValueError:
        return False


# There are no accounts, so other websites open in the same browser must be kept out.
# A domain name pointed at this computer fails the host check; a form or script on
# another site fails the origin check.
@app.middleware("http")
async def guard(request: Request, call_next: Any) -> Response:
    host = request.headers.get("host", "")
    if not is_local(host):
        return JSONResponse({"detail": "Open this site through localhost or an IP address."}, status_code=403)
    origin = request.headers.get("origin")
    if request.method not in ("GET", "HEAD") and origin is not None and urlsplit(origin).netloc != host:
        return JSONResponse({"detail": "Requests from other websites are not accepted."}, status_code=403)
    if request.method == "POST":
        length = request.headers.get("content-length")
        if length is None or not length.isdigit():
            return JSONResponse({"detail": "The request has no length."}, status_code=411)
        if int(length) > MAX_REQUEST_BYTES:
            return JSONResponse({"detail": "That upload is too large. The limit is 1 MB of code."}, status_code=413)
    response: Response = await call_next(request)
    if request.url.path != "/api/docs":  # that page loads its scripts from a CDN
        response.headers.update(HEADERS)
    return response


@app.exception_handler(UploadError)
async def upload_error(_: Request, error: UploadError) -> JSONResponse:
    return JSONResponse({"detail": str(error)}, status_code=400)


@app.exception_handler(engine.EngineError)
async def engine_error(_: Request, error: engine.EngineError) -> JSONResponse:
    return JSONResponse({"detail": str(error)}, status_code=500)


def analyse(name: str, submissions: list[Submission], starter: bytes | None) -> dict[str, int]:
    result, elapsed = engine.run([s.data for s in submissions], starter)
    # A binary file is reported as such; its bytes are not stored.
    sources = [
        "" if report["status"] == "not_text" else s.data.decode("utf-8-sig", errors="replace")
        for s, report in zip(submissions, result["files"], strict=True)
    ]
    return {"id": db.save(name, [s.name for s in submissions], sources, result, elapsed)}


@app.get("/api/limits")
def limits() -> dict[str, int]:
    return {"max_files": MAX_FILES, "max_file_bytes": MAX_FILE_BYTES, "max_total_bytes": MAX_TOTAL_BYTES}


@app.get("/api/analyses")
def list_analyses() -> list[dict[str, Any]]:
    return db.recent()


# Plain `def` so FastAPI runs the slow work in a thread and stays responsive.
@app.post("/api/analyses", status_code=201)
def create_analysis(
    files: Annotated[list[UploadFile], File()],
    starter: Annotated[UploadFile | None, File()] = None,
    name: Annotated[str, Form(max_length=80)] = "",
) -> dict[str, int]:
    submissions = collect([(f.filename or "", f.file.read(MAX_REQUEST_BYTES)) for f in files])
    starter_code = None
    if starter is not None and starter.filename:
        starter_code = starter.file.read(MAX_FILE_BYTES + 1)
        if len(starter_code) > MAX_FILE_BYTES or b"\0" in starter_code:
            raise UploadError("The starter file must be a Java text file under 200 kB.")
    return analyse(name.strip() or "Untitled assignment", submissions, starter_code)


@app.post("/api/sample", status_code=201)
def create_sample() -> dict[str, int]:
    files = sorted((SAMPLE / "submissions").glob("*.java"))
    submissions = [Submission(path.name, path.read_bytes()) for path in files]
    return analyse("Sample class: marks report", submissions, (SAMPLE / "Starter.java").read_bytes())


# SQLite integers are 64-bit, so larger numbers are refused before they reach it.
Ident = Annotated[int, Path(ge=1, le=2**62)]


def found(value: dict[str, Any] | None) -> dict[str, Any]:
    if value is None:
        raise HTTPException(404, "That result no longer exists.")
    return value


@app.get("/api/analyses/{analysis_id}")
def get_analysis(analysis_id: Ident) -> dict[str, Any]:
    return found(db.analysis(analysis_id))


@app.get("/api/analyses/{analysis_id}/pairs/{rank}")
def get_pair(analysis_id: Ident, rank: Ident) -> dict[str, Any]:
    return found(db.pair(analysis_id, rank))


@app.delete("/api/analyses/{analysis_id}", status_code=204)
def delete_analysis(analysis_id: Ident) -> None:
    if not db.delete(analysis_id):
        raise HTTPException(404, "That result no longer exists.")


if WEB.is_dir():
    app.mount("/", StaticFiles(directory=WEB, html=True), name="web")
