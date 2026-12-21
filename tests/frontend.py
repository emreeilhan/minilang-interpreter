"""Run independent frontend cases. Only the test runner requires Python 3."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

probe = "build/test_frontend"
limit = int(subprocess.check_output([probe]))
folder = Path("build/cases")
folder.mkdir(exist_ok=True)
results = []


def describe(data):
    if len(data) <= 256:
        return data.decode("ascii", errors="backslashreplace")
    return f"{len(data)} bytes, sha256={hashlib.sha256(data).hexdigest()}"


def case(key, purpose, data, expected=b"", error="", mode="--tokens"):
    path = folder / (key + ".ml")
    if data is None:
        if path.exists():
            path.unlink()
    else:
        path.write_bytes(data)
    program = "./minilang" if mode == "--tokens" else probe
    if key.startswith("AST-"):
        program = "build/test_ast"
    if key.startswith("MEM-"):
        program = "build/test_memory"
    if data is not None and len(data) > limit and mode != "read":
        results.append(dict(id=key, purpose=purpose, mode=mode, path=str(path),
                            input=describe(data), status="SKIP", reason="exceeds source limit"))
        print(f"[SKIP] {key}  {purpose} (exceeds source limit)")
        return
    if mode == "read" and len(data) > limit:
        expected, error = b"", f": Resource-limit error: source exceeds {limit} bytes.\n"
    proc = subprocess.run([program, mode, str(path)], capture_output=True)
    stderr = (str(path) + error).encode() if error else b""
    wanted = (int(bool(error)), expected, stderr)
    actual = (proc.returncode, proc.stdout, proc.stderr)
    if key.startswith("MEM-"):
        # The count varies with buffer growth. Require at least one allocation
        # per string and keep the measured count in the report.
        count = int(proc.stdout) if proc.stdout.strip().isdigit() else 0
        passed = proc.returncode == 0 and not proc.stderr and count >= 100
        print(f"{key}: {count} allocation failure points checked")
    else:
        passed = actual == wanted
    status = "PASS" if passed else "FAIL"

    def record(result):
        code, out, err = result
        return dict(exit=code, stdout=describe(out), stderr=describe(err))

    results.append(dict(id=key, purpose=purpose, mode=mode, path=str(path),
                        input=describe(data) if data is not None else "missing file",
                        expected=record(wanted), actual=record(actual), status=status))
    print(f"[{status}] {key}  {purpose}")
    if status == "FAIL":
        print("Expected", record(wanted), "Got", record(actual))


def tokens(key, purpose, text, sequence):
    # Expected lexemes are explicit. Check positions, values and the EOF row.
    rows = ["Line     Column   Type           Value"]
    cursor = 0
    for kind, value in sequence:
        start = text.index(value, cursor)
        rows.append(f"{1:<9}{start + 1:<9}{kind:<15}{value}")
        cursor = start + len(value)
    rows.append(f"{1:<9}{len(text) + 1:<9}EOF")
    case(key, purpose, text.encode(), ("\n".join(rows) + "\n").encode())


tokens("LEX-001", "Keywords", "let if else while print",
       [("LET", "let"), ("IF", "if"), ("ELSE", "else"), ("WHILE", "while"), ("PRINT", "print")])
tokens("LEX-002", "Identifier boundaries and case", "letx Let _a2 print2",
       [("IDENTIFIER", word) for word in ["letx", "Let", "_a2", "print2"]])
tokens("LEX-003", "Whitespace separates numbers", "12 34", [("NUMBER", "12"), ("NUMBER", "34")])
tokens("LEX-004", "Longest match", "===", [("EQUAL", "=="), ("ASSIGN", "=")])
tokens("LEX-005", "Empty program", "", [])
tokens("LEX-006", "Comment markers in strings", '"//" // ignore', [("STRING", '"//"')])
tokens("LEX-007", "Decimal and unary sign", "-0.5", [("MINUS", "-"), ("NUMBER", "0.5")])
tokens("LEX-008", "Statement listing", "let x = 10;", [
    ("LET", "let"), ("IDENTIFIER", "x"), ("ASSIGN", "="), ("NUMBER", "10"), ("SEMICOLON", ";")])
tokens("LEX-009", "Punctuation and arithmetic", "(){},;+-*/", [
    ("LPAREN", "("), ("RPAREN", ")"), ("LBRACE", "{"), ("RBRACE", "}"),
    ("COMMA", ","), ("SEMICOLON", ";"), ("PLUS", "+"), ("MINUS", "-"),
    ("STAR", "*"), ("SLASH", "/")])
tokens("LEX-010", "Comparison and logic", "!= < <= > >= && || !", [
    ("NOT_EQUAL", "!="), ("LESS", "<"), ("LESS_EQUAL", "<="), ("GREATER", ">"),
    ("GREATER_EQUAL", ">="), ("AND", "&&"), ("OR", "||"), ("NOT", "!")])
case("LEX-011", "CRLF, tab and EOF spans", b"// skip\r\n\tLet==-0.5\nprint2",
     b"10 3 2 2\n13 2 2 5\n15 1 2 7\n16 3 2 8\n20 6 3 1\n26 0 3 7\n", mode="spans")
case("LEX-012", "Decoded escapes", br'"//\n\t\"\\"', b'//\n\t"\\', mode="values")
case("LEX-013", "Double payload", b"3.125 0.5", b"3.125\n0.5\n", mode="values")
word = "x" * min(65536, limit)
tokens("LEX-014", "Long identifier", word, [("IDENTIFIER", word)])
body = b"a" * min(65536, max(0, limit - 2))
case("LEX-015", "Long decoded string", b'"' + body + b'"', body, mode="values")
case("LEX-016", "Repeated growth at source limit", b";" * limit,
     f"{limit} semicolons plus EOF\n".encode(), mode="dense")

case("LEX-017", "CR, LF and CRLF preserve byte offsets", b"//a\rb\nc\r\nd\r",
     b"4 1 2 1\n6 1 3 1\n9 1 4 1\n11 0 5 1\n", mode="spans")
case("LEX-018", "Escape raw controls but preserve source escapes and UTF-8",
     b'"\t\x08\x1b\x7f\\n\xc3\xa7"',
     b'Line     Column   Type           Value\n'
     b'1        1        STRING         "\\t\\x08\\x1B\\x7F\\n\xc3\xa7"\n'
     b'1        11       EOF\n')
case("LEX-019", "Listing escapes do not change the decoded value",
     b'"\t\x08\\n"', b"\t\x08\n", mode="values")

for key, purpose, data in [
    ("ERR-001", "Missing fraction", b"1."), ("ERR-002", "Missing integer", b".1"),
    ("ERR-003", "Multiple points", b"1.2.3"), ("ERR-004", "Number suffix", b"2value"),
    ("ERR-005", "Single ampersand", b"&"), ("ERR-006", "Single pipe", b"|"),
    ("ERR-007", "Unclosed string", b'"abc'), ("ERR-008", "Raw newline", b'"abc\n"'),
    ("ERR-009", "Double overflow", b"9" * 400),
    ("ERR-010", "Cleanup after allocated strings", b'"ok" ' * 100 + b'"bad\\'),
]:
    case(key, purpose, data, b"lexical error, empty list\n", mode="cleanup")

case("ERR-011", "No partial listing and tab alignment", b'print("ok");\r\n\t@',
     error=":2:2: Lexical error: unexpected character '@'.\n\t@\n\t^\n")
case("ERR-012", "Escape location", br'"\q"',
     error=":1:2: Lexical error: invalid escape sequence '\\q'.\n\"\\q\"\n ^\n")
case("ERR-013", "NUL inside comment", b"//\0x",
     error=":1:3: Lexical error: embedded NUL byte.\n//.x\n  ^\n")
case("ERR-014", "Isolate an error between CR line breaks", b"// skip\r  @\ra",
     error=":2:3: Lexical error: unexpected character '@'.\n  @\n  ^\n")
case("ERR-015", "Point to a trailing decimal point", b"123456789.",
     error=":1:10: Lexical error: expected digits after decimal point.\n123456789.\n         ^\n")
case("ERR-016", "Point to the second decimal point", b"1.2.3",
     error=":1:4: Lexical error: invalid numeric literal.\n1.2.3\n   ^\n")
case("ERR-017", "Point to the first invalid suffix byte", b"12abc",
     error=":1:3: Lexical error: invalid numeric literal.\n12abc\n  ^\n")
case("SRC-001", "Missing file", None, error=": File error: could not open file.\n")
for index, size in enumerate([0, 4095, 4096, 4097, limit - 1, limit, limit + 1], 2):
    data = (b"abcdefghijklmnopqrstuvwxyz" * (size // 26 + 1))[:size]
    case(f"SRC-{index:03}", f"Read {size} bytes", data, data, mode="read")

# All trees are hand-built. Some use the lexer to supply token values.
case("AST-001", "Names and strings survive token and source cleanup",
     br'print(score,"ok\n");', b"verified and released\n", mode="ownership")
for key, mode, purpose in [
    ("AST-002", "expressions", "2+-3 operand links and operator spans"),
    ("AST-003", "statements", "Ordered lists and nested blocks without else"),
    ("AST-004", "partial", "Reject overflowing allocation and destroy unattached node"),
    ("AST-005", "deep", "Release 100000 nested unary nodes without recursion"),
]:
    case(key, purpose, b"", b"verified and released\n", mode=mode)

case("AST-006", "All node kinds and all four span fields", b"",
     b"verified and released\n", mode="constructors")
case("AST-007", "Declaration and reassignment with expression and name spans",
     b"let x = 10;\nx = x + 5;", b"verified and released\n", mode="bindings")
case("AST-008", "Missing else, empty blocks and nested else block", b"",
     b"verified and released\n", mode="blocks")
case("AST-009", "Hand-built print with multiplication under addition",
     b"print(2 + 3 * 4);", b"verified and released\n", mode="arithmetic")

# Cross reader and token capacity boundaries before the final print item.
prefix = b"print(" + (b'"' + b"a" * 100 + b'",') * 100
case("MEM-001", "Release complete and partial trees at every allocation failure",
     prefix + b"1);", b">=100 failure points, zero live blocks", mode="complete")
case("MEM-002", "Release earlier strings on lexical and allocation failures",
     prefix + b'"unfinished', b">=100 failure points, zero live blocks", mode="malformed")

report = Path("build/frontend-results.json")
failed = sum(r["status"] == "FAIL" for r in results)
skipped = sum(r["status"] == "SKIP" for r in results)
passed = len(results) - skipped - failed
report.write_text(json.dumps(dict(source_limit=limit, total=len(results), failed=failed, passed=passed, skipped=skipped,
                                  cases=results), indent=2) + "\n")
print(f"{passed}/{len(results)} passed, {skipped} skipped. Report: {report}")
sys.exit(int(bool(failed)))
