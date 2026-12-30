"""Builds the game's rules database (Brave New World, no mods) from the player's own install.

usage: build_database.py <Civ V folder> <output.db>

The result holds game data, so keep it out of the repo.
"""
import os
import re
import sqlite3
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def parse(path):
    """An XML file's root. Text keeps its Windows line ends, as in the game's parser."""
    data = re.sub(rb">[^<]*[^<\s][^<]*<", lambda text: text[0].replace(b"\r", b"&#13;"), path.read_bytes())
    return ET.fromstring(data)


def rules_files(folder):
    """Rules XML files under a folder, without scenarios and text."""
    for path in sorted(folder.rglob("*")):
        parts = [part.lower() for part in path.relative_to(folder).parts]
        if path.suffix.lower() == ".xml" and not any("scenario" in part or part in ("text", "newtext") for part in parts):
            yield path


def load_order(game):
    """Files in the order the game loads them. A package's file replaces an earlier one of the same name."""
    assets = game / "Assets"
    brave_new_world = assets / "DLC" / "Expansion2"
    packages = [assets / "DLC" / name for name in (
        "Shared", "DLC_Deluxe", "DLC_01", "DLC_02", "DLC_03", "DLC_04", "DLC_05", "DLC_06",
        "DLC_SP_Maps", "DLC_SP_Maps_2", "DLC_SP_Maps_3", "Expansion")] + [brave_new_world]

    listed = []
    for package in packages:
        for manifest in sorted(package.glob("*.Civ5Pkg")):
            listed += [node.text.strip() for node in ET.parse(manifest).getroot().iter("GameData") if node.text]

    base = {path.name.lower(): path for path in rules_files(assets / "Gameplay" / "XML")}
    found = dict(base)
    for package in packages:
        for path in package.rglob("*"):
            if path.suffix.lower() == ".xml":
                found[path.name.lower()] = path
    # Tables that only exist in the expansion, such as beliefs, aren't listed in its manifest.
    for path in rules_files(brave_new_world / "Gameplay" / "XML"):
        base.setdefault(path.name.lower(), path)

    later = [name.lower() for name in listed if not name.startswith("UnitUISounds")]
    names = [name for name in base if name not in set(later)] + later
    for name in later:
        if name not in found:
            print(f"missing file: {name}")
    return [found[name] for name in names if name in found]


def quoted(name):
    return '"' + name.replace('"', '""') + '"'


class Builder:
    def __init__(self, path):
        self.db = sqlite3.connect(path)
        self.db.isolation_level = None
        self.db.execute("PRAGMA synchronous=OFF")
        self.booleans = {}
        self.problems = []

    def run(self, where, sql, values=()):
        try:
            self.db.execute(sql, values)
        except sqlite3.Error as error:
            self.problems.append(f"{where}: {error}: {sql[:100]} {values[:3]}")

    def create(self, where, node):
        columns = []
        for column in node.iter("Column"):
            get = column.get
            kind = get("type", "text")
            text = f"{quoted(get('name'))} {kind}"
            if get("primarykey") == "true":
                text += " PRIMARY KEY"
            if get("autoincrement") == "true":
                text += " AUTOINCREMENT"
            if get("notnull") == "true":
                text += " NOT NULL"
            if get("unique") == "true":
                text += " UNIQUE"
            default = get("default")
            if default is not None:
                if default.upper() != "NULL":
                    default = {"true": "1", "false": "0"}.get(default.lower(), default)
                    default = "'" + default.replace("'", "''") + "'"
                text += f" DEFAULT {default}"
            if get("reference"):
                text += f" REFERENCES {get('reference')}"
            columns.append(text)
        self.run(where, f"CREATE TABLE IF NOT EXISTS {quoted(node.get('name'))} ({', '.join(columns)})")

    def is_boolean(self, table, column):
        key = table.lower()
        if key not in self.booleans:
            info = self.db.execute(f"PRAGMA table_info({quoted(table)})")
            self.booleans[key] = {row[1].lower() for row in info if row[2].lower() in ("boolean", "bool")}
        return column.lower() in self.booleans[key]

    def fields(self, table, node):
        """Column names and values, written as attributes or as child elements."""
        pairs = list(node.attrib.items()) + [(child.tag, (child.text or "").strip(" \t\r\n")) for child in node]
        for i, (name, value) in enumerate(pairs):
            if name.lower() == "id" and value == "":
                pairs[i] = (name, None)
            if self.is_boolean(table, name) and value.lower() in ("true", "false"):
                pairs[i] = (name, int(value.lower() == "true"))
        return [name for name, _ in pairs], [value for _, value in pairs]

    def condition(self, table, node):
        names, values = self.fields(table, node) if node is not None else ([], [])
        text = " AND ".join(f"{quoted(name)} = ?" for name in names)
        return (f" WHERE {text}" if text else ""), values

    def fill(self, where, table, node):
        name = quoted(table)
        if node.tag == "Delete":
            text, values = self.condition(table, node)
            self.run(where, f"DELETE FROM {name}{text}", values)
        elif node.tag == "Update":
            columns, values = self.fields(table, node.find("Set"))
            text, wanted = self.condition(table, node.find("Where"))
            self.run(where, f"UPDATE {name} SET {', '.join(quoted(c) + ' = ?' for c in columns)}{text}", values + wanted)
        else:
            verb = {"Row": "INSERT", "Replace": "INSERT OR REPLACE", "InsertOrAbort": "INSERT OR IGNORE"}[node.tag]
            columns, values = self.fields(table, node)
            if columns:
                marks = ", ".join("?" * len(columns))
                self.run(where, f"{verb} INTO {name} ({', '.join(map(quoted, columns))}) VALUES ({marks})", values)
            else:
                self.run(where, f"{verb} INTO {name} DEFAULT VALUES")


    def load(self, paths):
        """Creates the tables of all files, then fills them. Returns how many files hold game data."""
        documents = []
        for path in paths:
            root = parse(path)
            if root.tag == "GameData":
                documents.append((path.name, root))
        self.db.execute("BEGIN")
        for name, root in documents:
            for node in root.findall("Table"):
                self.create(name, node)
        for name, root in documents:
            for table in root:
                if table.tag not in ("Table", "Index"):
                    for node in table:
                        self.fill(name, table.tag, node)
        self.db.execute("COMMIT")
        return len(documents)


def main():
    game, output = Path(sys.argv[1]), Path(sys.argv[2])
    if output.exists():
        os.remove(output)
    builder = Builder(output)
    builder.db.executescript((game / "Assets/SQL/Civ5EngineDatabaseSchema.sql").read_text("utf-8-sig"))

    count = builder.load(load_order(game))
    for problem in builder.problems:
        print(problem)
    print(f"{count} files, {len(builder.problems)} problems")


if __name__ == "__main__":
    main()
