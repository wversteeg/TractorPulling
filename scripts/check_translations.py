#!/usr/bin/env python3
"""Checks that every text the player reads is translated.

The texts are the string literals of the scripts named in CHECKED that read
as words (a capital or a space in them), joined where the script joins them
with +, and the names, labels and descriptions the data files give the game
(DATA). Each must be a msgid of every app/godot/translations/*.po, with a
translation holding the same placeholders. A msgid nobody asks for any more
fails as well, so the files stay clean. What only a developer reads (print,
push_error, assert) is left out by itself; a literal that is no text for the
player is marked with "# not a text" at the end of its line.

    scripts/check_translations.py [--missing]    (the missing msgids alone)
"""

import ast
import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPTS = ROOT / "app/godot/scripts"
TRANSLATIONS = ROOT / "app/godot/translations"

# The scripts whose texts are translated so far.
CHECKED = [
    "back_button", "career_screen", "dealer_screen", "event_texts", "exit_screen",
    "haptics", "haptics_screen", "menu_panel", "pull", "restart_screen", "result_screen",
    "run_save", "settings_screen", "start_screen", "texts", "touch_button", "wear_bar",
]
# What no literal in the scripts shows by itself: what the extension's
# answers say (tractor_pull_event.cpp), where a player can get them, and the
# single lower-case words the scripts look up (EventTexts.KINDS).
ASKED = [
    "pull", "re-pull", "pull-off",
    "You", "not enough money", "not during an event", "painted so already", "not bought yet",
    "bearings", "connecting rod", "head gasket", "piston",
]
# Names that stay as they are: the languages' own.
OWN_NAMES = {"English", "Nederlands", "Tractor Pulling"}
DEVELOPERS = re.compile(r"\b(print|printerr|push_error|push_warning|assert)\(")
NOT_A_TEXT = "# not a text"
LITERAL = re.compile(r'"(?:[^"\\]|\\.)*"')
PLACEHOLDER = re.compile(r"%[-+ 0]*\d*(?:\.\d+)?[a-z]|\{\w+\}")


def strip_comment(line):
    """The line without its comment; a # inside a string stays."""
    at = 0
    while at < len(line):
        if line[at] == '"':
            literal = LITERAL.match(line, at)
            at = literal.end() if literal else at + 1
        elif line[at] == "#":
            return line[:at]
        else:
            at += 1
    return line


def is_text(literal):
    """Whether a literal reads as words rather than as a name in the code."""
    words = PLACEHOLDER.sub("", literal)
    if not re.search(r"[A-Za-z]{2}", words) or re.search(r"://|\.(tscn|gd|toml|cfg)\b", words):
        return False
    return " " in words.strip() or literal != literal.lower()


def script_texts(path):
    """The texts in a script, each with the line it is on."""
    code = []
    developers_depth = 0
    for line in path.read_text(encoding="utf-8").splitlines():
        if NOT_A_TEXT in line:
            code.append("")
            continue
        line = strip_comment(line)
        bare = LITERAL.sub('""', line)
        if developers_depth > 0 or DEVELOPERS.search(bare):
            developers_depth += bare.count("(") - bare.count(")")
            developers_depth = max(developers_depth, 0)
            line = ""
        code.append(line)
    source = "\n".join(code)
    found = {}
    at = 0
    while literal := LITERAL.search(source, at):
        text = ast.literal_eval(literal.group())
        start = literal.start()
        at = literal.end()
        while more := re.compile(r'[\s\\]*\+[\s\\]*("(?:[^"\\]|\\.)*")').match(source, at):
            text += ast.literal_eval(more.group(1))
            at = more.end()
        if is_text(text) and text not in OWN_NAMES:
            found.setdefault(text, f"{path.name}:{source.count(chr(10), 0, start) + 1}")
    # A plural's or a lower-case name's translation asked for by itself.
    for call in re.finditer(r'Texts\.(?:t|n)\((?:"((?:[^"\\]|\\.)*)")(?:,\s*"((?:[^"\\]|\\.)*)")?',
                            source):
        for text in filter(None, call.groups()):
            found.setdefault(text, f"{path.name}:{source.count(chr(10), 0, call.start()) + 1}")
    return found


def data_texts():
    """The names and descriptions the data files give the game."""
    found = {}
    for path in sorted((ROOT / "data/careers").glob("*.toml")):
        career = tomllib.loads(path.read_text(encoding="utf-8"))["career"]
        names = [career["name"]]
        for group in career["classes"]:
            names += [group["name"]] + [level["name"] for level in group["levels"]]
        for name in names:
            found.setdefault(name, path.name)
    for path in sorted((ROOT / "data/garages").glob("*.toml")):
        garage = tomllib.loads(path.read_text(encoding="utf-8"))["garage"]
        dealer = garage.get("dealer", {})
        for model in dealer.get("models", []):
            found.setdefault(model["about"], path.name)
        for paint in dealer.get("paints", []):
            found.setdefault(paint["name"], path.name)
    return found


def po_entries(path):
    """The .po file's (msgctxt, msgid, msgid_plural) with their msgstrs."""
    entries = {}
    entry = {}
    field = None

    def keep():
        if "msgid" in entry:
            key = (entry.pop("msgctxt", None), entry.pop("msgid"), entry.pop("msgid_plural", None))
            if key in entries:
                sys.exit(f"{path.name}: {key[1]!r} is there twice")
            entries[key] = list(entry.values())
        entry.clear()

    for line in path.read_text(encoding="utf-8").splitlines() + [""]:
        if line.startswith("#"):
            continue
        if not line.strip():
            keep()
            continue
        keyword = re.match(r"(msg\w+(?:\[\d\])?)\s+(.*)", line)
        if keyword:
            field = keyword.group(1)
            line = keyword.group(2)
            entry[field] = ""
        entry[field] += ast.literal_eval(line.strip())
    return entries


def main():
    asked = {text: "ASKED" for text in ASKED}
    asked.update(data_texts())
    for name in CHECKED:
        asked.update(script_texts(SCRIPTS / f"{name}.gd"))
    failures = []
    for path in sorted(TRANSLATIONS.glob("*.po")):
        entries = {key: value for key, value in po_entries(path).items() if key[1]}
        known = {text for _, one, many in entries for text in (one, many) if text}
        missing = [text for text in asked if text not in known]
        if "--missing" in sys.argv:
            for text in missing:
                print(f"{asked[text]}\t{text!r}")
            continue
        failures += [f"{path.name}: {asked[text]}: no translation of {text!r}" for text in missing]
        for (context, one, many), translations in entries.items():
            if context is None and one not in asked:
                failures.append(f"{path.name}: nobody asks for {one!r}")
            wanted = sorted(PLACEHOLDER.findall(many or one))
            for translation in translations:
                if not translation:
                    failures.append(f"{path.name}: {one!r} is not translated")
                elif sorted(PLACEHOLDER.findall(translation)) != wanted:
                    failures.append(f"{path.name}: {one!r}: other placeholders in {translation!r}")
        if not failures:
            print(f"{path.name}: {len(asked)} texts, all translated")
    for failure in failures:
        print(failure, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
