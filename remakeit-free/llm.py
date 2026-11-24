"""Optional LLM helper. Works with any OpenAI-compatible endpoint (Ollama, LM Studio, Groq free tier...).
Set LLM_BASE_URL (e.g. http://localhost:11434/v1), LLM_MODEL (e.g. llama3.1) and optionally LLM_API_KEY."""
import os, requests

def available() -> bool:
    return bool(os.getenv("LLM_BASE_URL"))

def chat(prompt: str, system: str = "Tu es un expert des vidéos courtes virales.") -> str:
    r = requests.post(
        os.environ["LLM_BASE_URL"].rstrip("/") + "/chat/completions",
        headers={"Authorization": "Bearer " + os.getenv("LLM_API_KEY", "none")},
        json={"model": os.getenv("LLM_MODEL", "llama3.1"),
              "messages": [{"role": "system", "content": system}, {"role": "user", "content": prompt}]},
        timeout=180)
    r.raise_for_status()
    return r.json()["choices"][0]["message"]["content"].strip()
