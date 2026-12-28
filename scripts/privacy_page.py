#!/usr/bin/env python3
"""Makes the web page of the privacy policy from the game's own texts.

    scripts/privacy_page.py <page.html>

Google Play asks for the policy on a public page and in the app. The texts
are app/godot/licences/PRIVACY-<language>.txt, which the game shows
(LicencesScreen); this puts every language on one page, which
scripts/godot_export.sh adds to the web game and CI publishes with it. In
the texts the first paragraph is the title, and one that does not end like a
sentence a heading; the lines of a list start with a bullet.
"""

import html
import pathlib
import re
import sys

TEXTS = pathlib.Path(__file__).resolve().parent.parent / "app/godot/licences"
# The languages in the page's order, each named as its readers do.
LANGUAGES = {"en": "English", "nl": "Nederlands"}
BULLET = "• "
# As in LicencesScreen, so the game has the same headings.
SENTENCE_ENDS = (".", ":", ";", "?", "!")
# The sites the texts name, without https:// for the game's sake.
MAIL = re.compile(r"\b[\w.]+@[\w.]+\.\w+")
SITE = re.compile(r"(?<!@)\b(?:[a-z]+\.)?(?:github|google)\.com(?:/[A-Za-z][\w/-]*)?")

STYLE = """
body { font: 17px/1.55 system-ui, sans-serif; color: #1c2028; background: #fff;
       max-width: 44rem; margin: 0 auto; padding: 1.5rem 1.2rem 4rem; }
h1 { font-size: 1.7rem; line-height: 1.25; } h2 { font-size: 1.15rem; margin-top: 1.8rem; }
section + section { margin-top: 4rem; border-top: 1px solid #ccc; padding-top: 1rem; }
@media (prefers-color-scheme: dark) {
  body { color: #e8eaf0; background: #1b1e26; } a { color: #8fb7ff; } }
"""


def line_html(line: str) -> str:
    out = SITE.sub(lambda m: f'<a href="https://{m[0]}">{m[0]}</a>', html.escape(line))
    return MAIL.sub(lambda m: f'<a href="mailto:{m[0]}">{m[0]}</a>', out)


def text_html(text: str) -> str:
    out = []
    for paragraph in text.strip().split("\n\n"):
        lines = paragraph.splitlines()
        if paragraph.startswith(BULLET):
            items = "".join(f"<li>{line_html(li.removeprefix(BULLET))}</li>" for li in lines)
            out.append(f"<ul>{items}</ul>")
        elif out and paragraph.endswith(SENTENCE_ENDS):
            out.append(f"<p>{line_html(' '.join(lines))}</p>")
        else:
            level = 2 if out else 1
            out.append(f"<h{level}>{html.escape(paragraph, quote=False)}</h{level}>")
    return "\n".join(out)


def page() -> str:
    texts = {
        code: (TEXTS / f"PRIVACY-{code}.txt").read_text(encoding="utf-8") for code in LANGUAGES
    }
    links = " · ".join(f'<a href="#{code}">{name}</a>' for code, name in LANGUAGES.items())
    sections = "\n".join(
        f'<section id="{code}" lang="{code}">\n{text_html(text)}\n</section>'
        for code, text in texts.items()
    )
    title = html.escape(texts["en"].partition("\n")[0])
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title>
<style>{STYLE}</style>
</head>
<body>
<nav>{links}</nav>
{sections}
</body>
</html>
"""


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <page.html>", file=sys.stderr)
        return 2
    pathlib.Path(sys.argv[1]).write_text(page(), encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
