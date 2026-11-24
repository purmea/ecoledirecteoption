"""Clipping: YouTube URL -> viral vertical shorts with subtitles."""
import re, subprocess, json
from pathlib import Path
import llm
from subs import build_ass
from meta import make_meta

POWER = set("""secret incroyable jamais toujours erreur vérité gratuit argent million millions danger choc règle vraiment personne tout rien
pourquoi comment attention faux vrai meilleur pire arrête stop regarde écoute imagine problème solution astuce
secret never always mistake truth free money million danger shocking rule really nobody everything nothing why how warning
fake best worst stop look listen imagine problem solution trick""".split())
HOOK = re.compile(r"^(\s*)(pourquoi|comment|savez|imagine|et si|stop|attention|why|how|what if|did you|never|the secret)", re.I)

def download(url: str, out: Path):
    import yt_dlp
    opts = {"outtmpl": str(out / "source.%(ext)s"), "format": "bv*[height<=1080]+ba/b[height<=1080]/b",
            "merge_output_format": "mp4", "quiet": True, "noplaylist": True}
    with yt_dlp.YoutubeDL(opts) as y:
        info = y.extract_info(url, download=True)
    return out / "source.mp4", info.get("title", "")

def transcribe(video: Path, model="small", lang=None):
    from faster_whisper import WhisperModel
    m = WhisperModel(model, device="auto", compute_type="int8")
    segs, info = m.transcribe(str(video), word_timestamps=True, language=lang, vad_filter=True)
    out = []
    for s in segs:
        out.append({"s": s.start, "e": s.end, "text": s.text.strip(),
                    "words": [{"w": w.word.strip(), "s": w.start, "e": w.end} for w in (s.words or [])]})
    return out

def _score(text: str, dur: float, nwords: int) -> float:
    toks = re.findall(r"\w+", text.lower())
    if not toks:
        return 0
    power = sum(t in POWER for t in toks) / len(toks) * 40
    punct = min(text.count("?") * 3 + text.count("!") * 2, 12)
    hook = 12 if HOOK.match(text) or "?" in text[:120] else 0
    digits = min(len(re.findall(r"\d+", text)) * 1.5, 6)
    rate = nwords / max(dur, 1)
    pace = 8 - abs(rate - 2.8) * 3            # ~2.8 words/s is energetic but clear
    length = 8 - abs(dur - 35) / 4            # sweet spot ~35s
    return power + punct + hook + digits + pace + length

def pick_clips(segs, n=3, min_len=18, max_len=58):
    cands = []
    for i in range(len(segs)):
        for j in range(i, len(segs)):
            dur = segs[j]["e"] - segs[i]["s"]
            if dur > max_len:
                break
            if dur < min_len or not segs[j]["text"].rstrip().endswith((".", "!", "?", "…")):
                continue
            text = " ".join(s["text"] for s in segs[i:j + 1])
            nw = sum(len(s["words"]) for s in segs[i:j + 1])
            cands.append({"s": segs[i]["s"], "e": segs[j]["e"], "text": text, "score": _score(text, dur, nw)})
    cands.sort(key=lambda c: -c["score"])
    if llm.available() and cands:
        top = cands[:12]
        try:
            listing = "\n".join(f"{k}: {c['text'][:300]}" for k, c in enumerate(top))
            ans = llm.chat("Note chaque extrait de 0 à 10 selon son potentiel viral (hook, émotion, valeur). "
                           'Réponds uniquement en JSON: {"0": 7, "1": 3, ...}\n\n' + listing)
            sc = json.loads(re.search(r"\{.*\}", ans, re.S).group(0))
            for k, c in enumerate(top):
                c["score"] += float(sc.get(str(k), 0)) * 4
            cands = sorted(top, key=lambda c: -c["score"]) + cands[12:]
        except Exception:
            pass
    chosen = []
    for c in cands:                           # greedy, no overlap
        if all(c["e"] <= x["s"] or c["s"] >= x["e"] for x in chosen):
            chosen.append(c)
        if len(chosen) == n:
            break
    return sorted(chosen, key=lambda c: c["s"])

def render(src: Path, clip, segs, out: Path, mode="blur", style=None):
    out.parent.mkdir(parents=True, exist_ok=True)
    words = [{"w": w["w"], "s": w["s"] - clip["s"], "e": w["e"] - clip["s"]}
             for s in segs for w in s["words"] if w["s"] >= clip["s"] - 0.01 and w["e"] <= clip["e"] + 0.01]
    ass = out.with_suffix(".ass")
    build_ass(words, ass, **(style or {}))
    if mode == "crop":
        vf = "[0:v]crop=ih*9/16:ih,scale=1080:1920,subtitles={a}[v]"
    else:  # blurred background + full frame centered (nothing gets cut)
        vf = ("[0:v]split=2[a][b];[a]scale=1080:1920:force_original_aspect_ratio=increase,crop=1080:1920,boxblur=25:5[bg];"
              "[b]scale=1080:-2[fg];[bg][fg]overlay=(W-w)/2:(H-h)/2,subtitles={a}[v]")
    vf = vf.format(a=ass.name)
    subprocess.run(["ffmpeg", "-y", "-ss", f"{clip['s']:.2f}", "-t", f"{clip['e'] - clip['s']:.2f}", "-i", str(src.resolve()),
                    "-filter_complex", vf, "-map", "[v]", "-map", "0:a?", "-c:v", "libx264", "-preset", "veryfast",
                    "-crf", "21", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "160k", "-movflags", "+faststart", out.name],
                   check=True, capture_output=True, cwd=out.parent)
    return out

def run_clipping(url_or_file, workdir: Path, n=3, mode="blur", model="small", lang=None, log=print):
    workdir.mkdir(parents=True, exist_ok=True)
    if Path(url_or_file).exists():
        src, title = Path(url_or_file), Path(url_or_file).stem
    else:
        log("Téléchargement…"); src, title = download(url_or_file, workdir)
    log("Transcription (Whisper local)…"); segs = transcribe(src, model, lang)
    log("Recherche des meilleurs moments…"); clips = pick_clips(segs, n)
    results = []
    for k, c in enumerate(clips, 1):
        log(f"Rendu du short {k}/{len(clips)}…")
        f = render(src, c, segs, workdir / f"short_{k}.mp4", mode)
        results.append({"file": str(f), "start": c["s"], "end": c["e"], "score": round(c["score"], 1), **make_meta(c["text"])})
    return {"source_title": title, "clips": results}
