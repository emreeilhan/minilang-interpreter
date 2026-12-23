"""Run independent frontend cases. Only the test runner requires Python 3."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

import expression_reference

probe = "build/test_frontend"
limit = int(subprocess.check_output([probe]))
folder = Path("build/cases")
folder.mkdir(exist_ok=True)
results = []


def describe(data):
    if len(data) <= 256:
        return data.decode("ascii", errors="backslashreplace")
    return f"{len(data)} bytes, sha256={hashlib.sha256(data).hexdigest()}"


def with_margin(error):
    """Add the line-number margin to the excerpt and caret lines, if any."""
    header, *excerpt = error.split("\n", 1)
    if not excerpt or not excerpt[0]:
        return error
    text, caret = excerpt[0].split("\n", 1)
    line = header.split(":")[1]
    return f"{header}\n{line:>5} | {text}\n      | {caret}"


def case(key, purpose, data, expected=b"", error="", mode="--tokens"):
    path = folder / (key + ".ml")
    if data is None:
        if path.exists():
            path.unlink()
    else:
        path.write_bytes(data)
    program = "./minilang" if mode in ("--tokens", "--check", "--ast") else probe
    if mode in ("tree", "locations", "count", "unary-spans"):
        program = "build/test_parser"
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
    stderr = (str(path) + with_margin(error)).encode() if error else b""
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
        if key.startswith("REF-"):
            lines = data.splitlines()
            got = proc.stdout.splitlines()
            for i, tree in enumerate(expected.splitlines()):
                if i >= len(got) or tree != got[i]:
                    print(f"{path}:{i + 1}", lines[i].decode())
                    print("Expected tree:", tree, "Got:", got[i] if i < len(got) else "missing")
                    break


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
case("AST-010", "Display the same owned tree twice on a separate stream",
     br'print(score,"ok\n");', b"verified and released\n", mode="display")

# Check the public display independently of the compact parser probe below.
case("DSP-001", "Empty program still has a root", b"// empty", b"Program\n", mode="--ast")
case("DSP-002", "Operator precedence and operand order",
     b"let x = 2 + 3 * 4; print(-x, (2 + 3) * 4);",
     b"""Program
  Declaration x
    Binary PLUS
      Number 2
      Binary STAR
        Number 3
        Number 4
  Print
    Unary MINUS
      Variable x
    Binary STAR
      Binary PLUS
        Number 2
        Number 3
      Number 4
""", mode="--ast")
case("DSP-003", "Distinct branches, missing else and empty blocks",
     b"while(i<3){if(i){i=i+1;}else{{}}} if(0){}",
     b"""Program
  While
    Binary LESS
      Variable i
      Number 3
    Block
      If
        Variable i
        Then Block
          Assignment i
            Binary PLUS
              Variable i
              Number 1
        Else Block
          Block
  If
    Number 0
    Then Block
""", mode="--ast")
case("DSP-004", "Keep decoded escapes and control bytes on one line",
     br'print("", "a\n\t\"\\", 0.25, "' + b'\t\x01\x7f");',
     b'Program\n  Print\n    String ""\n    String "a\\n\\t\\"\\\\"\n'
     b'    Number 0.25\n    String "\\t\\x01\\x7F"\n', mode="--ast")
case("DSP-005", "Display runtime errors and loops without executing them",
     b"print(1/0, missing); while(1){}",
     b"Program\n  Print\n    Binary SLASH\n      Number 1\n      Number 0\n"
     b"    Variable missing\n  While\n    Number 1\n    Block\n", mode="--ast")
case("DSP-006", "No partial tree on a later syntax error", b"print(1); let x = ;",
     error=":1:19: Syntax error: expected an expression.\nprint(1); let x = ;\n                  ^\n",
     mode="--ast")
case("DSP-007", "No partial tree on a later lexical error", b"print(1);\n@",
     error=":2:1: Lexical error: unexpected character '@'.\n@\n^\n", mode="--ast")

deep_blocks = "".join("  " * i + "Block\n" for i in range(1, 129))
deep_unary = "".join("  " * i + "Unary NOT\n" for i in range(130, 258))
case("DSP-008", "Display at both independent nesting limits",
     b"{" * 128 + b"print(" + b"!" * 128 + b"1);" + b"}" * 128,
     ("Program\n" + deep_blocks + "  " * 129 + "Print\n" + deep_unary +
      "  " * 258 + "Number 1\n").encode(), mode="--ast")
case("DSP-009", "Keep both operands even when execution would skip the right one",
     b"print(0 && (1/0), 1 || missing);",
     b"""Program
  Print
    Binary AND
      Number 0
      Binary SLASH
        Number 1
        Number 0
    Binary OR
      Number 1
      Variable missing
""", mode="--ast")
case("DSP-010", "Distinguish left-associative subtraction from explicit right grouping",
     b"print(20 - 5 - 3, 20 - (5 - 3));",
     b"""Program
  Print
    Binary MINUS
      Binary MINUS
        Number 20
        Number 5
      Number 3
    Binary MINUS
      Number 20
      Binary MINUS
        Number 5
        Number 3
""", mode="--ast")
case("DSP-011", "Keep common decimals short and adjacent doubles distinct",
     b"print(0.1, 0.2, 0.3, 1, 1.0000000000000002);",
     b"Program\n  Print\n    Number 0.1\n    Number 0.2\n    Number 0.3\n"
     b"    Number 1\n    Number 1.0000000000000002\n", mode="--ast")

# These cases inspect real parser output after releasing the source and tokens.
for key, purpose, expr, tree in [
    ("PAR-001", "Product binds before addition", "2 + 3 * 4", "(PLUS 2 (STAR 3 4))"),
    ("PAR-002", "Parentheses override multiplication", "(2 + 3) * 4", "(STAR (PLUS 2 3) 4)"),
    ("PAR-003", "Left associative subtraction", "20-5-3", "(MINUS (MINUS 20 5) 3)"),
    ("PAR-004", "Left associative product", "8/4*2", "(STAR (SLASH 8 4) 2)"),
    ("PAR-005", "Right associative prefix operators", "!-+x*2", "(STAR (NOT (MINUS (PLUS x))) 2)"),
    ("PAR-006", "All binary levels", "a||b&&c==d<e+f*g",
     "(OR a (AND b (EQUAL c (LESS d (PLUS e (STAR f g))))))"),
    ("PAR-007", "Chained comparisons", "0<=x<10", "(LESS (LESS_EQUAL 0 x) 10)"),
    ("PAR-008", "Left associative equality", "a!=b==c", "(EQUAL (NOT_EQUAL a b) c)"),
    ("PAR-009", "Comparison before equality", "x>=2!=y>1", "(NOT_EQUAL (GREATER_EQUAL x 2) (GREATER y 1))"),
    ("PAR-010", "Logical associativity", "a||b||c&&d&&e", "(OR (OR a b) (AND (AND c d) e))"),
    ("PAR-011", "Retain short-circuit RHS without evaluating", "0 && (1/0)", "(AND 0 (SLASH 1 0))"),
]:
    case(key, purpose, f"print({expr});".encode(), f"(print {tree})\n".encode(), mode="tree")

case("PAR-012", "Control flow, bindings, nested blocks and string ownership",
     b'let i=0; while(i<3){if(i){print("i\\n",i);}else{} i=i+1;} {let i=0.5;}',
     b'(let i 0)\n(while (LESS i 3) (block (if i (block (print [2:i\n] i)) (block)) '
     b'(set i (PLUS i 1))))\n(block (let i 0.5))\n', mode="tree")
case("PAR-013", "Nested conditionals and missing else",
     b'if(a){if(b){}else{while(c){}}}', b'(if a (block (if b (block) (block (while c (block))))))\n',
     mode="tree")
case("PAR-014", "Grouped expression, name and operator spans across CRLF",
     b"let y = (x)\r\n + 4;",
     b"0 18 1 1\n4 1 1 5\n8 9 1 9\n8 3 1 9\n9 1 1 10\n14 1 2 2\n16 1 2 4\n",
     mode="locations")
case("PAR-015", "10000 sequential assignments do not consume nesting depth",
     b"let x = 0;\n" + b"x = x + 1;\n" * 10000 + b"print(x);\n", b"40005\n", mode="count")
case("PAR-016", "Empty program", b"", mode="--check")
case("PAR-017", "Check ignores runtime errors and never prints",
     b"print(1); x=1/0; let y=1; let y=2; while(1){}", mode="--check")


# In a op1 b op2 c, the first operator groups first on equal priority.
# List the assignment's levels from strongest to weakest.
levels = [
    {"*": "STAR", "/": "SLASH"},
    {"+": "PLUS", "-": "MINUS"},
    {"<": "LESS", "<=": "LESS_EQUAL", ">": "GREATER", ">=": "GREATER_EQUAL"},
    {"==": "EQUAL", "!=": "NOT_EQUAL"},
    {"&&": "AND"},
    {"||": "OR"},
]
operators = [(level, op, name) for level, group in enumerate(levels) for op, name in group.items()]
program, trees = [], []
for i, first, left_op in operators:
    for j, second, right_op in operators:
        program.append(f"print(a {first} b {second} c);\n")
        if i <= j:
            trees.append(f"(print ({right_op} ({left_op} a b) c))\n")
        else:
            trees.append(f"(print ({left_op} a ({right_op} b c)))\n")
case("PAR-018", "All 144 ordered pairs of binary operators",
     "".join(program).encode(), "".join(trees).encode(), mode="tree")


case("PAR-019", "Keep unary operators separate from grouped operand spans",
     b"x = !\r\n  -(a);", b"4 1 1 5\n9 1 2 3\n10 3 2 4\n", mode="unary-spans")


def reject(key, purpose, text, column, message, category="Syntax error"):
    # Mirror only the diagnostic excerpt window, not the parser's location choice.
    start = max(0, column - 61)
    excerpt = text[start:column + 59]
    error = f":1:{column}: {category}: {message}\n{excerpt}\n{' ' * (column - 1 - start)}^\n"
    case(key, purpose, text.encode(), error=error, mode="--check")


for args in [
    ("SYN-001", "Later syntax error suppresses all output", "print(1); let x = ;", 19, "expected an expression."),
    ("SYN-002", "Mandatory initializer", "let x;", 6, "expected '=' after variable name."),
    ("SYN-003", "Missing semicolon at EOF", "x=2", 4, "expected ';' after value."),
    ("SYN-004", "No assignment expressions", "x=y=2;", 4, "assignment cannot be used as an expression."),
    ("SYN-005", "Empty print", "print();", 7, "print requires at least one item."),
    ("SYN-006", "Trailing comma", "print(1,);", 9, "expected a print item here."),
    ("SYN-007", "Strings only in print", 'let s="x";', 7, "a string is only valid as a direct print item."),
    ("SYN-008", "Condition requires parentheses", "if x {}", 4, "expected '(' before condition."),
    ("SYN-009", "Mandatory loop block", "while(1)x=0;", 9, "expected '{' to start block."),
    ("SYN-010", "Unclosed block", "if(1){", 7, "expected '}' to close block."),
    ("SYN-011", "Unmatched closing brace", "{}}", 3, "unmatched '}'."),
    ("SYN-012", "Unclosed group", "x=(1+2;", 7, "expected ')' after expression."),
    ("SYN-013", "Reserved word as name", "let if=1;", 5, "expected an identifier after 'let'."),
    ("SYN-014", "Missing print separator", "print(1 2);", 9, "expected ',' or ')' after print item."),
    ("SYN-015", "Else requires a block", "if(1){}else x=2;", 13, "expected '{' to start block."),
    ("SYN-016", "Missing print semicolon", "print(1)", 9, "expected ';' after print statement."),
    ("SYN-017", "Missing if delimiter", "if (1 {}", 7, "expected ')' after condition."),
    ("SYN-018", "Missing while delimiter", "while(x {}", 9, "expected ')' after condition."),
    ("SYN-019", "No literal statement", "1;", 1, "expected a statement."),
    ("SYN-020", "No assignment inside condition", "if((x=1)){}", 6, "assignment cannot be used as an expression."),
    ("SYN-021", "Orphan else", "else{}", 1, "unexpected 'else' without a matching 'if'."),
    ("SYN-022", "No string concatenation", 'print("a"+2);', 10, "a string cannot be part of an expression."),
    ("SYN-023", "Missing first print item", "print(,2);", 7, "expected a print item here."),
]:
    reject(*args)

for index, (kind, before, after, column) in enumerate([
    ("parentheses", "x=" + "(" * 128, ")" * 128 + ";", 131),
    ("unary", "x=" + "-" * 128, ";", 131),
    ("binary", "x=" + "1+" * 128, ";", 260),
    ("block", "{" * 128, "}" * 128, 129),
], 1):
    middle = "" if kind == "block" else "1"
    extra = {"parentheses": "(1)", "unary": "-1", "binary": "1+1", "block": "{}"}[kind]
    case(f"DEP-{index}A", kind + " at limit", (before + middle + after).encode(), mode="--check")
    reason = "block" if kind == "block" else "expression"
    reject(f"DEP-{index}B", kind + " past limit", before + extra + after, column,
           reason + " nesting limit exceeded.", "Resource-limit error")

# The deep right subtree becomes the left child of the final addition.
right_heavy = "x=1+" + "-" * 127 + "1"
case("DEP-5A", "Binary with a deep unary RHS at limit", (right_heavy + ";").encode(), mode="--check")
reject("DEP-5B", "Retain RHS height when appending an operator", right_heavy + "+1;",
       len(right_heavy) + 1, "expression nesting limit exceeded.", "Resource-limit error")

# 64 grouping pairs, 32 prefix operators, 32 additions.
mixed = "x=" + "(" * 64 + "!" * 32 + "1" + "+1" * 32
case("DEP-6A", "Combined expression at limit", (mixed + ")" * 64 + ";").encode(), mode="--check")
reject("DEP-6B", "Combined expression above limit", mixed + "+1" + ")" * 64 + ";",
       len(mixed) + 1, "expression nesting limit exceeded.", "Resource-limit error")

controls = "if(1){while(x){" * 64
case("DEP-7A", "Alternating if and while at limit", (controls + "}" * 128).encode(), mode="--check")
reject("DEP-7B", "Control bodies must count toward the block limit",
       controls + "if(1){}" + "}" * 128, len(controls) + 6,
       "block nesting limit exceeded.", "Resource-limit error")

for index, (program, expected) in enumerate(expression_reference.batches(), 1):
    case(f"REF-{index:03}", f"500 shunting-yard comparisons, seed {expression_reference.SEED}, batch {index}",
         program, expected, mode="tree")

# Cross reader and token capacity boundaries before the final print item.
prefix = b"print(" + (b'"' + b"a" * 100 + b'",') * 100
case("MEM-001", "Release complete and partial trees at every allocation failure",
     prefix + b"1);", b">=100 failure points, zero live blocks", mode="complete")
case("MEM-002", "Release earlier strings on lexical and allocation failures",
     prefix + b'"unfinished', b">=100 failure points, zero live blocks", mode="malformed")

case("MEM-003", "Discard partial program after syntax and allocation failures",
     b"let x = 1; if(x){" + prefix + b"x+2); } let z=;",
     b">=100 failure points, zero live blocks", mode="syntax")

report = Path("build/frontend-results.json")
failed = sum(r["status"] == "FAIL" for r in results)
skipped = sum(r["status"] == "SKIP" for r in results)
passed = len(results) - skipped - failed
report.write_text(json.dumps(dict(source_limit=limit, total=len(results), failed=failed, passed=passed, skipped=skipped,
                                  cases=results), indent=2) + "\n")
print(f"{passed}/{len(results)} passed, {skipped} skipped. Report: {report}")
sys.exit(int(bool(failed)))
