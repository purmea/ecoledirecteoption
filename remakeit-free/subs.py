"""Styled word-by-word subtitles (ASS), TikTok style: 3-4 words on screen, current word highlighted."""

def _t(s: float) -> str:
    h, m = int(s // 3600), int(s % 3600 // 60)
    return f"{h}:{m:02d}:{s % 60:05.2f}"

def build_ass(words, path, per_chunk=4, font="Arial Black", size=84, color="&H00FFFFFF", hl="&H0000E5FF"):
    """words: list of {w, s, e} with times relative to the clip start."""
    head = ("[Script Info]\nScriptType: v4.00+\nPlayResX: 1080\nPlayResY: 1920\n\n[V4+ Styles]\n"
            "Format: Name,Fontname,Fontsize,PrimaryColour,SecondaryColour,OutlineColour,BackColour,Bold,Italic,Underline,"
            "StrikeOut,ScaleX,ScaleY,Spacing,Angle,BorderStyle,Outline,Shadow,Alignment,MarginL,MarginR,MarginV,Encoding\n"
            f"Style: Default,{font},{size},{color},{color},&H00000000,&H64000000,-1,0,0,0,100,100,0,0,1,6,2,2,60,60,520,1\n\n"
            "[Events]\nFormat: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text\n")
    lines = []
    for i in range(0, len(words), per_chunk):
        chunk = words[i:i + per_chunk]
        for j, w in enumerate(chunk):
            start = w["s"]
            end = chunk[j + 1]["s"] if j + 1 < len(chunk) else w["e"]
            text = " ".join((f"{{\\c{hl}}}{x['w']}{{\\c{color}}}" if k == j else x["w"]) for k, x in enumerate(chunk)).upper()
            lines.append(f"Dialogue: 0,{_t(start)},{_t(max(end, start + 0.05))},Default,,0,0,0,,{text}")
    open(path, "w", encoding="utf-8").write(head + "\n".join(lines) + "\n")
