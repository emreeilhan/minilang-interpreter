// Arithmetic calculator: precedence, parentheses and unary operators.
let a = 12;
let b = 5;

print("a =", a, "b =", b);
print("a + b =", a + b);
print("a - b =", a - b);
print("a * b =", a * b);
print("a / b =", a / b);

// * and / bind more tightly than + and -.
print("a + b * 2 =", a + b * 2);
print("(a + b) * 2 =", (a + b) * 2);

// Subtraction groups from the left: (20 - 5) - 3.
print("20 - 5 - 3 =", 20 - 5 - 3);
print("20 - (5 - 3) =", 20 - (5 - 3));

print("-a + +b =", -a + +b);
print("-(a - b) * 2 =", -(a - b) * 2);
