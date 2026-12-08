#!/usr/bin/env bash
# Prépare la démo pour l'artifact Claude : build, copie dans $1, ouverture directe en mode démo.
set -e
out="${1:?dossier de sortie}"
npm run build >/dev/null
rm -rf "$out" && cp -r dist "$out" && rm -f "$out/sw.js"
python3 - "$out/index.html" <<'PY'
import sys; p = sys.argv[1]; s = open(p).read()
inj = "<script>try{if(!localStorage.getItem('edo:session'))localStorage.setItem('edo:session',JSON.stringify({demo:true}))}catch(e){}</script>"
s = s.replace("<head>", "<head>" + inj, 1).replace("<title>EcoleDirecte Option</title>", "<title>EcoleDirecte Option Démo</title>")
open(p, "w").write(s)
PY
echo "$out"
