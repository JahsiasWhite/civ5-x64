"""Builds the game's text databases (all DLC, no mods) from the player's own install, in the game's own steps.

usage: build_text_database.py <Civ V folder> <output folder>

Makes Localization-BaseGame.db, one database for each package with text, and Localization-Merged.db, which the
game reads. They hold game data, so keep them out of the repo.
"""
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

from build_database import Builder


def in_order(folder):
    """XML files under a folder: each folder's own files first, then its subfolders."""
    entries = sorted(folder.iterdir(), key=lambda path: path.name.lower())
    yield from (path for path in entries if path.is_file() and path.suffix.lower() == ".xml")
    for path in entries:
        if path.is_dir():
            yield from in_order(path)


def packages(game):
    """Name and text files of each package, in the order the game merges them."""
    for manifest in sorted((game / "Assets" / "DLC").glob("*/*.Civ5Pkg"), key=lambda path: path.parent.name.lower()):
        root = ET.parse(manifest).getroot()
        names = [node.text.strip().lower() for node in root.iter("TextData") if node.text]
        if names:
            files = {}
            for path in in_order(manifest.parent):
                files.setdefault(path.name.lower(), []).append(path)
            yield root.findtext("Name/Value"), [path for name in names for path in files.get(name, [])]


def create(output, name, schema):
    path = output / f"Localization-{name}.db"
    path.unlink(missing_ok=True)
    builder = Builder(path)
    builder.db.executescript(schema.read_text("utf-8-sig"))
    return builder


def register_languages(db):
    """Moves each language's own table into LocalizedText, and leaves a view in its place."""
    columns = "Type, TableName, TagColumnName, TextColumnName, GenderColumnName, PluralityColumnName"
    for language, table, tag, text, gender, plurality in db.execute(f"SELECT {columns} FROM Languages").fetchall():
        db.execute("INSERT OR IGNORE INTO LanguagePriorities(LanguageSet, Language, Priority) VALUES(?, ?, 100)",
                   (language, language))
        db.execute(f"INSERT INTO LocalizedText('Language', 'Tag', 'Text', 'Gender', 'Plurality') "
                   f"SELECT '{language}', {tag}, {text}, {gender}, {plurality} from {table}")
        db.execute(f"DROP TABLE {table}")
        db.execute(f"CREATE VIEW {table} AS SELECT Tag, Text, Gender, Plurality from LocalizedText "
                   f"where Language = '{language}'")
        db.execute(f"CREATE TRIGGER {table}_insert INSTEAD OF INSERT ON {table} BEGIN "
                   f"insert into LocalizedText(Language, Tag, Text, Gender, Plurality) "
                   f"VALUES('{language}', NEW.{tag}, NEW.{text}, NEW.{gender}, NEW.{plurality}); END")
        db.execute(f"CREATE TRIGGER {table}_update INSTEAD OF UPDATE ON {table} BEGIN UPDATE LocalizedText "
                   f"SET Text = NEW.{text} , Gender = NEW.{gender}, Plurality = NEW.{plurality} "
                   f"WHERE Language = '{language}' and Tag = NEW.{tag}; END")
        db.execute(f"CREATE TRIGGER {table}_delete INSTEAD OF DELETE ON {table} BEGIN DELETE from LocalizedText "
                   f"where Language = '{language}' and Tag = OLD.{tag}; END")


def main():
    game, output = Path(sys.argv[1]), Path(sys.argv[2])
    output.mkdir(parents=True, exist_ok=True)
    schemas = game / "Assets" / "SQL"
    problems = []

    base = create(output, "BaseGame", schemas / "Civ5LocalizationDatabaseSchema.sql")
    base.load(in_order(game / "Assets" / "Gameplay" / "XML" / "NewText"))
    register_languages(base.db)
    problems += base.problems

    names = []
    for name, files in packages(game):
        package = create(output, name, schemas / "Civ5DlcLocalizationDatabaseSchema.sql")
        package.load(files)
        package.db.close()
        problems += package.problems
        names.append(name)

    path = output / "Localization-Merged.db"
    path.unlink(missing_ok=True)
    merged = Builder(path).db
    base.db.backup(merged)
    base.db.close()
    for name in names:
        merged.execute("ATTACH ? AS ContentPackage", (str(output / f"Localization-{name}.db"),))
        merged.execute("INSERT OR REPLACE INTO LocalizedText SELECT * FROM ContentPackage.LocalizedText")
        merged.execute("DETACH ContentPackage")

    for problem in problems:
        print(problem)
    print(f"{merged.execute('SELECT count(*) FROM LocalizedText').fetchone()[0]} texts, {len(problems)} problems")


main()
