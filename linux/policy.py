#!/usr/bin/env python3
"""The questions for the password, in every language. Usage: policy.py <folder of the helpers> > FILE.policy"""
import json, sys
from pathlib import Path
from xml.sax.saxutils import escape

texts = json.loads((Path(__file__).parent.parent / "i18n/texts.json").read_text())
code = {"pt": "pt_BR", "zh": "zh_CN"}


def action(name, description, key, program):
    language = lambda k: "" if k == "en" else ' xml:lang="' + code.get(k, k) + '"'
    lines = "\n".join(f"    <message{language(k)}>{escape(v)}</message>" for k, v in texts[key].items())
    return f'''  <action id="io.github.vinceecniv.DuxovaLiftoff.{name}">
    <description>{description}</description>
{lines}
    <icon_name>io.github.vinceecniv.DuxovaLiftoff</icon_name>
    <defaults><allow_any>auth_admin</allow_any><allow_inactive>auth_admin</allow_inactive><allow_active>auth_admin</allow_active></defaults>
    <annotate key="org.freedesktop.policykit.exec.path">{escape(sys.argv[1])}/{program}</annotate>
  </action>'''


print(f'''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE policyconfig PUBLIC "-//freedesktop//DTD PolicyKit Policy Configuration 1.0//EN" "http://www.freedesktop.org/standards/PolicyKit/1/policyconfig.dtd">
<policyconfig>
  <vendor>Duxova</vendor>
{action("write", "Write a USB drive", "ask_permission", "rpi-imager-writer")}
{action("start", "Start once from a USB drive", "ask_start", "start-from-drive")}
</policyconfig>''')
