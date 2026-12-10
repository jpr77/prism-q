#!/usr/bin/env bash
# Descarga pluginval en una versión fija (PLUGINVAL_TAG) y comprueba su SHA-256 contra el digest que GitHub
# publica para el asset de la release. Uso: fetch_pluginval.sh Windows|macOS|Linux
set -euo pipefail
os="$1"; : "${PLUGINVAL_TAG:?}"
PY=python3; "$PY" -c "pass" 2>/dev/null || PY=python
asset="pluginval_${os}.zip"
curl -sSfL -o pluginval.zip "https://github.com/Tracktion/pluginval/releases/download/${PLUGINVAL_TAG}/${asset}"
auth=(); [ -n "${GH_TOKEN:-}" ] && auth=(-H "Authorization: Bearer ${GH_TOKEN}")   # evita el límite anónimo de la API
curl -sSfL ${auth[@]+"${auth[@]}"} -H "Accept: application/vnd.github+json" -o pluginval_release.json \
  "https://api.github.com/repos/Tracktion/pluginval/releases/tags/${PLUGINVAL_TAG}"
got=$("$PY" -c "import hashlib;print(hashlib.sha256(open('pluginval.zip','rb').read()).hexdigest())")
want=$("$PY" -c "
import json
a=[x for x in json.load(open('pluginval_release.json'))['assets'] if x['name']=='$asset']
print((a[0].get('digest') or '').replace('sha256:','') if a else '')")
# Hashes fijados (v1.0.4 es anterior a los digests de GitHub): registrados en la primera descarga en CI.
case "${PLUGINVAL_TAG}/${os}" in
  v1.0.4/Windows) pinned=c08e61ce3b96db41636f8ec7e76f4c7e2c13ebdac7fa1b5a1f52b4f32ec715ab ;;
  v1.0.4/Linux)   pinned=c01c49d8063965c4c2dea8324468336768f5c9139e0b1caebde14c2400b55352 ;;
  v1.0.4/macOS)   pinned=3c4c533bda0c5059eea3ddaea752d757ee2025041f0f47e6bcb0e87f6082b29f ;;
  *) pinned="" ;;
esac
echo "pluginval ${PLUGINVAL_TAG} ${asset}: sha256 ${got}"
if [ -n "$pinned" ] && [ "$pinned" != "$got" ]; then
  echo "::error::El SHA-256 de ${asset} no coincide con el fijado en este script (${pinned})"
  exit 1
fi
if [ -n "$want" ] && [ "$want" != "$got" ]; then
  echo "::error::El SHA-256 de ${asset} no coincide con el publicado por GitHub (${want})"
  exit 1
fi
if [ -z "$want" ] && [ -z "$pinned" ]; then
  echo "::warning::Sin digest de GitHub ni hash fijado para ${asset}: se registra el calculado para fijarlo"
fi
rm -rf pv && mkdir pv
if [ "$os" = "macOS" ]; then
  ditto -x -k pluginval.zip pv   # conserva permisos y enlaces del bundle .app
else
  "$PY" -c "import zipfile;zipfile.ZipFile('pluginval.zip').extractall('pv')"
  chmod +x pv/pluginval 2>/dev/null || true
fi
rm -f pluginval.zip pluginval_release.json
