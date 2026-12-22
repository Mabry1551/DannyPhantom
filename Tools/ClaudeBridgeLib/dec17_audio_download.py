"""Dec 17: downloads the ElevenLabs sounds, music and voice lines listed in tmp/sfx/audio_urls.json into tmp/sfx/mp3
(name.mp3). Already downloaded ones are skipped. Converting and importing are separate steps (dec17_audio_import.py)."""
import json, os, urllib.request, unreal
d = unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/sfx/"; os.makedirs(d + "mp3", exist_ok=True)
items = json.load(open(d + "audio_urls.json")); got = 0; bad = []
for name, it in items.items():
    out = d + "mp3/" + name + ".mp3"
    if os.path.exists(out) and os.path.getsize(out) > 1000: continue
    for url in (it["url"], it.get("fallback")):
        if not url: continue
        try:
            data = urllib.request.urlopen(url, timeout=40).read(); open(out, "wb").write(data); got += 1; break
        except Exception as e: err = str(e)
    else: bad.append((name, err[:80]))
print("downloaded", got, "failed", bad)
