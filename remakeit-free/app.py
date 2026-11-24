"""Remakeit-free: local web app. Run: uvicorn app:app --port 8000"""
import json, sqlite3, threading, time, traceback, uuid
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from fastapi import FastAPI, HTTPException
from fastapi.responses import FileResponse
from fastapi.staticfiles import StaticFiles
from pydantic import BaseModel

BASE = Path(__file__).parent
OUT = BASE / "output"; OUT.mkdir(exist_ok=True)
db = sqlite3.connect(BASE / "jobs.db", check_same_thread=False)
db.execute("create table if not exists jobs(id text primary key, kind text, input text, status text, log text, result text, created real)")
lock = threading.Lock()
pool = ThreadPoolExecutor(max_workers=1)  # one heavy job at a time
app = FastAPI(title="Remakeit-free")

def _set(id, **kw):
    with lock:
        for k, v in kw.items():
            db.execute(f"update jobs set {k}=? where id=?", (v if isinstance(v, str) else json.dumps(v), id))
        db.commit()

def _work(id, kind, p):
    logs = []
    def log(m): logs.append(m); _set(id, log="\n".join(logs))
    try:
        _set(id, status="running")
        wd = OUT / id
        if kind == "clip":
            import pipeline
            res = pipeline.run_clipping(p["input"], wd, p.get("n", 3), p.get("mode", "blur"), p.get("model", "small"), p.get("lang") or None, log)
        else:
            import generate
            res = generate.run_generate(p["input"], wd, p.get("voice", "fr-FR-HenriNeural"), log)
        for c in res["clips"]:
            c["url"] = "/media/" + str(Path(c["file"]).relative_to(OUT))
        _set(id, status="done", result=res)
    except Exception as e:
        _set(id, status="error", log="\n".join(logs) + "\n" + "".join(traceback.format_exception_only(type(e), e)) + (getattr(e, "stderr", b"") or b"").decode(errors="ignore")[-800:])

class Job(BaseModel):
    kind: str            # "clip" | "generate"
    input: str           # YouTube URL / local path / prompt
    n: int = 3
    mode: str = "blur"   # blur | crop
    model: str = "small" # whisper size
    lang: str = ""
    voice: str = "fr-FR-HenriNeural"

@app.post("/api/jobs")
def create(j: Job):
    if j.kind not in ("clip", "generate"):
        raise HTTPException(400, "kind invalide")
    id = uuid.uuid4().hex[:10]
    with lock:
        db.execute("insert into jobs values(?,?,?,?,?,?,?)", (id, j.kind, j.input, "queued", "", "", time.time())); db.commit()
    pool.submit(_work, id, j.kind, j.model_dump())
    return {"id": id}

def _row(r):
    return {"id": r[0], "kind": r[1], "input": r[2], "status": r[3], "log": r[4], "result": json.loads(r[5]) if r[5] else None, "created": r[6]}

@app.get("/api/jobs")
def jobs():
    return [_row(r) for r in db.execute("select * from jobs order by created desc limit 50")]

@app.get("/api/search")
def search(q: str, n: int = 12):
    """Smart YouTube search: sorts results by views-per-day to surface what is trending."""
    import yt_dlp
    with yt_dlp.YoutubeDL({"quiet": True, "extract_flat": False, "skip_download": True}) as y:
        info = y.extract_info(f"ytsearch{n}:{q}", download=False)
    out = []
    for e in info["entries"]:
        age = max(1, (time.time() - time.mktime(time.strptime(e.get("upload_date") or "20200101", "%Y%m%d"))) / 86400)
        out.append({"title": e["title"], "url": e["webpage_url"], "views": e.get("view_count") or 0, "duration": e.get("duration"),
                    "channel": e.get("channel"), "views_per_day": round((e.get("view_count") or 0) / age)})
    return sorted(out, key=lambda x: -x["views_per_day"])

class Pub(BaseModel):
    file: str; title: str; description: str = ""; tags: list[str] = []
    publish_at: str | None = None  # 2026-12-01T18:00:00Z

@app.post("/api/publish/youtube")
def pub(p: Pub):
    import publish
    f = (OUT / p.file.removeprefix("/media/")).resolve()
    if OUT.resolve() not in f.parents:
        raise HTTPException(400, "fichier invalide")
    return publish.upload_youtube(str(f), p.title, p.description, p.tags, p.publish_at)

@app.get("/api/stats")
def stats(ids: str):
    import publish
    return publish.stats(ids.split(","))

app.mount("/media", StaticFiles(directory=OUT), name="media")
@app.get("/")
def index(): return FileResponse(BASE / "static" / "index.html")
