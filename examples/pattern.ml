// Nested-loop pattern: a triangle of digits that grows and shrinks.
// Every print ends the line, so the inner loop builds a whole row as a number.
// size must be a whole number from 1 to 9. Each digit takes one decimal place, so 10
// would break the rows, and the triangle never starts to shrink if size is below 1.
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
