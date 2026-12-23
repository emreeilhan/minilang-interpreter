// Nested-loop pattern: a triangle of digits that grows and shrinks.
// Every print ends the line, so the inner loop builds a whole row as a number.
let size = 5;
let step = 1;
let width = 1;

while (width > 0) {
    let row = 0;
    let digit = 1;
    while (digit <= width) {
        row = row * 10 + digit;
        digit = digit + 1;
    }
    print(row);

    if (width == size) {
        step = -1;
    }
    width = width + step;
}
