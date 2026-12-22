import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = [ROOT / "README.md", *sorted((ROOT / "docs").glob("*.md"))]


def anchors(path):
    out = set()
    for title in re.findall(r"^#+ (.*)$", path.read_text(), re.M):
        out.add(re.sub(r"[^\w\- ]", "", title.lower()).replace(" ", "-"))
    return out


def main():
    bad, links = [], 0
    for doc in DOCS:
        text = re.sub(r"```.*?```", "", doc.read_text(), flags=re.S)
        for target in re.findall(r"\]\(([^)\s]+)\)", text):
            if re.match(r"\w+:", target):
                continue
            links += 1
            name, _, anchor = target.partition("#")
            path = (doc.parent / name).resolve() if name else doc
            if not path.exists():
                bad.append("%s: %s does not exist" % (doc.name, target))
            elif anchor and anchor not in anchors(path):
                bad.append("%s: %s has no such heading" % (doc.name, target))
    print("\n".join(bad) or "%d links in %d documents are right" % (
        links, len(DOCS)))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
