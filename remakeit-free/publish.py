"""Publishing. YouTube Shorts via the official Data API (free). Scheduling uses YouTube's native publishAt.
TikTok / Instagram require an approved developer app, so for those the app exports ready-to-post files + captions."""
import os
from pathlib import Path

SCOPES = ["https://www.googleapis.com/auth/youtube.upload", "https://www.googleapis.com/auth/youtube.readonly"]
BASE = Path(__file__).parent

def _service():
    from google.auth.transport.requests import Request
    from google.oauth2.credentials import Credentials
    from google_auth_oauthlib.flow import InstalledAppFlow
    from googleapiclient.discovery import build
    tok = BASE / "token.json"
    creds = Credentials.from_authorized_user_file(tok, SCOPES) if tok.exists() else None
    if not creds or not creds.valid:
        if creds and creds.expired and creds.refresh_token:
            creds.refresh(Request())
        else:
            creds = InstalledAppFlow.from_client_secrets_file(str(BASE / "client_secret.json"), SCOPES).run_local_server(port=0)
        tok.write_text(creds.to_json())
    return build("youtube", "v3", credentials=creds)

def upload_youtube(file, title, description, tags, publish_at=None):
    """publish_at: RFC3339 UTC, e.g. 2026-12-01T18:00:00Z (video stays private until then)."""
    from googleapiclient.http import MediaFileUpload
    status = {"privacyStatus": "private" if publish_at else "public", "selfDeclaredMadeForKids": False}
    if publish_at:
        status["publishAt"] = publish_at
    body = {"snippet": {"title": title[:100], "description": description + "\n#Shorts", "tags": tags, "categoryId": "22"}, "status": status}
    r = _service().videos().insert(part="snippet,status", body=body, media_body=MediaFileUpload(file, resumable=True)).execute()
    return {"id": r["id"], "url": f"https://youtube.com/shorts/{r['id']}"}

def stats(video_ids):
    """Analytics dashboard data (views / likes / comments) for published videos."""
    r = _service().videos().list(part="statistics,snippet", id=",".join(video_ids)).execute()
    return [{"id": v["id"], "title": v["snippet"]["title"], **v["statistics"]} for v in r["items"]]
