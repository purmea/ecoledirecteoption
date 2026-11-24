"""Automatic title / description / hashtags."""
import re, collections, llm

STOP = set("""le la les un une des de du et ou mais donc car que qui quoi dans sur avec pour par pas plus ce cet cette ces je tu il elle on nous vous ils elles
me te se mon ton son ma ta sa mes tes ses est sont a ai as avons ont été être avoir fait faire very the a an and or but to of in on for with is are was were be it this that i you he she we they at as by from so if not have has had do""".split())

def keywords(text, n=5):
    ws = [w for w in re.findall(r"[A-Za-zÀ-ÿ]{4,}", text.lower()) if w not in STOP]
    return [w for w, _ in collections.Counter(ws).most_common(n)]

def make_meta(text: str):
    if llm.available():
        try:
            out = llm.chat("Voici la transcription d'un short. Donne en français: ligne 1 = titre accrocheur (max 70 car.), "
                           "ligne 2 = description courte, ligne 3 = 6 hashtags séparés par des espaces.\n\n" + text[:3000])
            l = [x.strip() for x in out.splitlines() if x.strip()]
            if len(l) >= 3:
                return {"title": l[0].lstrip("#*- ")[:95], "description": l[1],
                        "tags": [h.lstrip("#") for h in l[2].split() if h.startswith("#")][:10]}
        except Exception:
            pass
    kw = keywords(text)
    title = (text.strip().split(".")[0][:80] or "Short viral")
    return {"title": title, "description": title + "\n\n" + " ".join("#" + k for k in kw + ["shorts", "viral", "fyp"]),
            "tags": kw + ["shorts", "viral", "fyp"]}
