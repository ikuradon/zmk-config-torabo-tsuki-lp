#!/usr/bin/env python3
"""Re-indent devicetree sources (.dts, .dtsi, .overlay, .keymap) by brace depth.

Each nesting level is indented by two spaces. Continuation lines of a
multi-line property keep their alignment relative to the property's first
line. Preprocessor lines and lines inside block comments are left as they are,
except that trailing whitespace is removed everywhere.

Usage: dts-fmt.py [--check] FILE...
"""

import re
import sys
from pathlib import Path

INDENT = "  "
PREPROCESSOR = re.compile(
  r"#\s*(if|ifdef|ifndef|elif|else|endif|include|define|undef|pragma|error|warning)\b"
)


def strip_code(line):
  """Return the line without strings and comments, for brace counting."""
  line = re.sub(r'"(?:\\.|[^"\\])*"', '""', line)
  line = re.sub(r"/\*.*?\*/", "", line)
  return line.split("//", 1)[0]


def format_text(text):
  out = []
  depth = 0
  in_block_comment = False
  in_preproc = False
  cont_shift = None  # indent delta applied to continuation lines
  for raw in text.split("\n"):
    line = raw.rstrip()
    stripped = line.lstrip()
    old_indent = len(line) - len(stripped)

    if in_preproc:
      out.append(line)
      in_preproc = line.endswith("\\")
      continue
    if in_block_comment:
      out.append(line)
      if "*/" in line:
        in_block_comment = False
      continue
    if not stripped:
      out.append("")
      continue
    if PREPROCESSOR.match(stripped):
      out.append(line)
      in_preproc = line.endswith("\\")
      continue

    code = strip_code(stripped)
    opens = code.count("{")
    closes = code.count("}")

    if cont_shift is not None:
      new_indent = max(old_indent + cont_shift, 0)
    else:
      level = depth - (1 if code.startswith("}") else 0)
      new_indent = len(INDENT) * max(level, 0)
    if stripped.startswith("//") and old_indent == 0 and cont_shift is None:
      # commented-out code at column 0 stays where it is
      new_indent = 0
    out.append(" " * new_indent + stripped)

    if stripped.startswith("/*") and "*/" not in stripped:
      in_block_comment = True
      continue

    depth += opens - closes
    tail = code.rstrip()
    if not tail:
      continue
    ends_statement = tail.endswith((";", "{", "}"))
    if ends_statement:
      cont_shift = None
    elif cont_shift is None:
      cont_shift = new_indent - old_indent

  result = "\n".join(out).rstrip("\n") + "\n"
  return result


def main(argv):
  check = "--check" in argv
  files = [a for a in argv if a != "--check"]
  changed = []
  for name in files:
    path = Path(name)
    original = path.read_text(encoding="utf-8")
    formatted = format_text(original)
    if formatted != original:
      changed.append(name)
      if not check:
        path.write_text(formatted, encoding="utf-8")
  if check and changed:
    for name in changed:
      print(f"{name}: not formatted (run scripts/dts-fmt.py {name})")
    return 1
  return 0


if __name__ == "__main__":
  sys.exit(main(sys.argv[1:]))
