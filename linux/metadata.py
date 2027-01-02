#!/usr/bin/env python3
"""The launcher and the AppStream file, in every language. Usage: metadata.py <version> <folder>"""
import json, os, sys, time
from pathlib import Path
from xml.sax.saxutils import escape

here, (version, folder) = Path(__file__).parent, sys.argv[1:]
texts = json.loads((here.parent / "i18n/texts.json").read_text())
code = {"pt": "pt_BR", "zh": "zh_CN"}
day = time.strftime("%Y-%m-%d", time.gmtime(int(os.environ.get("SOURCE_DATE_EPOCH", time.time()))))
name = "com.duxova.Liftoff"


def line(key, tag):
    """One line per language. A summary has no full stop."""
    for k, v in texts[key].items():
        yield k, escape(v.rstrip(".。") if tag == "summary" else v)


def xml(key, tag, indent):
    return "\n".join(f'{indent}<{tag}{"" if k == "en" else f""" xml:lang="{code.get(k, k)}" """.rstrip()}>{v}</{tag}>' for k, v in line(key, tag))


launcher = (here / f"{name}.desktop").read_text()
comment = "\n".join("Comment" + ("" if k == "en" else f"[{code.get(k, k)}]") + "=" + v.rstrip(".。") for k, v in texts["about_more"].items())
Path(folder, f"{name}.desktop").write_text(launcher.replace("@COMMENT@", comment))
Path(folder, f"{name}.metainfo.xml").write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<component type="desktop-application">
  <id>{name}</id>
  <name>Duxova Liftoff</name>
{xml("about_more", "summary", "  ")}
  <developer id="com.duxova"><name>Duxova</name></developer>
  <metadata_license>CC0-1.0</metadata_license>
  <project_license>MIT AND Apache-2.0</project_license>
  <description>
{xml("hero_more", "p", "    ")}
  </description>
  <launchable type="desktop-id">{name}.desktop</launchable>
  <icon type="stock">{name}</icon>
  <categories><category>System</category><category>Utility</category></categories>
  <url type="homepage">https://github.com/duxova/liftoff</url>
  <url type="bugtracker">https://github.com/duxova/liftoff/issues</url>
  <url type="vcs-browser">https://github.com/duxova/liftoff</url>
  <provides><binary>duxova-liftoff</binary></provides>
  <content_rating type="oars-1.1"/>
  <releases><release version="{version}" date="{day}"/></releases>
</component>
''')
