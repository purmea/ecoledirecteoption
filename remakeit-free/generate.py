"""Prompt -> vertical video: script (LLM optional) + free neural voice (edge-tts) + stock/own footage + music + subtitles."""
import asyncio, math, os, random, re, subprocess
from pathlib import Path
import requests, llm
from subs import build_ass
from meta import make_meta, keywords

ASSETS = Path(__file__).parent / "assets"

def write_script(prompt: str) -> str:
    if llm.available():
        return llm.chat("Écris un script de short viral de ~90 mots (30-40 s), phrase d'accroche forte au début, "
                        "ton oral et rythmé, sans titres ni indications scéniques, dans la langue du sujet.\nSujet: " + prompt)
    return prompt  # no LLM configured: the prompt IS the script

async def _tts(text, voice, mp3):
    import edge_tts
    com = edge_tts.Communicate(text, voice, boundary="WordBoundary")
    words, audio = [], bytearray()
    async for ch in com.stream():
        if ch["type"] == "audio":
            audio += ch["data"]
        elif ch["type"] == "WordBoundary":
            s = ch["offset"] / 1e7
            words.append({"w": ch["text"], "s": s, "e": s + ch["duration"] / 1e7})
    Path(mp3).write_bytes(bytes(audio))
    return words

def _pexels(query, dest: Path, n=3):
    key = os.getenv("PEXELS_API_KEY")
    if not key:
        return []
    r = requests.get("https://api.pexels.com/videos/search", headers={"Authorization": key},
                     params={"query": query, "orientation": "portrait", "per_page": n}, timeout=30)
    files = []
    for i, v in enumerate(r.json().get("videos", [])):
        best = sorted(v["video_files"], key=lambda f: abs((f.get("width") or 0) - 1080))[0]
        p = dest / f"stock_{i}.mp4"
        p.write_bytes(requests.get(best["link"], timeout=120).content)
        files.append(p)
    return files

def _dur(p):
    return float(subprocess.check_output(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(p)]).strip())

def run_generate(prompt, workdir: Path, voice="fr-FR-HenriNeural", log=print):
    workdir.mkdir(parents=True, exist_ok=True)
    log("Écriture du script…"); script = re.sub(r"\s+", " ", write_script(prompt)).strip()
    log("Voix off…"); words = asyncio.run(_tts(script, voice, workdir / "voice.mp3"))
    total = _dur(workdir / "voice.mp3") + 0.4
    log("Visuels…")
    clips = _pexels(" ".join(keywords(prompt + " " + script, 2)), workdir) + sorted((ASSETS / "clips").glob("*.mp4"))
    seg_len, nseg = 5, math.ceil(total / 5)
    parts = []
    for i in range(nseg):
        p = workdir / f"seg_{i}.mp4"
        if clips:
            c = clips[i % len(clips)]
            start = random.uniform(0, max(0, _dur(c) - seg_len - 0.1))
            inp = ["-ss", f"{start:.2f}", "-i", str(c)]
            vf = "scale=1080:1920:force_original_aspect_ratio=increase,crop=1080:1920,setsar=1,fps=30"
        else:  # no footage at all: animated gradient
            inp = ["-f", "lavfi", "-i", f"gradients=s=1080x1920:d={seg_len}:speed=0.02:c0=0x1e3a8a:c1=0x9333ea"]
            vf = "fps=30"
        subprocess.run(["ffmpeg", "-y", *inp, "-t", str(seg_len), "-vf", vf, "-an", "-c:v", "libx264", "-preset", "veryfast", str(p)],
                       check=True, capture_output=True)
        parts.append(p)
    (workdir / "list.txt").write_text("".join(f"file '{p.name}'\n" for p in parts))
    build_ass(words, workdir / "sub.ass")
    music = sorted((ASSETS / "music").glob("*.mp3"))
    cmd = ["ffmpeg", "-y", "-f", "concat", "-safe", "0", "-i", "list.txt", "-i", "voice.mp3"]
    if music:
        cmd += ["-stream_loop", "-1", "-i", str(random.choice(music).resolve())]
        aud = "[2:a]volume=0.12[m];[1:a][m]amix=inputs=2:duration=first[a]"
    else:
        aud = "[1:a]anull[a]"
    cmd += ["-filter_complex", f"[0:v]subtitles=sub.ass[v];{aud}", "-map", "[v]", "-map", "[a]", "-t", f"{total:.2f}",
            "-c:v", "libx264", "-preset", "veryfast", "-crf", "21", "-pix_fmt", "yuv420p", "-c:a", "aac", "short.mp4"]
    log("Montage final…")
    subprocess.run(cmd, check=True, capture_output=True, cwd=workdir)
    return {"script": script, "clips": [{"file": str(workdir / "short.mp4"), **make_meta(script)}]}
