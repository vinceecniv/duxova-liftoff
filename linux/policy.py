#!/usr/bin/env python3
"""The question for the password, in every language. Usage: policy.py <path of rpi-imager-writer> > FILE.policy"""
import json, sys
from pathlib import Path
from xml.sax.saxutils import escape
texts = json.loads((Path(__file__).parent.parent / "i18n/texts.json").read_text())["ask_permission"]
code = {"pt": "pt_BR", "zh": "zh_CN"}
lines = "\n".join(f'    <message{"" if k == "en" else f" xml:lang=\"{code.get(k, k)}\""}>{escape(v)}</message>' for k, v in texts.items())
print(f'''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE policyconfig PUBLIC "-//freedesktop//DTD PolicyKit Policy Configuration 1.0//EN" "http://www.freedesktop.org/standards/PolicyKit/1/policyconfig.dtd">
<policyconfig>
  <vendor>Duxova</vendor>
  <action id="io.github.vinceecniv.DuxovaLiftoff.write">
    <description>Write a USB drive</description>
{lines}
    <icon_name>io.github.vinceecniv.DuxovaLiftoff</icon_name>
    <defaults><allow_any>auth_admin</allow_any><allow_inactive>auth_admin</allow_inactive><allow_active>auth_admin</allow_active></defaults>
    <annotate key="org.freedesktop.policykit.exec.path">{escape(sys.argv[1])}</annotate>
  </action>
</policyconfig>''')
