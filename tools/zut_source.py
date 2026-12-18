"""Read ZUT declarations for the site and tests. Match protectZutBodies in template.cpp."""
import re
import xml.etree.ElementTree as ET

TOKEN = re.compile(r"""<!--.*?-->|<\?.*?\?>|<!\[CDATA\[.*?\]\]>|<(/?)([^\s/>]+)(?:[^'">]|"[^"]*"|'[^']*')*>""", re.S)


def read_zut(path):
    source = path.read_text("utf-8-sig")
    pos = depth = 0
    xml = []
    while True:
        start = source.find("<", pos)
        if start < 0:
            break
        token = TOKEN.match(source, start)
        if not token:
            raise ValueError(f"{path}: malformed tag at {start}")
        xml.append(source[pos:token.end()])
        pos = token.end()
        closing, name = token.groups()
        if not name or token[0].endswith("/>"):
            continue
        if closing:
            depth -= 1
        elif depth == 1 and name in ("template", "script"):
            end = re.compile(r"</" + name + r"[ \t\r\n]*>").search(source, pos)
            if not end:
                raise ValueError(f"{path}: expected </{name}>")
            body = source[pos:end.start()].replace("]]>", "]]]]><![CDATA[>")
            if name == "template" and re.search(r"<template(?=[\s/>])", body):
                raise ValueError(f"{path}: nested <template> or missing </template>")
            xml.extend(("<![CDATA[", body, "]]>", end[0]))
            pos = end.end()
        else:
            depth += 1
    xml.append(source[pos:])
    return ET.fromstring("".join(xml))
