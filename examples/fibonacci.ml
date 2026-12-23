// Fibonacci sequence: repeated assignment in a loop.
let count = 10;
let current = 0;
let next = 1;
let i = 1;

while (i <= count) {
    print("F", i, "=", current);
    let sum = current + next; // a new variable in every iteration
    current = next;
    next = sum;
    i = i + 1;
}
