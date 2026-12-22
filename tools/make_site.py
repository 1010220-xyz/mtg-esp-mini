#!/usr/bin/env python3
"""Builds the GitHub Pages site for a release:
  index.html      web installer for new boards (ESP Web Tools)
  manifest.json   what the installer writes (-full.bin at 0x0)
  latest.json     what boards and phones read to find updates
  the .bin files, and the Android app if it was built
Usage: python3 tools/make_site.py <version> <dist dir> <owner/repo> <out dir>"""
import json
import os
import shutil
import sys

ver, dist, repo, out = sys.argv[1:5]
here = os.path.dirname(os.path.abspath(__file__))
update = "mtg-esp-mini-v%s-update.bin" % ver
full = "mtg-esp-mini-v%s-full.bin" % ver
os.makedirs(out, exist_ok=True)
for f in (update, full):
    shutil.copy(os.path.join(dist, f), os.path.join(out, f))
apk = "mtg-esp-mini-v%s.apk" % ver
if os.path.exists(os.path.join(dist, apk)):
    shutil.copy(os.path.join(dist, apk), os.path.join(out, apk))
else:
    apk = ""
json.dump({"version": ver, "update": update, "full": full, "apk": apk,
           "release": "https://github.com/%s/releases/tag/v%s" % (repo, ver)},
          open(os.path.join(out, "latest.json"), "w"), indent=1)
json.dump({"name": "MTG-ESP Mini", "version": ver, "new_install_prompt_erase": True,
           "builds": [{"chipFamily": "ESP32-C3", "parts": [{"path": full, "offset": 0}]}]},
          open(os.path.join(out, "manifest.json"), "w"), indent=1)
page = open(os.path.join(here, "..", "web", "index.html")).read().replace("__REPO__", repo)
open(os.path.join(out, "index.html"), "w").write(page)
open(os.path.join(out, ".nojekyll"), "w").close()
print("site for v%s in %s" % (ver, out))
