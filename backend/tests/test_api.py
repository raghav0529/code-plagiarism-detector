"""API tests. They run the real engine, so build it first."""
import io
import zipfile

import pytest
from app.main import app
from fastapi.testclient import TestClient

CODE = b"""
class Main {
    static int sumEven(int[] values) {
        int total = 0;
        for (int i = 0; i < values.length; i++) {
            if (values[i] % 2 == 0) { total += values[i]; }
        }
        return total;
    }
}
"""
RENAMED = CODE.replace(b"total", b"answer").replace(b"values", b"numbers")


@pytest.fixture()
def client(tmp_path, monkeypatch):
    monkeypatch.setenv("CPD_DB", str(tmp_path / "test.db"))
    return TestClient(app, base_url="http://localhost:8001")


def upload(client, files, **extra):
    return client.post("/api/analyses", files=[("files", f) for f in files], data=extra)


def zipped(entries):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, data in entries:
            archive.writestr(name, data)
    return buffer.getvalue()


def test_upload_compare_read_delete(client):
    made = upload(client, [("a.java", CODE), ("b.java", RENAMED)], name="Lab 1")
    assert made.status_code == 201
    ident = made.json()["id"]

    result = client.get(f"/api/analyses/{ident}").json()
    assert result["name"] == "Lab 1"
    assert [s["name"] for s in result["submissions"]] == ["a.java", "b.java"]
    assert result["pairs"][0]["score"] > 0.95
    assert result["groups"] == [[0, 1]]

    pair = client.get(f"/api/analyses/{ident}/pairs/1").json()
    assert pair["a"]["name"] == "a.java"
    assert "sumEven" in pair["b"]["source"]
    assert pair["blocks"][0]["a_start"] >= 1
    assert client.get("/api/analyses").json()[0]["id"] == ident

    assert client.delete(f"/api/analyses/{ident}").status_code == 204
    assert client.get(f"/api/analyses/{ident}").status_code == 404
    assert client.get(f"/api/analyses/{ident}/pairs/1").status_code == 404


def test_zip_and_names(client):
    data = zipped([("lab/alice.java", CODE), ("../../bob.java", RENAMED), ("__MACOSX/x.java", CODE),
                   ("notes.txt", b"hi")])
    ident = upload(client, [("class.zip", data)]).json()["id"]
    names = [s["name"] for s in client.get(f"/api/analyses/{ident}").json()["submissions"]]
    assert names == ["lab/alice.java", "bob.java"]


@pytest.mark.parametrize(
    "files, message",
    [
        ([("a.java", CODE)], "at least two"),
        ([("a.java", CODE), ("b.py", b"print()")], "not a .java or .zip"),
        ([("broken.zip", b"not a zip")], "not a zip file"),
        ([("a.java", CODE), ("big.java", b"x" * 200_001)], "larger than"),
        ([("bomb.zip", zipped([("a.java", b" " * 5_000_000), ("b.java", CODE)]))], "larger than"),
        ([("many.zip", zipped([(f"{i}.java", CODE) for i in range(101)]))], "at most 100"),
    ],
)
def test_bad_uploads(client, files, message):
    response = upload(client, files)
    assert response.status_code == 400
    assert message in response.json()["detail"]


def test_bzip2_zip_is_refused(client):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_BZIP2) as archive:
        archive.writestr("a.java", CODE)
        archive.writestr("b.java", CODE)
    response = upload(client, [("class.zip", buffer.getvalue())])
    assert response.status_code == 400 and "compression" in response.json()["detail"]


def test_huge_id(client):
    assert client.get("/api/analyses/99999999999999999999").status_code == 422


def test_very_large_request(client):
    response = upload(client, [("a.java", b"x" * 3_100_000), ("b.java", CODE)])
    assert response.status_code == 413


def test_empty_and_binary_files(client):
    ident = upload(client, [("empty.java", b""), ("binary.java", b"a\0b"), ("c.java", CODE)]).json()["id"]
    result = client.get(f"/api/analyses/{ident}").json()
    assert [s["status"] for s in result["submissions"]] == ["empty", "not_text", "ok"]
    assert result["pairs"] == []


def test_starter_code_is_ignored(client):
    response = client.post(
        "/api/analyses",
        files=[("files", ("a.java", CODE)), ("files", ("b.java", RENAMED)), ("starter", ("s.java", CODE))],
    )
    assert client.get(f"/api/analyses/{response.json()['id']}").json()["pairs"] == []


def test_sample_class(client):
    ident = client.post("/api/sample", content=b"").json()["id"]
    result = client.get(f"/api/analyses/{ident}").json()
    names = [s["name"] for s in result["submissions"]]
    groups = sorted(sorted(names[i] for i in group) for group in result["groups"])
    assert groups == [["student01.java", "student04.java", "student07.java"], ["student03.java", "student08.java"]]


@pytest.mark.parametrize("error", [ValueError, UnicodeDecodeError("utf-8", b"\xff", 0, 1, "bad"), OSError])
def test_damaged_zip_is_a_clear_error(client, monkeypatch, error):
    def explode(*args, **kwargs):
        raise error

    monkeypatch.setattr(zipfile.ZipFile, "__init__", explode)
    response = upload(client, [("class.zip", b"PK")])
    assert response.status_code == 400 and "not a zip file" in response.json()["detail"]


def test_limits_apply_across_zips(client):
    one = zipped([(f"{i}.java", b" " * 190_000) for i in range(5)])
    response = upload(client, [("one.zip", one), ("two.zip", one)])
    assert response.status_code == 400 and "add up to more" in response.json()["detail"]


def test_starter_too_long(client):
    response = client.post(
        "/api/analyses",
        files=[("files", ("a.java", CODE)), ("files", ("b.java", RENAMED)),
               ("starter", ("s.java", b"x;" * 15_000))],
    )
    assert response.status_code == 400 and "starter" in response.json()["detail"]


def test_cut_list_says_how_many_matched(client):
    ident = upload(client, [(f"{i}.java", CODE) for i in range(30)]).json()["id"]
    result = client.get(f"/api/analyses/{ident}").json()
    assert len(result["pairs"]) == 200 and result["scored_pairs"] == 435


def test_other_websites_are_kept_out(client):
    assert client.get("/api/analyses", headers={"Host": "evil.example"}).status_code == 403
    for origin in ("https://evil.example", "null", "http://localhost:9999"):
        assert client.post("/api/sample", content=b"", headers={"Origin": origin}).status_code == 403
    same = client.post("/api/sample", content=b"", headers={"Origin": "http://localhost:8001"})
    assert same.status_code == 201
    assert client.delete("/api/analyses/1", headers={"Origin": "https://evil.example"}).status_code == 403
    for host in ("127.0.0.1:8001", "192.168.1.5:8001", "[::1]:8001"):
        assert client.get("/api/analyses", headers={"Host": host}).status_code == 200


def test_security_headers(client):
    headers = client.get("/api/limits").headers
    assert "frame-ancestors 'none'" in headers["content-security-policy"]
    assert headers["x-content-type-options"] == "nosniff"
