"""Generate repeatable expression cases and build expected trees with two stacks."""
import random

SEED = 44
LEVELS = [
    {"||": "OR"},
    {"&&": "AND"},
    {"==": "EQUAL", "!=": "NOT_EQUAL"},
    {"<": "LESS", "<=": "LESS_EQUAL", ">": "GREATER", ">=": "GREATER_EQUAL"},
    {"+": "PLUS", "-": "MINUS"},
    {"*": "STAR", "/": "SLASH"},
    {"u+": "PLUS", "u-": "MINUS", "u!": "NOT"},
]
PRIORITY = {op: level for level, group in enumerate(LEVELS) for op in group}
BINARY = [op for group in LEVELS[:-1] for op in group]
PREFIX = list(LEVELS[-1])


def generate(rng, depth):
    tokens = []
    for i in range(rng.randint(1, 4)):
        if i:
            tokens.append(rng.choice(BINARY))
        for _ in range(rng.randint(0, 2)):
            tokens.append(rng.choice(PREFIX))
        if depth and rng.random() < 0.3:
            tokens.extend(["("] + generate(rng, depth - 1) + [")"])
        else:
            tokens.append(rng.choice("xyz234"))
    return tokens


def reference(tokens):
    """Shunting-yard reduction into the parser probe's prefix notation."""
    operators, trees = [], []

    def reduce_top():
        op = operators.pop()
        name = LEVELS[PRIORITY[op]][op]
        right = trees.pop()
        operands = right if op in PREFIX else trees.pop() + " " + right
        trees.append(f"({name} {operands})")

    for token in tokens:
        if token == "(" or token in PREFIX:
            operators.append(token)
        elif token == ")":
            while operators[-1] != "(":
                reduce_top()
            operators.pop()
        elif token in PRIORITY:
            # Reduce equal-priority binary operators in source order.
            while operators and operators[-1] != "(" and PRIORITY[operators[-1]] >= PRIORITY[token]:
                reduce_top()
            operators.append(token)
        else:
            trees.append(token)
    while operators:
        reduce_top()
    if len(trees) != 1:
        raise ValueError("invalid generated expression")
    return trees[0]


def batches():
    rng = random.Random(SEED)
    for _ in range(10):
        program, expected = [], []
        for _ in range(500):
            tokens = generate(rng, 3)
            text = " ".join(t[1:] if t in PREFIX else t for t in tokens)
            program.append(f"print({text});\n")
            expected.append(f"(print {reference(tokens)})\n")
        yield "".join(program).encode(), "".join(expected).encode()
