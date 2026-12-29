#!/usr/bin/env python3
"""Checks that every text the player reads is translated.

The texts are the string literals of the game's scripts that read as words
(a capital or a space in them), joined where the script joins them with +,
and the names, labels and descriptions the data files give the game
(data_texts()). Each must be a msgid of every app/godot/translations/*.po,
with a translation holding the same placeholders. A msgid nobody asks for any more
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

# The extension's answers and the breakages' names: what it returns as words.
ANSWERS = ROOT / "app/godot/extension/src/tractor_pull_event.cpp"
# Single lower-case words, which read as names in the code: the kinds of pull
# (EventTexts.KINDS), the breakages of one word (ANSWERS), and the ends of
# the pit board's sliders and its track's words (setup_screen.gd), the lane's sides
# (track_screen.gd) and the restart button (drive_controls.gd).
ASKED = [
    "pull", "re-pull", "pull-off", "bearings", "piston",
    "rear", "front", "soft", "hard", "low", "top", "start", "sled", "rich", "lean", "most",
    "open", "capped", "sharpest", "fair", "high", "firm", "left", "right", "again",
]
# The scripts that build the 3D world: their literals are the models' and
# nodes' names. The words on its boards and flags stay as they are; the
# scoreboard's number is written as the language writes it.
WORLD = {"art", "people", "pickup_view", "sled_view", "sponsors", "track_marks",
         "tractor_view", "venue_view", "warm_up"}
# Names that stay as they are: the languages' own, the engine's, and a unit.
OWN_NAMES = {"English", "Nederlands", "Tractor Pulling", "Godot", "kW"}
DEVELOPERS = re.compile(r"\b(print|printerr|push_error|push_warning|assert)\(")
NOT_A_TEXT = "# not a text"
LITERAL = re.compile(r'"(?:[^"\\]|\\.)*"')
PLACEHOLDER = re.compile(r"%[-+0]*\d*(?:\.\d+)?[a-z]|\{\w+\}")


def placeholders(text):
    """A text's placeholders, sorted; %% is a per cent sign."""
    return sorted(PLACEHOLDER.findall(text.replace("%%", "")))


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
        for escaped in filter(None, call.groups()):
            text = ast.literal_eval(f'"{escaped}"')
            found.setdefault(text, f"{path.name}:{source.count(chr(10), 0, call.start()) + 1}")
    return found


def answers():
    """What the extension returns in more words than one; "no such part" and
    the like answer the game's own mistakes, not the player."""
    source = ANSWERS.read_text(encoding="utf-8")
    return re.findall(r'return "((?!no )[a-z]+(?: [a-z\',]+)+)"', source)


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
        for upgrade in garage.get("upgrades", []):
            found.setdefault(upgrade["name"], path.name)
            for level in upgrade["levels"]:
                found.setdefault(level["label"], path.name)
        for choice in garage.get("choices", []):
            found.setdefault(choice["name"], path.name)
            for alternative in choice["alternatives"]:
                found.setdefault(alternative["label"], path.name)
        for stage in garage.get("maintenance", {}).get("stages", []):
            found.setdefault(stage["name"], path.name)
    # A track's tip, and its name as Pull.track_name_of() reads its file's.
    for path in sorted((ROOT / "data/tracks").glob("*.toml")):
        track = tomllib.loads(path.read_text(encoding="utf-8"))["track"]
        found.setdefault(" ".join(w[:1].upper() + w[1:] for w in path.stem.split("_")), path.name)
        found.setdefault(track["setup_tip"], path.name)
    for path in sorted((ROOT / "data/seasons").glob("*.toml")):
        for event in tomllib.loads(path.read_text(encoding="utf-8"))["season"]["events"]:
            found.setdefault(event["name"], path.name)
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
    asked.update({text: ANSWERS.name for text in answers()})
    asked.update(data_texts())
    for path in sorted(SCRIPTS.glob("*.gd")):
        if path.stem in WORLD:
            continue
        asked.update(script_texts(path))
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
            wanted = placeholders(many or one)
            for translation in translations:
                if not translation:
                    failures.append(f"{path.name}: {one!r} is not translated")
                elif placeholders(translation) != wanted:
                    failures.append(f"{path.name}: {one!r}: other placeholders in {translation!r}")
        if not failures:
            print(f"{path.name}: {len(asked)} texts, all translated")
    for failure in failures:
        print(failure, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
