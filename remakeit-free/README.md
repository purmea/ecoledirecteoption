# Remakeit-free

Version gratuite, locale, à usage **personnel et éducatif** des fonctionnalités de Remakeit.

| Remakeit | Ici (gratuit) |
|---|---|
| URL YouTube → shorts viraux | `yt-dlp` + Whisper local + score de viralité + découpe 9:16 (fond flouté ou recadrage) |
| Sous-titres designs | ASS mot par mot, mot courant surligné |
| Prompt → vidéo virale | script (LLM optionnel) + voix off `edge-tts` + vidéos Pexels / vos clips + musique + sous-titres |
| Voix off réalistes | voix neuronales gratuites `edge-tts` (FR/EN…) |
| Hashtags / description auto | LLM si configuré, sinon extraction de mots-clés |
| Recherche intelligente YouTube | recherche triée par vues/jour |
| Publication automatique | **YouTube Shorts** (API officielle, planification native). TikTok/Instagram : fichiers prêts à poster (leurs API exigent une app approuvée) |
| Dashboard analytics | `/api/stats?ids=…` (stats YouTube) + historique des jobs |
| Veo 3 | payant → non inclus ; branchez un autre générateur dans `generate.py` si vous en avez un |
| Auto cuts / suivi du visage | non implémenté (recadrage centre uniquement) |

## Lancer (sur votre machine, Python 3.10+ et ffmpeg)
```bash
cd remakeit-free
pip install -r requirements.txt
uvicorn app:app --port 8000     # puis ouvrir http://localhost:8000
```

## Options (variables d'environnement, toutes facultatives)
- `LLM_BASE_URL`, `LLM_MODEL`, `LLM_API_KEY` : n'importe quelle API compatible OpenAI, ex. Ollama `http://localhost:11434/v1` + `llama3.1`. Améliore scripts, notation des moments, titres.
- `PEXELS_API_KEY` : vidéos de stock gratuites pour « Prompt → vidéo ». Sinon, déposez des `.mp4` dans `assets/clips/` (et des `.mp3` dans `assets/music/`).
- Publication YouTube : mettez `client_secret.json` (OAuth « application de bureau », Google Cloud, gratuit) dans ce dossier.

## Limites / avertissement
Ne clippez que du contenu dont vous avez les droits ou l'autorisation : télécharger et republier la vidéo d'autrui peut enfreindre le droit d'auteur et les CGU de YouTube. Le code est écrit de zéro, sans rien reprendre de Remakeit.
